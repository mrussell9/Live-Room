#include "Project.h"
#include "../Possessive.h"

#include <map>
#include <set>

/*  HOW THIS FILE KEEPS ITS PROMISES

    UNDO      Every change to the tree is made with the project's UndoManager, so undo and redo put the tree
              back exactly, child order included. The one exception is `nextId`: it only ever goes up, and
              is deliberately NOT undone. An id handed out once is never handed out again, even after the
              thing that had it was undone away, so nothing that remembers an id (the engine's caches, a
              screen's selection) can ever find a different object behind it.

    NEW NODES A new track, clip, note, point or marker is built completely first and then added in one
              undoable step, with its properties always in the same order. Opening a file rebuilds every
              node the same way, so a project reads back exactly as it was written.

    TAKES     Every clip belongs to a take group. Recording over a clip adds a clip with the same group id.
              Splitting keeps both halves in the group, which is what makes comping possible: split the
              takes, then choose a different take for each stretch. So "the one that is heard" is decided
              per stretch of time: chooseTake un-mutes the clip and mutes the clips of its group that
              overlap it. Clips of the group elsewhere on the timeline are left alone.

    MIDI      A note's time is counted from its clip's untrimmed start, so it sits on the timeline at
              clip.start - clip.offset + note.t. Trimming a clip's start only changes `offset` (nothing is
              lost; un-trimming brings the notes back). Dragging the start to before the untrimmed start
              moves every note later by the difference instead, so offset never goes below zero.
              Splitting is different: it really cuts. The left half keeps the notes that start before the
              cut, whole: one still sounding at the cut keeps its length and is played to its end (the engine
              lets a note that begins inside a clip ring past the clip's end). The right half keeps the rest,
              re-timed so its own offset is 0. A cut note is NOT started again in the right half: that would
              strike it twice.
              Controllers and other events go to the half their time falls in. What was in force at the cut
              is repeated at the start of the right half, so that half sounds right played alone: the last
              value of each controller, the pitch bend, the channel pressure and the program of each channel,
              and the pressure on a note (poly aftertouch) only if that note itself carries on into the
              right half. A cymbal choke after the cut for a hit before it stays at its own time, in the
              right half, which is where it must be for the two halves played together to sound as before.

    CROSSFADES  A punched-in clip overlaps the pieces either side of it by a little and fades across them.
              That overlap is a join, not a rival take: chooseTake leaves alone a clip of the group that
              only overlaps the chosen one at one end, by no more than the fade there.
*/
namespace studio
{
namespace
{
const char* const projectFileName = "project.xml";
const char* const backupFileName  = "project.xml.bak";
const char* const mediaFolderName = "media";

constexpr double minBpm = 20.0, maxBpm = 400.0;
constexpr int maxBeatsPerBar = 32;
constexpr double minGainDb = -144.0, maxGainDb = 24.0;
constexpr int defaultTrackHeight = 44, minTrackHeight = 8, maxTrackHeight = 2000;
constexpr int highestSensibleId = 1 << 30;

const char* const trackColours[] = { "ff4f9df7", "fff7a64f", "ff5fd38d", "ffe5647a", "ffb58cf2", "ffe8d24a", "ff4fd3d9", "fff28cc8" };

//==============================================================================
// Reading values out of the tree. A project read from a file holds text, so everything is converted.
int64 intOf (const ValueTree& v, const Identifier& property)        { return (int64) v.getProperty (property); }
bool boolOf (const ValueTree& v, const Identifier& property)        { return (bool) v.getProperty (property); }
String textOf (const ValueTree& v, const Identifier& property)      { return v.getProperty (property).toString(); }

double numberOf (const ValueTree& v, const Identifier& property, double ifMissingOrBad)
{
    if (! v.hasProperty (property))
        return ifMissingOrBad;

    const auto& stored = v[property];

    // Text that isn't a number ("loud") would otherwise read as 0.
    if (stored.isString())
        if (const auto text = stored.toString().trim(); ! text.containsAnyOf ("0123456789") || ! text.containsOnly ("0123456789+-.eE"))
            return ifMissingOrBad;

    const auto value = (double) stored;
    return std::isfinite (value) ? value : ifMissingOrBad;
}

int smallIntOf (const ValueTree& v, const Identifier& property)
{
    return (int) jlimit ((int64) -highestSensibleId, (int64) highestSensibleId, intOf (v, property));
}

int64 endOf (const ValueTree& clip)                                 { return intOf (clip, ids::start) + intOf (clip, ids::length); }

bool isKind (const String& kind)                                    { return kind == "audio" || kind == "midi" || kind == "folder"; }
bool isFolder (const ValueTree& track)                              { return textOf (track, ids::kind) == "folder"; }
bool isMidiTrack (const ValueTree& track)                           { return textOf (track, ids::kind) == "midi"; }
bool isTimed (const ValueTree& v)                                   { return v.hasType (ids::NOTE) || v.hasType (ids::CC) || v.hasType (ids::EVENT); }

// A track of no one that may record an input of its own, and one whose input may be heard (docs/track-inputs-plan.md 1).
bool mayHaveInput (const ValueTree& t)    { return textOf (t, ids::kind) == "audio" && textOf (t, ids::member).isEmpty() && ! boolOf (t, ids::bus); }
bool mayMonitor (const ValueTree& t)      { return (textOf (t, ids::kind) == "audio" || isMidiTrack (t)) && textOf (t, ids::member).isEmpty() && ! boolOf (t, ids::bus); }

// An input number as stored (input, inputRight): -1 if absent, not a whole number or out of range.
int inputNumber (const ValueTree& t, const Identifier& property)
{
    const auto n = numberOf (t, property, -1.0);
    return n >= 0.0 && n <= (double) Project::highestInput && exactlyEqual (n, std::floor (n)) ? (int) n : -1;
}

/*  Drops from a track what it may not have of input, inputRight and monitor, or holds nonsense in (a song from a later
    version, or edited by hand). What is kept stays where it was among the track's properties, so a song reads back as
    it was written. undoManager: nullptr when mending a song being opened. */
void tidyInput (ValueTree& track, UndoManager* undoManager)
{
    if (! mayHaveInput (track) || inputNumber (track, ids::input) < 0)
        track.removeProperty (ids::input, undoManager);

    if (const auto left = inputNumber (track, ids::input), right = inputNumber (track, ids::inputRight); left < 0 || right < 0 || right == left)
        track.removeProperty (ids::inputRight, undoManager);

    if (const auto monitor = textOf (track, ids::monitor); ! mayMonitor (track) || (monitor != "on" && monitor != "off"))
        track.removeProperty (ids::monitor, undoManager);
}

// Backing (docs/stem-split-plan.md appendix A 2): the six parts a track of a separated song can be, and who may have one.
const char* const partWords[] = { "drums", "bass", "guitar", "keys", "vocals", "other" };
bool isPartName (const String& word)
{
    for (auto* part : partWords)
        if (word == part)
            return true;

    return false;
}

// An audio track of no one, not a bus, with no input of its own (tidyInput has already dropped one it may not have).
bool mayHavePart (const ValueTree& t)     { return mayHaveInput (t) && inputNumber (t, ids::input) < 0; }

/*  Drops `part` and `partWas` from a track that may not have them, or that holds a word that is no part. As tidyInput:
    what is kept stays where it was. undoManager: nullptr when mending a song being opened. */
void tidyPart (ValueTree& track, UndoManager* undoManager)
{
    if (! mayHavePart (track) || ! isPartName (textOf (track, ids::part)))
        track.removeProperty (ids::part, undoManager);

    if (! mayHavePart (track) || ! isPartName (textOf (track, ids::partWas)))
        track.removeProperty (ids::partWas, undoManager);
}
bool isStatus (const String& status)                                { return status == "polyAftertouch" || status == "aftertouch" || status == "pitchBend" || status == "program"; }

double sensibleBpm (double bpm)                                     { return std::isfinite (bpm) ? jlimit (minBpm, maxBpm, bpm) : 120.0; }
double sensibleRate (double rate)                                   { return std::isfinite (rate) && rate >= 1000.0 && rate <= 768000.0 ? rate : 48000.0; }
int sensibleBeatsPerBar (int beats)                                 { return jlimit (1, maxBeatsPerBar, beats); }

String sensibleSource (const String& kind, const String& source)
{
    if (kind == "midi" || kind == "folder")
        return {};   // a midi track always plays through its member's plugin: it has no wet or dry. Nor has a folder.

    return source == "dry" ? "dry" : "wet";
}

double sensibleAutomationValue (const String& parameter, double value)
{
    return parameter == "pan" ? jlimit (-1.0, 1.0, value) : jlimit (minGainDb, maxGainDb, value);
}

//==============================================================================
// The one place each kind of node is put together, so its properties are always in the same order.
ValueTree makeProject (const String& name, double sampleRate, double bpm, int beatsPerBar,
                       int64 loopStart, int64 loopEnd, bool loopOn, int nextId)
{
    ValueTree v (ids::PROJECT);
    v.setProperty (ids::name, name, nullptr);
    v.setProperty (ids::sampleRate, sampleRate, nullptr);
    v.setProperty (ids::bpm, bpm, nullptr);
    v.setProperty (ids::beatsPerBar, beatsPerBar, nullptr);
    v.setProperty (ids::loopStart, loopStart, nullptr);
    v.setProperty (ids::loopEnd, loopEnd, nullptr);
    v.setProperty (ids::loopOn, loopOn, nullptr);
    v.setProperty (ids::nextId, nextId, nullptr);
    return v;
}

ValueTree makeTrack (int id, const String& name, const String& kind, const String& colour, const String& member,
                     const String& source, double gainDb, double pan, bool mute, bool solo, bool armed, int height)
{
    ValueTree v (ids::TRACK);
    v.setProperty (ids::id, id, nullptr);
    v.setProperty (ids::name, name, nullptr);
    v.setProperty (ids::kind, kind, nullptr);
    v.setProperty (ids::colour, colour, nullptr);
    v.setProperty (ids::member, member, nullptr);
    v.setProperty (ids::source, source, nullptr);
    v.setProperty (ids::gainDb, gainDb, nullptr);
    v.setProperty (ids::pan, pan, nullptr);
    v.setProperty (ids::mute, mute, nullptr);
    v.setProperty (ids::solo, solo, nullptr);
    v.setProperty (ids::armed, armed, nullptr);
    v.setProperty (ids::height, height, nullptr);
    return v;
}

// An audio clip has a file; a midi clip (empty file name) has none.
ValueTree makeClip (int id, const String& name, int64 start, int64 length, const String& file, int64 offset,
                    double gainDb, int64 fadeIn, int64 fadeOut, bool mute, int take)
{
    ValueTree v (ids::CLIP);
    v.setProperty (ids::id, id, nullptr);
    v.setProperty (ids::name, name, nullptr);
    v.setProperty (ids::start, start, nullptr);
    v.setProperty (ids::length, length, nullptr);

    if (file.isNotEmpty())
        v.setProperty (ids::file, file, nullptr);

    v.setProperty (ids::offset, offset, nullptr);
    v.setProperty (ids::gainDb, gainDb, nullptr);
    v.setProperty (ids::fadeIn, fadeIn, nullptr);
    v.setProperty (ids::fadeOut, fadeOut, nullptr);
    v.setProperty (ids::mute, mute, nullptr);
    v.setProperty (ids::take, take, nullptr);
    return v;
}

ValueTree makeNote (int64 t, int64 length, int note, int velocity, int channel)
{
    ValueTree v (ids::NOTE);
    v.setProperty (ids::t, jmax ((int64) 0, t), nullptr);
    v.setProperty (ids::length, jmax ((int64) 1, length), nullptr);
    v.setProperty (ids::note, jlimit (0, 127, note), nullptr);
    v.setProperty (ids::velocity, jlimit (1, 127, velocity), nullptr);
    v.setProperty (ids::channel, jlimit (1, 16, channel), nullptr);
    return v;
}

ValueTree makeController (int64 t, int number, int value, int channel)
{
    ValueTree v (ids::CC);
    v.setProperty (ids::t, jmax ((int64) 0, t), nullptr);
    v.setProperty (ids::number, jlimit (0, 127, number), nullptr);
    v.setProperty (ids::value, jlimit (0, 127, value), nullptr);
    v.setProperty (ids::channel, jlimit (1, 16, channel), nullptr);
    return v;
}

/*  Any other channel message. A known status has its numbers kept in range (a pitch bend is 14 bits, the
    rest 7); one this version doesn't know (from a later one) is kept as it is.
*/
ValueTree makeEvent (int64 t, const String& status, int d1, int d2, int channel)
{
    if (status == "pitchBend")              { d1 = jlimit (0, 16383, d1); d2 = 0; }
    else if (status == "polyAftertouch")    { d1 = jlimit (0, 127, d1);   d2 = jlimit (0, 127, d2); }
    else if (isStatus (status))             { d1 = jlimit (0, 127, d1);   d2 = 0; }

    ValueTree v (ids::EVENT);
    v.setProperty (ids::t, jmax ((int64) 0, t), nullptr);
    v.setProperty (ids::status, status, nullptr);
    v.setProperty (ids::d1, d1, nullptr);
    v.setProperty (ids::d2, d2, nullptr);
    v.setProperty (ids::channel, jlimit (1, 16, channel), nullptr);
    return v;
}

// A recording made before channels were kept has none: it was all on channel 1.
int channelOf (const ValueTree& v)
{
    return v.hasProperty (ids::channel) ? (int) jlimit ((int64) 1, (int64) 16, (int64) v.getProperty (ids::channel)) : 1;
}

ValueTree makeAutomation (const String& parameter)
{
    ValueTree v (ids::AUTOMATION);
    v.setProperty (ids::parameter, parameter, nullptr);
    return v;
}

ValueTree makePoint (int64 t, double value)
{
    ValueTree v (ids::POINT);
    v.setProperty (ids::t, t, nullptr);
    v.setProperty (ids::value, value, nullptr);
    return v;
}

ValueTree makeMarker (int id, int64 t, const String& name)
{
    ValueTree v (ids::MARKER);
    v.setProperty (ids::id, id, nullptr);
    v.setProperty (ids::t, t, nullptr);
    v.setProperty (ids::name, name, nullptr);
    return v;
}

//==============================================================================
/*  Hands out the next id. Not undoable, on purpose: see the top of this file. */
int takeNextId (ValueTree& project)
{
    const int id = jlimit (1, highestSensibleId, smallIntOf (project, ids::nextId));
    project.setProperty (ids::nextId, id + 1, nullptr);
    return id;
}

/*  The Song master: a bus every song has, which everything the Studio plays passes through last. At 0 dB, the centre
    and no effects it leaves the mix exactly as it was. */
ValueTree makeMaster (ValueTree& project)
{
    auto master = makeTrack (takeNextId (project), "Song master", "audio", trackColours[0], {}, "wet", 0.0, 0.0, false, false, false, defaultTrackHeight);
    master.setProperty (ids::bus, true, nullptr);
    master.setProperty (ids::master, true, nullptr);
    return master;
}

/*  Makes fades fit a clip of this length: each at least zero, and together no longer than the clip.
    The fade in is kept and the fade out gives way, because the start of a clip is the part that clicks.
*/
void fitFades (int64 length, int64& fadeIn, int64& fadeOut)
{
    fadeIn = jlimit ((int64) 0, length, fadeIn);
    fadeOut = jlimit ((int64) 0, length - fadeIn, fadeOut);
}

void refitFades (ValueTree clip, UndoManager& undo)
{
    auto fadeIn = intOf (clip, ids::fadeIn), fadeOut = intOf (clip, ids::fadeOut);
    fitFades (intOf (clip, ids::length), fadeIn, fadeOut);
    clip.setProperty (ids::fadeIn, fadeIn, &undo);
    clip.setProperty (ids::fadeOut, fadeOut, &undo);
}

/*  Where a note or controller at time `t` goes among a midi clip's children so they stay in order of time:
    after everything that is not later. Looks from the end, because recording adds at the end.
*/
int indexForTime (const ValueTree& clip, int64 t)
{
    int index = clip.getNumChildren();

    while (index > 0 && intOf (clip.getChild (index - 1), ids::t) > t)
        --index;

    return index;
}

String noteKey (int channel, int note)                              { return String (channel) + "/" + String (note); }

/*  Names the lasting setting a controller or event makes, so the last one before a cut can be found:
    one per controller and channel, one bend, pressure and program per channel, one pressure per note.
    Empty for anything that isn't a setting. The names sort programs first, since a program change must
    come before what is played with it.
*/
String settingKey (const ValueTree& v)
{
    const auto channel = String (channelOf (v)).paddedLeft ('0', 2);

    if (v.hasType (ids::CC))
        return "2 controller " + channel + " " + String (smallIntOf (v, ids::number)).paddedLeft ('0', 3);

    if (v.hasType (ids::EVENT))
    {
        const auto status = textOf (v, ids::status);

        if (status == "program")           return "1 program " + channel;
        if (status == "pitchBend")         return "3 bend " + channel;
        if (status == "aftertouch")        return "4 pressure " + channel;
        if (status == "polyAftertouch")    return "5 note pressure " + channel + " " + String (smallIntOf (v, ids::d1)).paddedLeft ('0', 3);
    }

    return {};
}

// The first point later than t (points are kept in order of time), or the number of points.
int firstPointAfter (const ValueTree& automation, int64 t)
{
    int low = 0, high = automation.getNumChildren();

    while (low < high)
    {
        const int middle = (low + high) / 2;

        if (intOf (automation.getChild (middle), ids::t) > t)
            high = middle;
        else
            low = middle + 1;
    }

    return low;
}

/*  A file name with no folder in it: a clip's file is always directly inside media/. */
bool isPlainFileName (const String& fileName)
{
    return fileName.isNotEmpty() && ! fileName.containsAnyOf ("/\\:") && fileName != "." && fileName != "..";
}

//==============================================================================
/*  Rebuilds a project read from a file into one this code can trust, mending what it can:
    values out of range, ids that are missing or used twice, a nextId that is too low, automation points
    out of order, clips with no length or no file, clips reaching beyond their recording.
    Anything it doesn't know (a property or node added by a later version) is carried over untouched.
*/
struct Mender
{
    std::function<int64 (const String&)> fileLength;   // in project samples, or -1 if the file can't be read
    std::set<int> usedIds;
    Array<ValueTree> needingId, needingTake;
    int highest = 0;

    static void carryOverUnknown (const ValueTree& from, ValueTree& to)
    {
        for (int i = 0; i < from.getNumProperties(); ++i)
            if (const auto property = from.getPropertyName (i); ! to.hasProperty (property))
                to.setProperty (property, from.getProperty (property), nullptr);
    }

    // Keeps this node's id if it is a real one nobody else has; otherwise it gets a new one at the end.
    int claimId (const ValueTree& from)
    {
        const auto id = intOf (from, ids::id);

        if (id <= 0 || id >= highestSensibleId || ! usedIds.insert ((int) id).second)
            return 0;

        highest = jmax (highest, (int) id);
        return (int) id;
    }

    void noteIfNeedsId (const ValueTree& node)
    {
        if (smallIntOf (node, ids::id) == 0)
            needingId.add (node);
    }

    ValueTree mendTimed (const ValueTree& in) const
    {
        const auto channel = channelOf (in);
        auto out = in.hasType (ids::NOTE) ? makeNote (intOf (in, ids::t), intOf (in, ids::length), smallIntOf (in, ids::note), smallIntOf (in, ids::velocity), channel)
                 : in.hasType (ids::CC)   ? makeController (intOf (in, ids::t), smallIntOf (in, ids::number), smallIntOf (in, ids::value), channel)
                                          : makeEvent (intOf (in, ids::t), textOf (in, ids::status), smallIntOf (in, ids::d1), smallIntOf (in, ids::d2), channel);
        carryOverUnknown (in, out);
        return out;
    }

    ValueTree mendClip (const ValueTree& in, bool midi)
    {
        const auto file = midi ? String() : textOf (in, ids::file);
        auto start = jmax ((int64) 0, intOf (in, ids::start));
        auto length = intOf (in, ids::length);
        auto offset = jmax ((int64) 0, intOf (in, ids::offset));

        if (length <= 0 || (! midi && ! isPlainFileName (file)))
            return {};

        if (! midi)
        {
            // A clip can't play more than its recording holds. If the recording is missing we can't tell,
            // so the clip is left as it is (the file may only be on another disk).
            if (const auto available = fileLength (file); available > 0)
            {
                if (offset >= available)
                    return {};

                length = jmin (length, available - offset);
            }
        }

        auto fadeIn = intOf (in, ids::fadeIn), fadeOut = intOf (in, ids::fadeOut);
        fitFades (length, fadeIn, fadeOut);

        auto take = intOf (in, ids::take);

        if (take <= 0 || take >= highestSensibleId)
            take = 0;

        highest = jmax (highest, (int) take);

        auto out = makeClip (claimId (in), textOf (in, ids::name), start, length, file, offset,
                             jlimit (minGainDb, maxGainDb, numberOf (in, ids::gainDb, 0.0)),
                             fadeIn, fadeOut, boolOf (in, ids::mute), (int) take);
        carryOverUnknown (in, out);
        noteIfNeedsId (out);

        if (take == 0)
            needingTake.add (out);

        if (midi)
        {
            Array<ValueTree> timed;

            for (const auto& child : in)
            {
                if (isTimed (child))
                    timed.add (mendTimed (child));
                else
                    out.appendChild (child.createCopy(), nullptr);
            }

            std::stable_sort (timed.begin(), timed.end(),
                              [] (const ValueTree& a, const ValueTree& b) { return intOf (a, ids::t) < intOf (b, ids::t); });

            for (auto& child : timed)
                out.appendChild (child, nullptr);
        }
        else
        {
            for (const auto& child : in)
                out.appendChild (child.createCopy(), nullptr);
        }

        return out;
    }

    static ValueTree mendAutomation (const ValueTree& in, const String& parameter)
    {
        auto out = makeAutomation (parameter);
        carryOverUnknown (in, out);

        // In order of time; of two points at the same moment the later one in the file wins.
        std::map<int64, ValueTree> points;

        for (const auto& child : in)
        {
            if (! child.hasType (ids::POINT))
                continue;

            const auto value = numberOf (child, ids::value, std::numeric_limits<double>::quiet_NaN());

            if (! std::isfinite (value))
                continue;

            const auto t = jmax ((int64) 0, intOf (child, ids::t));
            auto point = makePoint (t, sensibleAutomationValue (parameter, value));
            carryOverUnknown (child, point);
            points[t] = point;
        }

        for (auto& point : points)
            out.appendChild (point.second, nullptr);

        return out;
    }

    ValueTree mendTrack (const ValueTree& in)
    {
        auto kind = textOf (in, ids::kind);

        if (! isKind (kind))
        {
            // Work it out from what the track holds: only midi clips have notes.
            kind = "audio";

            for (const auto& child : in)
                if (child.hasType (ids::CLIP) && ! child.hasProperty (ids::file) && child.getChildWithName (ids::NOTE).isValid())
                    kind = "midi";
        }

        const bool midi = kind == "midi";
        auto colour = textOf (in, ids::colour);

        if (colour.isEmpty())
            colour = trackColours[0];

        auto out = makeTrack (claimId (in), textOf (in, ids::name), kind, colour, textOf (in, ids::member),
                              sensibleSource (kind, textOf (in, ids::source)),
                              jlimit (minGainDb, maxGainDb, numberOf (in, ids::gainDb, 0.0)),
                              jlimit (-1.0, 1.0, numberOf (in, ids::pan, 0.0)),
                              boolOf (in, ids::mute), boolOf (in, ids::solo), boolOf (in, ids::armed),
                              in.hasProperty (ids::height) ? jlimit (minTrackHeight, maxTrackHeight, smallIntOf (in, ids::height)) : defaultTrackHeight);
        carryOverUnknown (in, out);
        tidyInput (out, nullptr);
        tidyPart (out, nullptr);
        noteIfNeedsId (out);

        StringArray parametersSeen;

        for (const auto& child : in)
        {
            if (child.hasType (ids::CLIP))
            {
                if (auto clip = mendClip (child, midi); clip.isValid())
                    out.appendChild (clip, nullptr);
            }
            else if (child.hasType (ids::AUTOMATION))
            {
                const auto parameter = textOf (child, ids::parameter);

                if ((parameter == "gain" || parameter == "pan") && ! parametersSeen.contains (parameter))
                {
                    parametersSeen.add (parameter);
                    out.appendChild (mendAutomation (child, parameter), nullptr);
                }
            }
            else
            {
                out.appendChild (child.createCopy(), nullptr);
            }
        }

        return out;
    }

    ValueTree mend (const ValueTree& in, const String& name)
    {
        auto loopStart = jmax ((int64) 0, intOf (in, ids::loopStart));
        auto loopEnd = jmax (loopStart, intOf (in, ids::loopEnd));

        auto out = makeProject (name, sensibleRate (numberOf (in, ids::sampleRate, 48000.0)),
                                sensibleBpm (numberOf (in, ids::bpm, 120.0)),
                                sensibleBeatsPerBar (in.hasProperty (ids::beatsPerBar) ? smallIntOf (in, ids::beatsPerBar) : 4),
                                loopStart, loopEnd, boolOf (in, ids::loopOn) && loopEnd > loopStart, 1);
        carryOverUnknown (in, out);

        // Tracks come first, so a track's place among the project's children is its number.
        for (const auto& child : in)
            if (child.hasType (ids::TRACK))
                out.appendChild (mendTrack (child), nullptr);

        for (const auto& child : in)
        {
            if (child.hasType (ids::MARKER))
            {
                auto marker = makeMarker (claimId (child), jmax ((int64) 0, intOf (child, ids::t)), textOf (child, ids::name));
                carryOverUnknown (child, marker);
                noteIfNeedsId (marker);
                out.appendChild (marker, nullptr);
            }
            else if (! child.hasType (ids::TRACK))
            {
                // (an IMPORT's id came from nextId like every other: no id given out from here on may be its)
                if (child.hasType (ids::IMPORT) && intOf (child, ids::id) > 0 && intOf (child, ids::id) < highestSensibleId)
                    highest = jmax (highest, (int) intOf (child, ids::id));

                out.appendChild (child.createCopy(), nullptr);
            }
        }

        // Now that every id in use is known, give out the missing ones from above them all.
        int next = jmax (highest + 1, jlimit (1, highestSensibleId, smallIntOf (in, ids::nextId)));

        for (auto& node : needingId)
            node.setProperty (ids::id, next++, nullptr);

        for (auto& clip : needingTake)
            clip.setProperty (ids::take, next++, nullptr);

        out.setProperty (ids::nextId, next, nullptr);
        return out;
    }
};

std::unique_ptr<XmlElement> readProjectXml (const File& file)
{
    if (! file.existsAsFile())
        return {};

    auto xml = parseXML (file);

    if (xml == nullptr || ! xml->hasTagName (ids::PROJECT.toString()))
        return {};

    return xml;
}
}   // namespace

//==============================================================================
/*  The part of a Project that isn't in the header: it notices changes (for isDirty), remembers how long
    each recording is so that reading a file's length happens once, and remembers the media file names it
    has handed out so two recordings started together never get the same one.
*/
struct Project::Watcher final : public ValueTree::Listener
{
    explicit Watcher (bool& dirtyFlag) : dirty (dirtyFlag)   { formats.registerBasicFormats(); }

    void valueTreePropertyChanged (ValueTree&, const Identifier&) override   { dirty = true; }
    void valueTreeChildAdded (ValueTree&, ValueTree&) override               { dirty = true; }
    void valueTreeChildRemoved (ValueTree&, ValueTree&, int) override        { dirty = true; }
    void valueTreeChildOrderChanged (ValueTree&, int, int) override          { dirty = true; }
    void valueTreeRedirected (ValueTree&) override                           { dirty = true; }

    /*  How long a recording is, in samples at the project's rate. -1 if it is missing, can't be read or is
        still empty (being recorded): then nothing is known, and a clip on it is left as it is.
        The answer is remembered until the file changes.
    */
    int64 lengthOf (const File& file, double projectRate)
    {
        if (file == File() || ! file.existsAsFile())
            return -1;

        const auto key = file.getFullPathName();
        const auto size = file.getSize();
        const auto modified = file.getLastModificationTime().toMilliseconds();

        if (const auto found = lengths.find (key); found != lengths.end()
              && found->second.size == size && found->second.modified == modified && exactlyEqual (found->second.projectRate, projectRate))
            return found->second.length;

        int64 length = -1;

        if (std::unique_ptr<AudioFormatReader> reader { formats.createReaderFor (file) }; reader != nullptr && reader->lengthInSamples > 0)
        {
            length = reader->lengthInSamples;

            // A recording made at another rate lasts a different number of project samples.
            if (reader->sampleRate > 0.0 && std::abs (reader->sampleRate - projectRate) > 0.01)
                length = (int64) std::floor ((double) length * projectRate / reader->sampleRate);

            if (length <= 0)
                length = -1;
        }

        lengths[key] = { size, modified, projectRate, length };
        return length;
    }

    struct Known { int64 size, modified; double projectRate; int64 length; };

    bool& dirty;
    AudioFormatManager formats;
    std::map<String, Known> lengths;
    StringArray namesHandedOut;
};

//==============================================================================
Project::Project()
    : tree (makeProject ("Untitled", 48000.0, 120.0, 4, 0, 0, false, 1)),
      watcher (std::make_unique<Watcher> (dirty))
{
    giveMaster();
    tree.addListener (watcher.get());

    // JUCE's usual allowance is about 400 small changes, which one split of a busy midi clip could use up.
    // This keeps some tens of thousands of them (a few megabytes), and never fewer than the last 200 edits.
    undo.setMaxNumberOfStoredUnits (4 * 1024 * 1024, 200);
}

Project::~Project()
{
    tree.removeListener (watcher.get());
}

StringArray Project::namesIn (const File& projectsFolder)
{
    StringArray names;

    for (const auto& child : projectsFolder.findChildFiles (File::findDirectories, false))
        if (child.getChildFile (projectFileName).existsAsFile())
            names.add (child.getFileName());

    names.sortNatural();
    return names;
}

namespace
{
// A name a folder can have. Empty if nothing usable is left of what was asked for.
String legalProjectName (const String& wantedName)
{
    auto legal = File::createLegalFileName (wantedName.trim()).trim();

    // A folder called "." or ".hidden" would be trouble.
    while (legal.startsWithChar ('.'))
        legal = legal.substring (1).trim();

    return legal;
}

// Makes a new, empty project folder (with its media folder) under a name nobody has: "Song", "Song 2"...
File makeProjectFolder (const File& projectsFolder, const String& wantedName)
{
    if (projectsFolder == File())
        return {};

    auto baseName = legalProjectName (wantedName);

    if (baseName.isEmpty())
        baseName = "Untitled";

    auto newFolder = projectsFolder.getChildFile (baseName);

    for (int number = 2; newFolder.exists(); ++number)
        newFolder = projectsFolder.getChildFile (baseName + " " + String (number));

    if (! newFolder.createDirectory().wasOk() || ! newFolder.getChildFile (mediaFolderName).createDirectory().wasOk())
        return {};

    return newFolder;
}

/*  Writes a project's XML beside the real file first, reads it back, and only then puts it in place, so a
    full disk or a crash half way through leaves project.xml as it was.
*/
bool writeSafely (const XmlElement& xml, const File& target)
{
    TemporaryFile temporary (target);

    if (! xml.writeTo (temporary.getFile()) || readProjectXml (temporary.getFile()) == nullptr)
        return false;

    return temporary.overwriteTargetFileWithTemporary();
}
}

bool Project::create (const File& projectsFolder, const String& wantedName, double rate, double tempo, int beats)
{
    const auto newFolder = makeProjectFolder (projectsFolder, wantedName);

    if (newFolder == File())
        return false;

    auto fresh = makeProject (newFolder.getFileName(), sensibleRate (rate), sensibleBpm (tempo),
                              sensibleBeatsPerBar (beats), 0, 0, false, 1);
    fresh.appendChild (makeMaster (fresh), nullptr);   // (every song has its Song master from the start)

    if (const auto xml = fresh.createXml(); xml == nullptr || ! xml->writeTo (newFolder.getChildFile (projectFileName)))
    {
        newFolder.deleteRecursively();   // nothing of anyone's is in it: we made it a moment ago
        return false;
    }

    // Only now, with the new project safely on disk, does it take the old one's place.
    tree.copyPropertiesAndChildrenFrom (fresh, nullptr);
    projectFolder = newFolder;
    ++opened;
    undo.clearUndoHistory();
    watcher->namesHandedOut.clear();
    dirty = false;
    return true;
}

bool Project::open (const File& folderToOpen)
{
    const auto xml = readProjectXml (folderToOpen.getChildFile (projectFileName));

    if (xml == nullptr)
        return false;

    const auto loaded = ValueTree::fromXml (*xml);

    if (! loaded.hasType (ids::PROJECT))
        return false;

    const auto media = folderToOpen.getChildFile (mediaFolderName);
    const auto rate = sensibleRate (numberOf (loaded, ids::sampleRate, 48000.0));

    Mender mender;
    mender.fileLength = [this, media, rate] (const String& fileName) { return watcher->lengthOf (media.getChildFile (fileName), rate); };

    // The folder's name is the project's name: it is what the list of projects shows.
    const auto mended = mender.mend (loaded, folderToOpen.getFileName());

    tree.copyPropertiesAndChildrenFrom (mended, nullptr);
    projectFolder = folderToOpen;
    ++opened;
    undo.clearUndoHistory();
    watcher->namesHandedOut.clear();

    // If something had to be mended, the project is no longer what the file says, and wants saving. A song from
    // before every song had a Song master is given one here (not an undo step), and so wants saving too.
    const auto masterGiven = giveMaster();
    dirty = masterGiven || mended.toXmlString() != loaded.toXmlString();
    return true;
}

bool Project::save()
{
    if (projectFolder == File() || ! projectFolder.isDirectory())
        return false;

    mediaFolder().createDirectory();

    const auto target = projectFolder.getChildFile (projectFileName);
    const auto xml = tree.createXml();

    if (xml == nullptr)
        return false;

    // First to a file beside the real one, which is read back: only a good file goes any further.
    TemporaryFile temporary (target);

    if (! xml->writeTo (temporary.getFile()) || readProjectXml (temporary.getFile()) == nullptr)
        return false;

    // Keep the file we are about to replace, but only if it is a good one: a damaged project.xml must not
    // take the place of a good backup. The backup is made the same careful way.
    if (readProjectXml (target) != nullptr)
    {
        const auto backup = projectFolder.getChildFile (backupFileName);
        TemporaryFile temporaryBackup (backup);

        if (target.copyFileTo (temporaryBackup.getFile()))
            temporaryBackup.overwriteTargetFileWithTemporary();
    }

    if (! temporary.overwriteTargetFileWithTemporary())
        return false;

    dirty = false;
    return true;
}

bool Project::saveAs (const File& projectsFolder, const String& wantedName)
{
    const auto newFolder = makeProjectFolder (projectsFolder, wantedName);

    if (newFolder == File())
        return false;

    // Every recording comes along, not only those a clip plays now: undo can bring back a clip that
    // plays one of the others.
    if (projectFolder != File())
    {
        for (const auto& recording : mediaFolder().findChildFiles (File::findFiles, false))
        {
            if (! recording.copyFileTo (newFolder.getChildFile (mediaFolderName).getChildFile (recording.getFileName())))
            {
                newFolder.deleteRecursively();   // ours: made a moment ago
                return false;
            }
        }
    }

    // The name is not something to undo, and the history stays as it is.
    const auto oldFolder = projectFolder;
    const auto oldName = tree.getProperty (ids::name);
    const bool wasDirty = dirty;

    tree.setProperty (ids::name, newFolder.getFileName(), nullptr);
    projectFolder = newFolder;

    if (! save())
    {
        tree.setProperty (ids::name, oldName, nullptr);
        projectFolder = oldFolder;
        dirty = wasDirty;
        newFolder.deleteRecursively();
        return false;
    }

    return true;
}

bool Project::rename (const String& newName)
{
    const auto legal = legalProjectName (newName);

    if (projectFolder == File() || ! projectFolder.isDirectory() || legal.isEmpty())
        return false;

    if (legal == projectFolder.getFileName())
        return true;

    const auto target = projectFolder.getSiblingFile (legal);

    // Taken, unless it is this very folder under different capitals (the disk doesn't tell those apart).
    if (target.exists() && ! legal.equalsIgnoreCase (projectFolder.getFileName()))
        return false;

    if (! projectFolder.moveFileTo (target))
        return false;

    projectFolder = target;

    // The name changes in the tree and in the file as it stands on disk. Edits not yet saved stay unsaved:
    // renaming is not saving.
    const bool wasDirty = dirty;
    tree.setProperty (ids::name, legal, nullptr);
    dirty = wasDirty;

    if (auto xml = readProjectXml (target.getChildFile (projectFileName)))
    {
        xml->setAttribute (ids::name, legal);
        writeSafely (*xml, target.getChildFile (projectFileName));
    }

    return true;
}

bool Project::isDirty() const                             { return dirty; }
File Project::folder() const                              { return projectFolder; }
File Project::mediaFolder() const                         { return projectFolder == File() ? File() : projectFolder.getChildFile (mediaFolderName); }

File Project::mediaFile (const String& fileName) const
{
    if (projectFolder == File() || ! isPlainFileName (fileName))
        return {};

    return mediaFolder().getChildFile (fileName);
}

File Project::newMediaFile (const String& wantedName) const
{
    if (projectFolder == File())
        return {};

    auto legal = File::createLegalFileName (wantedName.trim()).trim();

    while (legal.startsWithChar ('.'))
        legal = legal.substring (1).trim();

    // "John - Bass.wav" has an extension; "Mr. Smith - Bass" does not.
    auto base = legal, extension = String (".wav");

    if (const auto ending = legal.fromLastOccurrenceOf (".", false, false);
        legal.containsChar ('.') && ending.length() >= 2 && ending.length() <= 4 && ending.containsOnly ("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"))
    {
        base = legal.upToLastOccurrenceOf (".", false, false).trim();
        extension = "." + ending;
    }

    if (base.isEmpty())
        base = "Recording";

    // In use: a file of that name, a clip that plays one (even if the file has gone missing), or a name
    // already handed out and perhaps not written yet.
    StringArray inUse (watcher->namesHandedOut);

    for (const auto& track : tree)
        for (const auto& clip : track)
            if (clip.hasType (ids::CLIP) && clip.hasProperty (ids::file))
                inUse.add (textOf (clip, ids::file));

    const auto media = mediaFolder();
    auto candidate = base + extension;

    for (int number = 2; inUse.contains (candidate, true) || media.getChildFile (candidate).exists(); ++number)
        candidate = base + " " + String (number) + extension;

    watcher->namesHandedOut.add (candidate);
    return media.getChildFile (candidate);
}

//==============================================================================
String Project::name() const                              { return textOf (tree, ids::name); }
double Project::sampleRate() const                        { return sensibleRate (numberOf (tree, ids::sampleRate, 48000.0)); }
double Project::bpm() const                               { return sensibleBpm (numberOf (tree, ids::bpm, 120.0)); }
int Project::beatsPerBar() const                          { return sensibleBeatsPerBar (smallIntOf (tree, ids::beatsPerBar)); }
double Project::samplesPerBeat() const                    { return sampleRate() * 60.0 / bpm(); }

void Project::setTempo (double newBpm, int newBeatsPerBar)
{
    // Clips are placed in samples, so a new tempo moves the grid and not the music.
    if (std::isfinite (newBpm))
        tree.setProperty (ids::bpm, sensibleBpm (newBpm), &undo);

    tree.setProperty (ids::beatsPerBar, sensibleBeatsPerBar (newBeatsPerBar), &undo);
}

bool Project::setSampleRate (double rate)
{
    // Every clip is measured in samples at the project's rate, so the rate can't change under them.
    if (! std::isfinite (rate) || ! exactlyEqual (sensibleRate (rate), rate))
        return false;

    for (const auto& track : tree)
        if (track.getChildWithName (ids::CLIP).isValid())
            return false;

    tree.setProperty (ids::sampleRate, rate, &undo);
    return true;
}

int64 Project::length() const
{
    int64 end = 0;

    for (const auto& track : tree)
        for (const auto& clip : track)
            if (clip.hasType (ids::CLIP))
                end = jmax (end, endOf (clip));

    return end;
}

int64 Project::snapToBeat (int64 position, double fractionOfBeat) const
{
    position = jmax ((int64) 0, position);
    const auto grid = samplesPerBeat() * fractionOfBeat;

    if (! std::isfinite (grid) || grid < 1.0)
        return position;   // no grid, or one finer than a sample: every position is on it

    return (int64) std::llround (std::round ((double) position / grid) * grid);
}

String Project::barsBeats (int64 position) const
{
    position = jmax ((int64) 0, position);

    // Grid lines are rounded to whole samples, so a position on one can be a fraction of a sample short
    // of the beat. The half sample makes sure it still counts as that beat.
    const auto beat = (int64) std::floor (((double) position + 0.5) / samplesPerBeat() + 1.0e-9);
    const auto perBar = (int64) beatsPerBar();

    return String (beat / perBar + 1) + "." + String (beat % perBar + 1);
}

void Project::setLoop (int64 from, int64 to, bool on)
{
    from = jmax ((int64) 0, from);
    to = jmax ((int64) 0, to);

    if (to < from)
        std::swap (from, to);

    tree.setProperty (ids::loopStart, from, &undo);
    tree.setProperty (ids::loopEnd, to, &undo);
    tree.setProperty (ids::loopOn, on && to > from, &undo);   // a loop of no length can't be played
}

void Project::beginEdit (const String& whatItIs)          { undo.beginNewTransaction (whatItIs); }

namespace
{
// What a screen may hand to `set`: a real number (not text, not NaN), or a yes/no.
bool isNumber (const var& value)
{
    return value.isInt() || value.isInt64() || (value.isDouble() && std::isfinite ((double) value));
}

bool isYesNo (const var& value)                           { return value.isBool() || value.isInt() || value.isInt64(); }
}

bool Project::set (const ValueTree& nodeToChange, const Identifier& property, const var& value)
{
    auto node = nodeToChange;

    // Everything not named here is refused: either it has its own function (which keeps clips inside their
    // files, points in order and so on), or it is not something an edit may change (ids, a track's kind).
    if (node.hasType (ids::BANDTAKE) && node.getParent() == tree)
    {
        if (property == ids::name && value.isString() && value.toString().trim().isNotEmpty())
        {
            node.setProperty (property, value.toString().trim(), &undo);
            return true;
        }

        return false;
    }

    if (node.hasType (ids::TRACK) && node.getParent() == tree)
    {
        // A folder holds no sound of its own: it has a name, a colour, a height, mute and solo (for all inside
        // it), and whether it is shown open.
        if (isFolder (node))
        {
            if (property == ids::open && isYesNo (value))
            {
                node.setProperty (property, (bool) value, &undo);
                return true;
            }

            if (! (property == ids::name || property == ids::colour || property == ids::height || property == ids::mute || property == ids::solo))
                return false;
        }

        if (property == ids::name || property == ids::colour)
        {
            if (! value.isString() || (property == ids::colour && value.toString().trim().isEmpty()))
                return false;

            node.setProperty (property, value.toString(), &undo);
            return true;
        }

        if (property == ids::gainDb || property == ids::pan || property == ids::height)
        {
            if (! isNumber (value))
                return false;

            if (property == ids::gainDb)      node.setProperty (property, jlimit (minGainDb, maxGainDb, (double) value), &undo);
            else if (property == ids::pan)    node.setProperty (property, jlimit (-1.0, 1.0, (double) value), &undo);
            else                              node.setProperty (property, (int) jlimit ((int64) minTrackHeight, (int64) maxTrackHeight, (int64) std::llround ((double) value)), &undo);

            return true;
        }

        if (property == ids::mute || property == ids::solo || property == ids::armed)
        {
            if (! isYesNo (value))
                return false;

            node.setProperty (property, (bool) value, &undo);
            return true;
        }

        if (property == ids::member && value.isString())
        {
            node.setProperty (property, value.toString(), &undo);
            tidyInput (node, &undo);   // (a track given a player records through the player: its own input goes, in this step)
            tidyPart (node, &undo);    // (and a player's track is no backing part)
            return true;
        }

        // Backing (see Project.h, BACKING): a part by its own rules, the stem's name, the IMPORT it came from (0: none).
        if (property == ids::part && value.isString())
            return setPart (node, value.toString());

        if (property == ids::stem && value.isString() && ! isMidiTrack (node))
        {
            if (value.toString().trim().isEmpty())  node.removeProperty (property, &undo);
            else                                    node.setProperty (property, value.toString().trim(), &undo);

            return true;
        }

        if (property == ids::backing && isNumber (value) && ! isMidiTrack (node) && ! boolOf (node, ids::bus))
        {
            const auto id = (int) value;

            if (id == 0)
            {
                node.removeProperty (property, &undo);
                return true;
            }

            if (! importWithId (id).isValid())
                return false;

            node.setProperty (property, id, &undo);
            return true;
        }

        // A track's own input (setInput, setMonitor): a whole number, -1 for none.
        if (property == ids::input || property == ids::inputRight)
        {
            if (! isNumber (value) || ! exactlyEqual ((double) value, std::floor ((double) value)) || (double) value < -1.0 || (double) value > (double) highestInput)
                return false;

            const auto n = (int) value;

            if (property == ids::input)
                return setInput (node, n, n >= 0 && inputRightOf (node) != n ? inputRightOf (node) : -1);

            return n < 0 ? setInput (node, inputOf (node), -1)
                         : inputOf (node) >= 0 && setInput (node, inputOf (node), n);
        }

        if (property == ids::monitor && value.isString())
        {
            const auto text = value.toString();

            if (text != "on" && text != "off" && text != "automatic")
                return false;

            return setMonitor (node, text == "on" ? Monitor::on : text == "off" ? Monitor::off : Monitor::automatic);
        }

        // (recordedDb and recordedPan are not set here, and gainDb and pan above leave them alone: see takeLevel)
        // Only an audio track is wet or dry.
        if (property == ids::source && ! isMidiTrack (node) && (value == var ("wet") || (value == var ("dry") && ! boolOf (node, ids::bus))) && value.isString())
        {
            node.setProperty (property, value.toString(), &undo);
            return true;
        }

        return false;
    }

    if (node.hasType (ids::CLIP) && node.getParent().hasType (ids::TRACK) && node.getParent().getParent() == tree)
    {
        if (property == ids::name && value.isString())
        {
            node.setProperty (property, value.toString(), &undo);
            return true;
        }

        if (property == ids::gainDb && isNumber (value))
        {
            node.setProperty (property, jlimit (minGainDb, maxGainDb, (double) value), &undo);
            return true;
        }

        // Muting a clip by hand is allowed whatever its take group: chooseTake is for swapping takes.
        if (property == ids::mute && isYesNo (value))
        {
            node.setProperty (property, (bool) value, &undo);
            return true;
        }

        return false;
    }

    if (node.hasType (ids::MARKER) && node.getParent() == tree)
    {
        if (property == ids::name && value.isString())
        {
            node.setProperty (property, value.toString(), &undo);
            return true;
        }

        if (property == ids::t && isNumber (value))
        {
            node.setProperty (property, jmax ((int64) 0, (int64) std::llround (jlimit (-1.0e18, 1.0e18, (double) value))), &undo);
            return true;
        }
    }

    return false;
}

//==============================================================================
int Project::numTracks() const
{
    int count = 0;

    for (const auto& child : tree)
        if (child.hasType (ids::TRACK))
            ++count;

    return count;
}

ValueTree Project::track (int index) const
{
    if (index < 0)
        return {};

    for (const auto& child : tree)
        if (child.hasType (ids::TRACK) && index-- == 0)
            return child;

    return {};
}

ValueTree Project::trackWithId (int id) const
{
    if (id > 0)
        for (const auto& child : tree)
            if (child.hasType (ids::TRACK) && intOf (child, ids::id) == id)
                return child;

    return {};
}

namespace
{
// A track of this project, and a clip on one.
bool isTrackOf (const ValueTree& project, const ValueTree& track)   { return track.hasType (ids::TRACK) && track.getParent() == project; }
bool isClipOf (const ValueTree& project, const ValueTree& clip)     { return clip.hasType (ids::CLIP) && isTrackOf (project, clip.getParent()); }

ValueTree folderWithId (const ValueTree& project, int id)
{
    if (id > 0)
        for (const auto& child : project)
            if (child.hasType (ids::TRACK) && isFolder (child) && smallIntOf (child, ids::id) == id)
                return child;

    return {};
}

// Is this track (or folder) inside that folder, at any depth?
bool isWithin (const ValueTree& project, const ValueTree& track, int folderId)
{
    auto parent = smallIntOf (track, ids::parent);

    for (int step = 0; parent > 0 && step < 64; ++step)
    {
        if (parent == folderId)
            return true;

        parent = smallIntOf (folderWithId (project, parent), ids::parent);
    }

    return false;
}

void addInOrder (const ValueTree& project, int parentId, Array<ValueTree>& order)
{
    for (const auto& child : project)
        if (child.hasType (ids::TRACK) && smallIntOf (child, ids::parent) == parentId && ! order.contains (child))
        {
            order.add (child);

            if (isFolder (child))
                addInOrder (project, smallIntOf (child, ids::id), order);
        }
}

/** Everything in a folder (tracks, and folders with what is in them) is made to come straight after it, in the
    order it already has; a track or folder whose folder has gone, or that would be inside itself, is in none.
*/
void tidyFolders (ValueTree& project, UndoManager& undo)
{
    for (auto child : project)
    {
        if (! child.hasType (ids::TRACK) || ! child.hasProperty (ids::parent))
            continue;

        const auto parent = smallIntOf (child, ids::parent);

        if (parent <= 0 || ! folderWithId (project, parent).isValid() || parent == smallIntOf (child, ids::id)
            || (isFolder (child) && isWithin (project, folderWithId (project, parent), smallIntOf (child, ids::id))))
            child.removeProperty (ids::parent, &undo);
    }

    Array<ValueTree> order;
    addInOrder (project, 0, order);

    for (int k = 0; k < order.size(); ++k)
        if (const int now = project.indexOf (order.getReference (k)); now != k)
            project.moveChild (now, k, &undo);
}

/** A track that has just been put somewhere among the tracks: if that is in the middle of a folder's tracks it
    belongs to that folder; if it is outside the folder it was in, it has left it.
*/
void settleInFolder (ValueTree& project, const ValueTree& placed, int wasIn, UndoManager& undo)
{
    auto track = placed;
    const int index = project.indexOf (track);
    const auto before = index > 0 ? project.getChild (index - 1) : ValueTree();
    const auto after = project.getChild (index + 1);
    const auto below = after.hasType (ids::TRACK) ? smallIntOf (after, ids::parent) : 0;

    // the folder of what is above, then the folder that one is in, and so on outwards: the first of them that
    // what is below is also in (or that it was in already) is where it is now
    auto candidate = before.hasType (ids::TRACK) ? (isFolder (before) ? smallIntOf (before, ids::id) : smallIntOf (before, ids::parent)) : 0;
    auto now = 0;

    for (int step = 0; candidate > 0 && step < 64; ++step)
    {
        if (candidate == below || candidate == wasIn)
        {
            now = candidate;
            break;
        }

        candidate = smallIntOf (folderWithId (project, candidate), ids::parent);
    }

    if (now != smallIntOf (track, ids::parent))
    {
        if (now > 0)   track.setProperty (ids::parent, now, &undo);
        else           track.removeProperty (ids::parent, &undo);
    }
}
}

ValueTree Project::addTrack (const String& trackName, const String& kind, const String& memberUid, const String& source, int atIndex)
{
    if (! isKind (kind) || kind == "folder")   // (a folder is made with addFolder)
        return {};

    // Tracks are kept ahead of the project's other children (markers), so a track's number is its place.
    const int count = numTracks();
    const int index = atIndex < 0 || atIndex > count ? count : atIndex;
    const int id = takeNextId (tree);

    auto newTrack = makeTrack (id, trackName, kind, trackColours[(size_t) id % std::size (trackColours)], memberUid,
                               sensibleSource (kind, source), 0.0, 0.0, false, false, false, defaultTrackHeight);
    tree.addChild (newTrack, index, &undo);
    settleInFolder (tree, newTrack, 0, undo);
    return newTrack;
}

void Project::removeTrack (const ValueTree& trackToRemove)
{
    if (! (trackToRemove.hasType (ids::TRACK) && trackToRemove.getParent() == tree) || isMaster (trackToRemove))
        return;

    if (isFolder (trackToRemove))   // what is in it is let out (into the folder this one was in), not removed
    {
        const auto outer = smallIntOf (trackToRemove, ids::parent);

        for (auto inside : tree)
            if (inside.hasType (ids::TRACK) && smallIntOf (inside, ids::parent) == smallIntOf (trackToRemove, ids::id))
            {
                if (outer > 0)   inside.setProperty (ids::parent, outer, &undo);
                else             inside.removeProperty (ids::parent, &undo);
            }
    }

    tree.removeChild (trackToRemove, &undo);
    tidyFolders (tree, undo);
}

void Project::removeFolder (const ValueTree& folderToRemove)
{
    if (! (isTrackOf (tree, folderToRemove) && isFolder (folderToRemove)))
        return;

    // The band takes recorded on these tracks: one that is left with nothing in the project is taken away as
    // well, so that the list of takes never offers one that plays nothing.
    std::set<int> passes;

    for (const auto& inside : tracksIn (folderToRemove))
    {
        for (const auto& clip : inside)
            if (clip.hasType (ids::CLIP) && smallIntOf (clip, ids::pass) != 0)
                passes.insert (smallIntOf (clip, ids::pass));

        tree.removeChild (inside, &undo);
    }

    Array<ValueTree> foldersInside;

    for (const auto& child : tree)
        if (child.hasType (ids::TRACK) && isFolder (child) && isWithin (tree, child, smallIntOf (folderToRemove, ids::id)))
            foldersInside.add (child);

    for (const auto& inside : foldersInside)
        tree.removeChild (inside, &undo);

    tree.removeChild (folderToRemove, &undo);

    for (const auto& take : bandTakes())
        if (passes.count (smallIntOf (take, ids::id)) != 0 && clipsOf (take).isEmpty())
            removeBandTake (take);
}

void Project::moveTrack (const ValueTree& trackToMove, int toIndex)
{
    if (! trackToMove.hasType (ids::TRACK) || trackToMove.getParent() != tree)
        return;

    const int from = tree.indexOf (trackToMove);
    const int to = jlimit (0, numTracks() - 1, toIndex);
    const int wasIn = smallIntOf (trackToMove, ids::parent);

    if (from != to)
        tree.moveChild (from, to, &undo);

    if (! isFolder (trackToMove))
        settleInFolder (tree, trackToMove, wasIn, undo);

    tidyFolders (tree, undo);   // (a folder that moved takes its tracks with it; no folder's tracks are left split up)
}

//==============================================================================
// Folders
ValueTree Project::addFolder (const String& folderName, int atIndex)
{
    const int count = numTracks();
    const int index = atIndex < 0 || atIndex > count ? count : atIndex;
    const int id = takeNextId (tree);

    auto folder = makeTrack (id, folderName, "folder", trackColours[(size_t) id % std::size (trackColours)], {}, {},
                             0.0, 0.0, false, false, false, defaultTrackHeight);
    folder.setProperty (ids::open, true, nullptr);
    tree.addChild (folder, index, &undo);
    tidyFolders (tree, undo);   // (it may have been asked for in the middle of another folder's tracks)
    return folder;
}

void Project::setParent (const ValueTree& trackToPlace, const ValueTree& folderOrInvalid)
{
    auto track = trackToPlace;

    if (! isTrackOf (tree, track) || isMaster (track))   // (the Song master is never in a folder)
        return;

    if (isTrackOf (tree, folderOrInvalid) && isFolder (folderOrInvalid))
    {
        // (a folder goes inside another, but never inside itself or anything in it)
        if (folderOrInvalid == track || (isFolder (track) && isWithin (tree, folderOrInvalid, smallIntOf (track, ids::id))))
            return;

        if (smallIntOf (track, ids::parent) == smallIntOf (folderOrInvalid, ids::id))
            return;

        // It becomes the last of the folder's tracks: sent to the end of all the tracks, from where tidying
        // brings it up behind the others.
        track.setProperty (ids::parent, smallIntOf (folderOrInvalid, ids::id), &undo);

        if (const int from = tree.indexOf (track), last = numTracks() - 1; from != last)
            tree.moveChild (from, last, &undo);
    }
    else if (track.hasProperty (ids::parent))
    {
        track.removeProperty (ids::parent, &undo);   // (tidying leaves it just after the folder's remaining tracks)
    }
    else
    {
        return;
    }

    tidyFolders (tree, undo);
}

Array<ValueTree> Project::tracksIn (const ValueTree& folder) const
{
    Array<ValueTree> inside;

    if (isTrackOf (tree, folder) && isFolder (folder))
        for (const auto& child : tree)
            if (child.hasType (ids::TRACK) && ! isFolder (child) && isWithin (tree, child, smallIntOf (folder, ids::id)))
                inside.add (child);

    return inside;
}

bool Project::isInside (const ValueTree& track, const ValueTree& folder) const
{
    return isTrackOf (tree, track) && isTrackOf (tree, folder) && isWithin (tree, track, smallIntOf (folder, ids::id));
}

Array<ValueTree> Project::foldersAbove (const ValueTree& track) const
{
    Array<ValueTree> above;

    for (auto folder = folderOf (track); folder.isValid() && above.size() < 64; folder = folderOf (folder))
        above.add (folder);

    return above;
}

ValueTree Project::folderOf (const ValueTree& track) const
{
    return isTrackOf (tree, track) ? folderWithId (tree, smallIntOf (track, ids::parent)) : ValueTree();
}

//==============================================================================
// Band takes
Array<ValueTree> Project::bandTakes() const
{
    Array<ValueTree> takes;

    for (const auto& child : tree)
        if (child.hasType (ids::BANDTAKE))
            takes.add (child);

    return takes;
}

ValueTree Project::addBandTake (int64 start, const String& takeName)
{
    auto number = 1;

    for (const auto& take : bandTakes())
        if (const auto text = textOf (take, ids::name); text.startsWith ("Take "))
            number = jmax (number, text.substring (5).getIntValue() + 1);

    ValueTree take (ids::BANDTAKE);
    take.setProperty (ids::id, takeNextId (tree), nullptr);
    take.setProperty (ids::name, takeName.trim().isNotEmpty() ? takeName.trim() : "Take " + String (number), nullptr);
    take.setProperty (ids::start, jmax ((int64) 0, start), nullptr);
    take.setProperty (ids::length, (int64) 0, nullptr);
    take.setProperty (ids::when, Time::getCurrentTime().toISO8601 (true), nullptr);
    tree.appendChild (take, &undo);
    return take;
}

void Project::setPass (const ValueTree& clipToMark, const ValueTree& bandTake)
{
    auto clip = clipToMark;

    if (! isClipOf (tree, clip))
        return;

    if (! (bandTake.hasType (ids::BANDTAKE) && bandTake.getParent() == tree))
    {
        clip.removeProperty (ids::pass, &undo);
        return;
    }

    clip.setProperty (ids::pass, smallIntOf (bandTake, ids::id), &undo);

    // The band take is as long as the longest of its clips.
    auto take = bandTake;
    const auto reach = endOf (clip) - intOf (take, ids::start);

    if (reach > intOf (take, ids::length))
        take.setProperty (ids::length, reach, &undo);
}

Array<ValueTree> Project::clipsOf (const ValueTree& bandTake) const
{
    Array<ValueTree> clips;

    if (const auto id = smallIntOf (bandTake, ids::id); id > 0 && bandTake.hasType (ids::BANDTAKE) && bandTake.getParent() == tree)
        for (const auto& track : tree)
            if (track.hasType (ids::TRACK))
                for (const auto& clip : track)
                    if (clip.hasType (ids::CLIP) && smallIntOf (clip, ids::pass) == id)
                        clips.add (clip);

    return clips;
}

void Project::chooseBandTake (const ValueTree& bandTake)
{
    const auto id = smallIntOf (bandTake, ids::id);
    const auto chosen = clipsOf (bandTake);

    if (chosen.isEmpty())
        return;

    // The rule, kept simple: on the tracks the band's takes are on, choosing a take makes those tracks sound
    // that take and nothing else wherever any band take reaches.
    //   - its own clips are heard (and anything else of their take groups that overlaps them gives way);
    //   - every other band take's clips are muted entirely, not only where this one covers them: a shorter
    //     take must not be followed by the tail of a longer one;
    //   - any other clip on those tracks (one recorded or put there by hand, not as part of a band take)
    //     is muted if it overlaps the stretch any band take covers. An overdub meant to be heard with
    //     whichever take is chosen belongs on a track of its own.
    for (const auto& clip : chosen)
        chooseTake (clip);

    int64 from = std::numeric_limits<int64>::max(), to = 0;

    for (const auto& take : bandTakes())
    {
        from = jmin (from, intOf (take, ids::start));
        to = jmax (to, intOf (take, ids::start) + intOf (take, ids::length));
    }

    for (const auto& track : tree)
    {
        if (! track.hasType (ids::TRACK))
            continue;

        auto bandTrack = false;

        for (const auto& clip : track)
            bandTrack = bandTrack || (clip.hasType (ids::CLIP) && smallIntOf (clip, ids::pass) > 0);

        if (! bandTrack)
            continue;

        for (auto clip : track)
        {
            if (! clip.hasType (ids::CLIP) || boolOf (clip, ids::mute))
                continue;

            const auto pass = smallIntOf (clip, ids::pass);

            if ((pass > 0 && pass != id) || (pass == 0 && intOf (clip, ids::start) < to && endOf (clip) > from))
                clip.setProperty (ids::mute, true, &undo);
        }
    }
}

void Project::addLeftOut (const ValueTree& bandTake, const LeftOut& out)
{
    if (! (bandTake.hasType (ids::BANDTAKE) && bandTake.getParent() == tree) || out.member.isEmpty())
        return;

    ValueTree node (ids::LEFTOUT);
    node.setProperty (ids::member, out.member, nullptr);
    node.setProperty (ids::name, out.name, nullptr);
    node.setProperty (ids::why, out.why, nullptr);
    ValueTree (bandTake).appendChild (node, &undo);
}

std::vector<Project::LeftOut> Project::leftOutOf (const ValueTree& bandTake) const
{
    std::vector<LeftOut> found;

    for (const auto& child : bandTake)
        if (child.hasType (ids::LEFTOUT))
            found.push_back ({ textOf (child, ids::member), textOf (child, ids::name), textOf (child, ids::why) });

    return found;
}

ValueTree Project::chosenBandTake() const
{
    // The band take that is heard: the one with the most of its own clips un-muted (the newest, if two tie).
    // So a take still counts as the chosen one after one of its tracks has been recorded over or muted by hand.
    ValueTree best;
    int most = 0;

    for (const auto& take : bandTakes())
    {
        int heard = 0;

        for (const auto& clip : clipsOf (take))
            heard += boolOf (clip, ids::mute) ? 0 : 1;

        if (heard > 0 && heard >= most)
        {
            most = heard;
            best = take;
        }
    }

    return best;
}

void Project::removeBandTake (const ValueTree& bandTake)
{
    if (! (bandTake.hasType (ids::BANDTAKE) && bandTake.getParent() == tree))
        return;

    const auto wasChosen = chosenBandTake() == bandTake;

    for (auto clip : clipsOf (bandTake))
        clip.getParent().removeChild (clip, &undo);

    tree.removeChild (bandTake, &undo);

    // The band is never left silent by this: with the chosen take gone, the newest that remains is chosen.
    if (const auto left = bandTakes(); wasChosen && ! left.isEmpty())
        chooseBandTake (left.getLast());
}

//==============================================================================
// Effects
ValueTree Project::addEffect (const ValueTree& trackToAddTo, const String& pluginIdentifier, const String& effectName)
{
    auto track = trackToAddTo;

    if (! isTrackOf (tree, track) || textOf (track, ids::kind) != "audio" || pluginIdentifier.isEmpty())
        return {};

    ValueTree effect (ids::FX);
    effect.setProperty (ids::id, takeNextId (tree), nullptr);
    effect.setProperty (ids::name, effectName, nullptr);
    effect.setProperty (ids::plugin, pluginIdentifier, nullptr);
    effect.setProperty (ids::state, String(), nullptr);
    effect.setProperty (ids::bypass, false, nullptr);
    track.appendChild (effect, &undo);
    return effect;
}

void Project::removeEffect (const ValueTree& effect)
{
    if (effect.hasType (ids::FX) && isTrackOf (tree, effect.getParent()))
        effect.getParent().removeChild (effect, &undo);
}

void Project::moveEffect (const ValueTree& effect, int by)
{
    auto track = effect.getParent();

    if (! effect.hasType (ids::FX) || ! isTrackOf (tree, track))
        return;

    const auto all = effectsOf (track);
    const auto at = all.indexOf (effect);
    const auto to = jlimit (0, all.size() - 1, at + by);

    if (at >= 0 && to != at)
        track.moveChild (track.indexOf (effect), track.indexOf (all.getReference (to)), &undo);
}

void Project::setEffectBypassed (const ValueTree& effectToSet, bool bypassed)
{
    auto effect = effectToSet;

    if (effect.hasType (ids::FX) && isTrackOf (tree, effect.getParent()))
        effect.setProperty (ids::bypass, bypassed, &undo);
}

void Project::setEffectState (const ValueTree& effectToSet, const String& base64)
{
    auto effect = effectToSet;

    if (effect.hasType (ids::FX) && textOf (effect, ids::state) != base64)
        effect.setProperty (ids::state, base64, nullptr);
}

ValueTree Project::effectWithId (int id) const
{
    for (const auto& track : tree)
        if (track.hasType (ids::TRACK))
            for (const auto& child : track)
                if (child.hasType (ids::FX) && smallIntOf (child, ids::id) == id)
                    return child;

    return {};
}

Array<ValueTree> Project::effectsOf (const ValueTree& track) const
{
    Array<ValueTree> found;

    if (isTrackOf (tree, track))
        for (const auto& child : track)
            if (child.hasType (ids::FX))
                found.add (child);

    return found;
}

//==============================================================================
// Buses
bool Project::isBus (const ValueTree& track) const      { return isTrackOf (tree, track) && textOf (track, ids::kind) == "audio" && boolOf (track, ids::bus); }
bool Project::isMaster (const ValueTree& track) const   { return isBus (track) && boolOf (track, ids::master); }

ValueTree Project::masterTrack() const
{
    for (const auto& child : tree)
        if (isMaster (child))
            return child;

    return {};
}

bool Project::giveMaster()
{
    if (masterTrack().isValid())
        return false;

    // the last of the tracks (tracks come before the project's other children)
    tree.addChild (makeMaster (tree), numTracks(), nullptr);
    return true;
}

Array<ValueTree> Project::buses() const
{
    Array<ValueTree> found;

    for (const auto& child : tree)
        if (isBus (child) && ! isMaster (child))
            found.add (child);

    return found;
}

ValueTree Project::addBus (const String& busName, bool master)
{
    if (master && masterTrack().isValid())
        return {};

    auto made = addTrack (busName, "audio", {}, "wet");

    if (made.isValid())
    {
        made.setProperty (ids::bus, true, &undo);

        if (master)
            made.setProperty (ids::master, true, &undo);
    }

    return made;
}

ValueTree Project::outputOf (const ValueTree& track) const
{
    if (! isTrackOf (tree, track) || isBus (track) || textOf (track, ids::kind) != "audio" || ! track.hasProperty (ids::output))
        return {};

    const auto to = trackWithId (smallIntOf (track, ids::output));
    return isBus (to) && ! isMaster (to) ? to : ValueTree();
}

void Project::setOutput (const ValueTree& trackToSet, const ValueTree& busOrInvalid)
{
    auto track = trackToSet;

    if (! isTrackOf (tree, track) || isBus (track) || textOf (track, ids::kind) != "audio")
        return;

    if (isBus (busOrInvalid) && ! isMaster (busOrInvalid))
        track.setProperty (ids::output, smallIntOf (busOrInvalid, ids::id), &undo);
    else if (track.hasProperty (ids::output))
        track.removeProperty (ids::output, &undo);
}

Array<Project::Send> Project::sendsOf (const ValueTree& track) const
{
    Array<Send> found;

    if (isTrackOf (tree, track) && ! isBus (track) && textOf (track, ids::kind) == "audio")
        for (const auto& child : track)
            if (child.hasType (ids::SEND))
                if (const auto to = trackWithId (smallIntOf (child, ids::to)); isBus (to) && ! isMaster (to))
                    found.add ({ to, jlimit (minGainDb, maxGainDb, numberOf (child, ids::gainDb, 0.0)) });

    return found;
}

void Project::setSend (const ValueTree& trackToSet, const ValueTree& busToSendTo, double gainDb, bool on)
{
    auto track = trackToSet;

    if (! isTrackOf (tree, track) || isBus (track) || textOf (track, ids::kind) != "audio" || ! isBus (busToSendTo) || isMaster (busToSendTo))
        return;

    const auto busId = smallIntOf (busToSendTo, ids::id);

    for (int i = track.getNumChildren(); --i >= 0;)
        if (auto child = track.getChild (i); child.hasType (ids::SEND) && smallIntOf (child, ids::to) == busId)
        {
            if (on)   child.setProperty (ids::gainDb, jlimit (minGainDb, maxGainDb, gainDb), &undo);
            else      track.removeChild (i, &undo);

            return;
        }

    if (on)
    {
        ValueTree send (ids::SEND);
        send.setProperty (ids::to, busId, nullptr);
        send.setProperty (ids::gainDb, jlimit (minGainDb, maxGainDb, gainDb), nullptr);
        track.appendChild (send, &undo);
    }
}

Array<ValueTree> Project::tracksFor (const String& memberUid, const String& kind, const String& source) const
{
    const auto wanted = sensibleSource (kind, source);
    Array<ValueTree> found;

    for (const auto& child : tree)
        if (child.hasType (ids::TRACK) && textOf (child, ids::member) == memberUid && textOf (child, ids::kind) == kind
              && sensibleSource (kind, textOf (child, ids::source)) == wanted && smallIntOf (child, ids::pluginOut) <= 0)
            found.add (child);

    return found;
}

int Project::pluginOutOf (const ValueTree& track) const
{
    return isTrackOf (tree, track) && textOf (track, ids::kind) == "audio" ? jmax (0, smallIntOf (track, ids::pluginOut)) : 0;
}

ValueTree Project::addOutputTrack (const String& trackName, const String& memberUid, int pair, int atIndex)
{
    if (pair <= 0 || memberUid.isEmpty())
        return {};

    auto track = addTrack (trackName, "audio", memberUid, "wet", atIndex);

    if (track.isValid())
    {
        track.setProperty (ids::pluginOut, pair, &undo);
        track.setProperty (ids::mute, true, &undo);
    }

    return track;
}

Array<ValueTree> Project::outputTracksFor (const String& memberUid) const
{
    Array<ValueTree> found;

    for (const auto& child : tree)
        if (child.hasType (ids::TRACK) && textOf (child, ids::member) == memberUid && pluginOutOf (child) > 0)
            found.add (child);

    return found;
}

//==============================================================================
// A track's own input (see Project.h, docs/track-inputs-plan.md section 1).
bool Project::takesInput (const ValueTree& track) const     { return isTrackOf (tree, track) && mayHaveInput (track); }
bool Project::takesMonitor (const ValueTree& track) const   { return isTrackOf (tree, track) && mayMonitor (track); }

bool Project::setInput (const ValueTree& trackToChange, int left, int right)
{
    auto track = trackToChange;

    if (! takesInput (track) || left > highestInput || right > highestInput || (left >= 0 && right == left))
        return false;

    if (left >= 0 && track.hasProperty (ids::part))   // (a backing part plays a file and nothing else: takesPart)
        return false;

    if (left < 0)
    {
        track.removeProperty (ids::input, &undo);
        track.removeProperty (ids::inputRight, &undo);
        return true;
    }

    track.setProperty (ids::input, left, &undo);

    if (right >= 0)  track.setProperty (ids::inputRight, right, &undo);
    else             track.removeProperty (ids::inputRight, &undo);

    return true;
}

int Project::inputOf (const ValueTree& track) const          { return takesInput (track) ? inputNumber (track, ids::input) : -1; }

int Project::inputRightOf (const ValueTree& track) const
{
    const auto left = inputOf (track), right = left >= 0 ? inputNumber (track, ids::inputRight) : -1;
    return right != left ? right : -1;
}

bool Project::setMonitor (const ValueTree& trackToChange, Monitor monitor)
{
    auto track = trackToChange;

    if (! takesMonitor (track))
        return false;

    if (monitor == Monitor::automatic)   track.removeProperty (ids::monitor, &undo);
    else                                 track.setProperty (ids::monitor, monitor == Monitor::on ? "on" : "off", &undo);

    return true;
}

Monitor Project::monitorOf (const ValueTree& track) const
{
    if (! takesMonitor (track))
        return Monitor::automatic;

    const auto text = textOf (track, ids::monitor);
    return text == "on" ? Monitor::on : text == "off" ? Monitor::off : Monitor::automatic;
}

//==============================================================================
// The level a recording took (see Project.h). Read as numbers whatever the tree holds: a project read from a file
// holds text.
bool Project::takesLevel (const ValueTree& track) const
{
    return isTrackOf (tree, track) && textOf (track, ids::kind) == "audio" && ! boolOf (track, ids::bus)
        && sensibleSource ("audio", textOf (track, ids::source)) == "wet" && textOf (track, ids::member).isNotEmpty();
}

bool Project::takeLevel (const ValueTree& trackToSet, double db, double pan)
{
    if (! takesLevel (trackToSet) || ! std::isfinite (db) || ! std::isfinite (pan))
        return false;

    auto track = trackToSet;
    const var level (jlimit (minGainDb, maxGainDb, db)), place (jlimit (-1.0, 1.0, pan));
    track.setProperty (ids::gainDb, level, &undo);
    track.setProperty (ids::pan, place, &undo);
    track.setProperty (ids::recordedDb, level, &undo);
    track.setProperty (ids::recordedPan, place, &undo);
    return true;
}

bool Project::hasRecordedLevel (const ValueTree& track) const
{
    const auto missing = std::numeric_limits<double>::quiet_NaN();
    return takesLevel (track) && std::isfinite (numberOf (track, ids::recordedDb, missing)) && std::isfinite (numberOf (track, ids::recordedPan, missing));
}

double Project::recordedDb (const ValueTree& track) const    { return hasRecordedLevel (track) ? jlimit (minGainDb, maxGainDb, numberOf (track, ids::recordedDb, 0.0)) : 0.0; }
double Project::recordedPan (const ValueTree& track) const   { return hasRecordedLevel (track) ? jlimit (-1.0, 1.0, numberOf (track, ids::recordedPan, 0.0)) : 0.0; }

bool Project::levelUntouched (const ValueTree& track) const
{
    if (! hasRecordedLevel (track))
        return false;

    // (far finer than any fader or typed value moves by, and wide enough for a number that has been to a file and back)
    if (std::abs (numberOf (track, ids::gainDb, 0.0) - recordedDb (track)) > 1.0e-3 || std::abs (numberOf (track, ids::pan, 0.0) - recordedPan (track)) > 1.0e-4)
        return false;

    for (const auto& child : track)
        if (child.hasType (ids::AUTOMATION) && child.getNumChildren() > 0)   // (a lane with no point in it changes nothing)
            return false;

    return true;
}

//==============================================================================
// Copies
namespace
{
bool isWetOfPlayer (const Project& p, const ValueTree& t)
{
    return t.hasType (ids::TRACK) && textOf (t, ids::kind) == "audio" && textOf (t, ids::source) == "wet"
        && textOf (t, ids::member).isNotEmpty() && ! p.isBus (t) && p.pluginOutOf (t) == 0;
}

bool isCopyOfPlayer (const Project& p, const ValueTree& t)
{
    return t.hasType (ids::TRACK) && textOf (t, ids::member).isNotEmpty() && ! p.isBus (t) && p.pluginOutOf (t) == 0
        && (textOf (t, ids::kind) == "midi" || (textOf (t, ids::kind) == "audio" && textOf (t, ids::source) == "dry"));
}

bool sameFolder (const ValueTree& a, const ValueTree& b)   { return smallIntOf (a, ids::parent) == smallIntOf (b, ids::parent); }
}

ValueTree Project::copyOf (const ValueTree& wetTrack) const
{
    if (isTrackOf (tree, wetTrack) && isWetOfPlayer (*this, wetTrack))
        for (const auto& other : tree)
            if (isCopyOfPlayer (*this, other) && textOf (other, ids::member) == textOf (wetTrack, ids::member) && sameFolder (other, wetTrack))
                return other;

    return {};
}

ValueTree Project::wetOf (const ValueTree& copy) const
{
    if (isTrackOf (tree, copy) && isCopyOfPlayer (*this, copy))
        for (const auto& other : tree)
            if (isWetOfPlayer (*this, other) && textOf (other, ids::member) == textOf (copy, ids::member) && sameFolder (other, copy))
                return copyOf (other) == copy ? other : ValueTree();   // (the first wet track's copy is the first such copy)

    return {};
}

void Project::showCopy (const ValueTree& wetTrack, bool show)
{
    if (! copyOf (wetTrack).isValid() || copyShown (wetTrack) == show)
        return;

    if (show)   ValueTree (wetTrack).setProperty (ids::showCopy, true, &undo);
    else        ValueTree (wetTrack).removeProperty (ids::showCopy, &undo);
}

ValueTree Project::trackFor (const String& memberUid, const String& kind, const String& source) const
{
    const auto wanted = sensibleSource (kind, source);

    for (const auto& child : tree)
        if (child.hasType (ids::TRACK) && textOf (child, ids::member) == memberUid && textOf (child, ids::kind) == kind
              && sensibleSource (kind, textOf (child, ids::source)) == wanted && smallIntOf (child, ids::pluginOut) <= 0)
            return child;

    return {};
}

ValueTree Project::addAudioClip (const ValueTree& onTrack, const String& fileName, int64 start, int64 clipLength, int64 offset)
{
    if (! isTrackOf (tree, onTrack) || isMidiTrack (onTrack) || isFolder (onTrack) || ! isPlainFileName (fileName) || clipLength <= 0)
        return {};

    start = jmax ((int64) 0, start);
    offset = jmax ((int64) 0, offset);

    // Never more than the recording holds. If it can't be read, the caller is believed.
    if (const auto available = watcher->lengthOf (mediaFile (fileName), sampleRate()); available > 0)
    {
        if (offset >= available)
            return {};

        clipLength = jmin (clipLength, available - offset);
    }

    const int id = takeNextId (tree);
    auto clip = makeClip (id, File::createFileWithoutCheckingPath (fileName).getFileNameWithoutExtension(),
                          start, clipLength, fileName, offset, 0.0, 0, 0, false, takeId());
    ValueTree (onTrack).appendChild (clip, &undo);
    return clip;
}

ValueTree Project::addMidiClip (const ValueTree& onTrack, int64 start, int64 clipLength)
{
    if (! isTrackOf (tree, onTrack) || ! isMidiTrack (onTrack) || clipLength <= 0)
        return {};

    const int id = takeNextId (tree);
    auto clip = makeClip (id, textOf (onTrack, ids::name), jmax ((int64) 0, start), clipLength, {}, 0, 0.0, 0, 0, false, takeId());
    ValueTree (onTrack).appendChild (clip, &undo);
    return clip;
}

ValueTree Project::clipWithId (int id) const
{
    if (id > 0)
        for (const auto& child : tree)
            if (child.hasType (ids::TRACK))
                for (const auto& clip : child)
                    if (clip.hasType (ids::CLIP) && intOf (clip, ids::id) == id)
                        return clip;

    return {};
}

void Project::removeClip (const ValueTree& clip)
{
    // Only the clip goes. Its recording stays in media/, so undo can bring the clip back.
    if (isClipOf (tree, clip))
        clip.getParent().removeChild (clip, &undo);
}

void Project::moveClip (const ValueTree& clipToMove, int64 newStart, const ValueTree& toTrack)
{
    if (! isClipOf (tree, clipToMove) || whyFixed (clipToMove).isNotEmpty())
        return;

    // (nor onto a track of a separated song: it would be taken into its edit group)
    if (toTrack.isValid() && toTrack != clipToMove.getParent() && partsInForce (importOf (toTrack)))
        return;

    auto clip = clipToMove;
    auto from = clip.getParent();

    if (toTrack.isValid() && toTrack != from)
    {
        // Audio can't go on a midi track or midi on an audio one: such a move is not made at all.
        if (! isTrackOf (tree, toTrack) || isMidiTrack (toTrack) != isMidiTrack (from))
            return;

        from.removeChild (clip, &undo);
        ValueTree (toTrack).appendChild (clip, &undo);
    }

    clip.setProperty (ids::start, jmax ((int64) 0, newStart), &undo);
}

void Project::trimClip (const ValueTree& clipToTrim, int64 newStart, int64 newEnd)
{
    if (! isClipOf (tree, clipToTrim) || whyFixed (clipToTrim).isNotEmpty())
        return;

    auto clip = clipToTrim;
    const bool midi = isMidiTrack (clip.getParent());
    const auto start = intOf (clip, ids::start), end = endOf (clip), offset = jmax ((int64) 0, intOf (clip, ids::offset));
    const auto untrimmedStart = start - offset;   // where the start of the file, or of the midi clip's own time, sits

    // How far each edge may go.
    int64 earliest = 0, latest = std::numeric_limits<int64>::max();

    if (! midi)
    {
        const auto available = watcher->lengthOf (mediaFile (textOf (clip, ids::file)), sampleRate());

        if (available > offset)
        {
            earliest = jmax ((int64) 0, untrimmedStart);
            latest = untrimmedStart + available;
        }
        else
        {
            // The recording can't be read (or the clip is somehow outside it): the clip may be made
            // smaller, but never wider than it is, because nothing says there is sound there.
            earliest = start;
            latest = end;
        }
    }

    const bool startMoves = newStart != start;
    latest = jmax (latest, earliest + 1);   // (a clip somehow outside its own recording: still an order to keep to)
    newStart = jlimit (earliest, latest - 1, newStart);
    newEnd = jlimit (earliest + 1, latest, newEnd);

    // A clip always has some length. Whichever edge was dragged across the other stops one sample short.
    if (newEnd <= newStart)
    {
        if (startMoves && newEnd == end)
            newStart = newEnd - 1;
        else
            newEnd = newStart + 1;
    }

    if (newStart == start && newEnd == end)
        return;

    auto newOffset = offset + (newStart - start);

    if (newOffset < 0)
    {
        // Only a midi clip gets here: its start was dragged to before its own beginning. Its notes move
        // later inside it by that much, so they stay where they are on the timeline.
        for (auto child : clip)
            if (isTimed (child))
                child.setProperty (ids::t, intOf (child, ids::t) - newOffset, &undo);

        newOffset = 0;
    }

    clip.setProperty (ids::start, newStart, &undo);
    clip.setProperty (ids::length, newEnd - newStart, &undo);
    clip.setProperty (ids::offset, newOffset, &undo);
    refitFades (clip, undo);
}

ValueTree Project::splitClip (const ValueTree& clipToSplit, int64 at)
{
    if (! isClipOf (tree, clipToSplit) || whyFixed (clipToSplit).isNotEmpty())
        return {};

    auto left = clipToSplit;
    const auto start = intOf (left, ids::start), end = endOf (left), offset = intOf (left, ids::offset);

    if (at <= start || at >= end)
        return {};

    auto onTrack = left.getParent();
    const bool midi = isMidiTrack (onTrack);
    const auto leftLength = at - start, rightLength = end - at;

    // The right half starts as a copy, so it has the same file, gain, mute and take group.
    auto right = left.createCopy();
    right.setProperty (ids::id, takeNextId (tree), nullptr);
    right.setProperty (ids::start, at, nullptr);
    right.setProperty (ids::length, rightLength, nullptr);

    // The cut itself gets no fade: the two halves played together must sound like the whole.
    right.setProperty (ids::fadeIn, 0, nullptr);
    right.setProperty (ids::fadeOut, jmin (intOf (left, ids::fadeOut), rightLength), nullptr);

    if (! midi)
    {
        right.setProperty (ids::offset, offset + leftLength, nullptr);
    }
    else
    {
        // See the top of this file for what happens to notes.
        const auto cut = offset + leftLength;   // the split, in the clip's own time
        std::map<String, ValueTree> inForce;    // the last of each lasting setting before the cut
        std::set<String> setAtCut;              // those set afresh exactly at the cut: nothing to repeat
        std::set<String> notesCut;              // the notes still sounding at the cut

        for (const auto& child : right)
        {
            const auto t = intOf (child, ids::t);

            if (child.hasType (ids::NOTE))
            {
                if (t < cut && t + intOf (child, ids::length) > cut)
                    notesCut.insert (noteKey (channelOf (child), smallIntOf (child, ids::note)));
            }
            else if (const auto key = settingKey (child); key.isNotEmpty())
            {
                if (t < cut)
                    inForce[key] = child;
                else if (t == cut)
                    setAtCut.insert (key);
            }
        }

        for (int i = right.getNumChildren(); --i >= 0;)
        {
            auto child = right.getChild (i);

            if (! isTimed (child))
                continue;

            const auto t = intOf (child, ids::t);
            const auto childEnd = child.hasType (ids::NOTE) ? t + intOf (child, ids::length) : t + 1;

            if (t >= cut)
            {
                child.setProperty (ids::t, t - cut, nullptr);
            }
            else
            {
                // (a note still sounding at the cut included: it stays whole in the left half and sounds to its
                //  end from there. Starting its tail afresh here would strike it a second time.)
                right.removeChild (i, nullptr);
            }
        }

        int index = 0;

        for (const auto& [key, setting] : inForce)
        {
            // Pressure on a note only matters while that note sounds: it goes with the note.
            const bool pressureOnNote = setting.hasType (ids::EVENT) && textOf (setting, ids::status) == "polyAftertouch";

            if (setAtCut.count (key) != 0
                 || (pressureOnNote && notesCut.count (noteKey (channelOf (setting), smallIntOf (setting, ids::d1))) == 0))
                continue;

            auto repeated = setting.createCopy();
            repeated.setProperty (ids::t, 0, nullptr);
            right.addChild (repeated, index++, nullptr);
        }

        right.setProperty (ids::offset, 0, nullptr);

        for (int i = left.getNumChildren(); --i >= 0;)
        {
            auto child = left.getChild (i);

            if (! isTimed (child))
                continue;

            const auto t = intOf (child, ids::t);

            if (t >= cut)
                left.removeChild (i, &undo);
        }
    }

    left.setProperty (ids::length, leftLength, &undo);
    left.setProperty (ids::fadeIn, jmin (intOf (left, ids::fadeIn), leftLength), &undo);
    left.setProperty (ids::fadeOut, 0, &undo);

    onTrack.addChild (right, onTrack.indexOf (left) + 1, &undo);
    return right;
}

ValueTree Project::duplicateClip (const ValueTree& clip, int64 newStart)
{
    if (! isClipOf (tree, clip))
        return {};

    // The copy is its own clip, not another take of the original: it gets a take group to itself.
    auto copy = clip.createCopy();
    copy.setProperty (ids::id, takeNextId (tree), nullptr);
    copy.setProperty (ids::start, jmax ((int64) 0, newStart), nullptr);
    copy.setProperty (ids::take, takeId(), nullptr);

    auto onTrack = clip.getParent();
    onTrack.addChild (copy, onTrack.indexOf (clip) + 1, &undo);
    return copy;
}

void Project::setFades (const ValueTree& clipToFade, int64 fadeIn, int64 fadeOut)
{
    if (! isClipOf (tree, clipToFade))
        return;

    auto clip = clipToFade;
    fitFades (intOf (clip, ids::length), fadeIn, fadeOut);
    clip.setProperty (ids::fadeIn, fadeIn, &undo);
    clip.setProperty (ids::fadeOut, fadeOut, &undo);
}

void Project::markDoubled (const ValueTree& clip)
{
    if (isClipOf (tree, clip) && ! isMidiTrack (clip.getParent()) && textOf (clip.getParent(), ids::source) == "wet"
        && pluginOutOf (clip.getParent()) == 0 && ! isBus (clip.getParent()))
        ValueTree (clip).setProperty (ids::doubled, true, &undo);
}

bool Project::isDoubled (const ValueTree& track) const
{
    if (isTrackOf (tree, track))
        for (const auto& clip : track)
            if (clip.hasType (ids::CLIP) && boolOf (clip, ids::doubled) && ! boolOf (clip, ids::mute))
                return true;

    return false;
}

Array<ValueTree> Project::clipsOverlapping (const ValueTree& onTrack, int64 from, int64 to) const
{
    Array<ValueTree> found;

    // An empty stretch means a moment: the clips that are sounding at `from`.
    if (to <= from)
        to = from + 1;

    for (const auto& clip : onTrack)
        if (clip.hasType (ids::CLIP) && intOf (clip, ids::start) < to && endOf (clip) > from)
            found.add (clip);

    std::stable_sort (found.begin(), found.end(),
                      [] (const ValueTree& a, const ValueTree& b) { return intOf (a, ids::start) < intOf (b, ids::start); });
    return found;
}

//==============================================================================
int Project::takeId()                                     { return takeNextId (tree); }
int Project::newTakeGroup()                               { return takeId(); }

Array<ValueTree> Project::takesOf (const ValueTree& clip) const
{
    Array<ValueTree> takes;
    const auto group = intOf (clip, ids::take);

    if (! isClipOf (tree, clip))
        return takes;

    if (group <= 0)
    {
        takes.add (clip);   // in no group: it is its own only take
        return takes;
    }

    for (const auto& child : tree)
        if (child.hasType (ids::TRACK))
            for (const auto& other : child)
                if (other.hasType (ids::CLIP) && intOf (other, ids::take) == group)
                    takes.add (other);

    return takes;
}

void Project::chooseTake (const ValueTree& clip)
{
    if (! isClipOf (tree, clip))
        return;

    const auto start = intOf (clip, ids::start), end = endOf (clip);

    // The takes that would sound at the same time as this one give way; a part of the group somewhere
    // else on the timeline (after a split) keeps whichever take was chosen there.
    for (auto other : takesOf (clip))
    {
        if (other == clip)
        {
            other.setProperty (ids::mute, false, &undo);
            continue;
        }

        const auto otherStart = intOf (other, ids::start), otherEnd = endOf (other);
        const auto shared = jmin (end, otherEnd) - jmax (start, otherStart);

        if (shared <= 0)
            continue;

        // A piece that only reaches a little way in at one end, no further than the fade there, is joined
        // to this clip by a crossfade (a punch-in is recorded like that). It is a neighbour, not a rival.
        const bool neighbourBefore = otherStart < start && otherEnd < end
                                       && shared <= jmax (intOf (clip, ids::fadeIn), intOf (other, ids::fadeOut));
        const bool neighbourAfter = otherStart > start && otherEnd > end
                                       && shared <= jmax (intOf (clip, ids::fadeOut), intOf (other, ids::fadeIn));

        if (! neighbourBefore && ! neighbourAfter)
            other.setProperty (ids::mute, true, &undo);
    }
}

void Project::setTakeGroup (const ValueTree& clip, int group)
{
    // Only a group that exists: one a clip has, or one newTakeGroup gave out. Who is heard doesn't change
    // here; chooseTake decides that.
    if (isClipOf (tree, clip) && group > 0 && group < smallIntOf (tree, ids::nextId))
        ValueTree (clip).setProperty (ids::take, group, &undo);
}

//==============================================================================
ValueTree Project::addNote (const ValueTree& clip, int64 t, int64 noteLength, int note, int velocity, int channel)
{
    if (! isClipOf (tree, clip) || ! isMidiTrack (clip.getParent()))
        return {};

    auto newNote = makeNote (t, noteLength, note, velocity, channel);
    ValueTree (clip).addChild (newNote, indexForTime (clip, intOf (newNote, ids::t)), &undo);
    return newNote;
}

void Project::removeNote (const ValueTree& note)
{
    if (note.hasType (ids::NOTE) && isClipOf (tree, note.getParent()))
        note.getParent().removeChild (note, &undo);
}

void Project::moveNote (const ValueTree& noteToMove, int64 t, int64 noteLength, int noteNumber, int velocity)
{
    if (! noteToMove.hasType (ids::NOTE) || ! isClipOf (tree, noteToMove.getParent()))
        return;

    auto note = noteToMove;
    auto clip = note.getParent();
    t = jmax ((int64) 0, t);

    note.setProperty (ids::t, t, &undo);
    note.setProperty (ids::length, jmax ((int64) 1, noteLength), &undo);
    note.setProperty (ids::note, jlimit (0, 127, noteNumber), &undo);
    note.setProperty (ids::velocity, jlimit (1, 127, velocity), &undo);

    // Keep the clip's notes in order of time. A note that is still between its neighbours stays put.
    const int index = clip.indexOf (note), last = clip.getNumChildren() - 1;
    const bool afterPrevious = index == 0 || intOf (clip.getChild (index - 1), ids::t) <= t;
    const bool beforeNext = index == last || intOf (clip.getChild (index + 1), ids::t) >= t;

    if (afterPrevious && beforeNext)
        return;

    int newIndex = 0;   // where it ends up: after every other note or controller that is not later

    for (const auto& other : clip)
        if (other != note && intOf (other, ids::t) <= t)
            ++newIndex;

    clip.moveChild (index, newIndex, &undo);
}

ValueTree Project::addCC (const ValueTree& clip, int64 t, int number, int value, int channel)
{
    if (! isClipOf (tree, clip) || ! isMidiTrack (clip.getParent()))
        return {};

    auto controller = makeController (t, number, value, channel);
    ValueTree (clip).addChild (controller, indexForTime (clip, intOf (controller, ids::t)), &undo);
    return controller;
}

void Project::removeCC (const ValueTree& cc)
{
    if (cc.hasType (ids::CC) && isClipOf (tree, cc.getParent()))
        cc.getParent().removeChild (cc, &undo);
}

ValueTree Project::addEvent (const ValueTree& clip, int64 t, const String& status, int d1, int d2, int channel)
{
    if (! isClipOf (tree, clip) || ! isMidiTrack (clip.getParent()) || ! isStatus (status))
        return {};

    auto event = makeEvent (t, status, d1, d2, channel);
    ValueTree (clip).addChild (event, indexForTime (clip, intOf (event, ids::t)), &undo);
    return event;
}

void Project::removeEvent (const ValueTree& event)
{
    if (event.hasType (ids::EVENT) && isClipOf (tree, event.getParent()))
        event.getParent().removeChild (event, &undo);
}

//==============================================================================
ValueTree Project::automation (const ValueTree& onTrack, const String& parameter, bool createIfMissing)
{
    if (! isTrackOf (tree, onTrack) || (parameter != "gain" && parameter != "pan"))
        return {};

    for (const auto& child : onTrack)
        if (child.hasType (ids::AUTOMATION) && textOf (child, ids::parameter) == parameter)
            return child;

    if (! createIfMissing)
        return {};

    auto lane = makeAutomation (parameter);
    ValueTree (onTrack).appendChild (lane, &undo);
    return lane;
}

ValueTree Project::addPoint (const ValueTree& lane, int64 t, double value)
{
    if (! lane.hasType (ids::AUTOMATION) || ! isTrackOf (tree, lane.getParent()) || ! std::isfinite (value))
        return {};

    t = jmax ((int64) 0, t);
    value = sensibleAutomationValue (textOf (lane, ids::parameter), value);
    const int index = firstPointAfter (lane, t);

    // A line can only have one value at a time: a point on top of another replaces its value.
    if (index > 0)
    {
        if (auto before = lane.getChild (index - 1); intOf (before, ids::t) == t)
        {
            before.setProperty (ids::value, value, &undo);
            return before;
        }
    }

    auto point = makePoint (t, value);
    ValueTree (lane).addChild (point, index, &undo);
    return point;
}

double Project::valueAt (const ValueTree& lane, int64 t, double valueIfEmpty) const
{
    const int count = lane.getNumChildren();

    if (count == 0)
        return valueIfEmpty;

    const int after = firstPointAfter (lane, t);

    if (after == 0)
        return numberOf (lane.getChild (0), ids::value, valueIfEmpty);   // before the first point: its value

    const auto a = lane.getChild (after - 1);
    const auto valueA = numberOf (a, ids::value, valueIfEmpty);

    if (after == count)
        return valueA;                                                   // after the last point: its value

    const auto b = lane.getChild (after);
    const auto timeA = intOf (a, ids::t), timeB = intOf (b, ids::t);

    if (timeB <= timeA)
        return valueA;

    const auto along = (double) (t - timeA) / (double) (timeB - timeA);
    return valueA + (numberOf (b, ids::value, valueA) - valueA) * along;
}

void Project::movePoint (const ValueTree& pointToMove, int64 t, double value)
{
    auto point = pointToMove;
    auto lane = point.getParent();

    if (! point.hasType (ids::POINT) || ! lane.hasType (ids::AUTOMATION) || ! isTrackOf (tree, lane.getParent()) || ! std::isfinite (value))
        return;

    t = jmax ((int64) 0, t);
    point.setProperty (ids::value, sensibleAutomationValue (textOf (lane, ids::parameter), value), &undo);

    // Two points can't share a moment. Dragged onto another point's time, this one keeps its own time
    // (the other point is not destroyed just because the mouse passed over it).
    for (const auto& other : lane)
        if (other != point && intOf (other, ids::t) == t)
            return;

    point.setProperty (ids::t, t, &undo);

    int newIndex = 0;

    for (const auto& other : lane)
        if (other != point && intOf (other, ids::t) < t)
            ++newIndex;

    if (const int index = lane.indexOf (point); index != newIndex)
        lane.moveChild (index, newIndex, &undo);
}

void Project::removePoint (const ValueTree& point)
{
    if (point.hasType (ids::POINT) && point.getParent().hasType (ids::AUTOMATION) && isTrackOf (tree, point.getParent().getParent()))
        point.getParent().removeChild (point, &undo);
}

//==============================================================================
ValueTree Project::addMarker (int64 t, const String& markerName)
{
    auto marker = makeMarker (takeNextId (tree), jmax ((int64) 0, t), markerName);
    tree.appendChild (marker, &undo);
    return marker;
}

void Project::removeMarker (const ValueTree& marker)
{
    if (marker.hasType (ids::MARKER) && marker.getParent() == tree)
        tree.removeChild (marker, &undo);
}

//==============================================================================
// BACKING (Project.h): a song brought in from outside, and the parts separated from it
const StringArray& Project::partNames()
{
    static const StringArray all (partWords, (int) std::size (partWords));
    return all;
}

ValueTree Project::addImport (const ImportInfo& info)
{
    if (info.name.trim().isEmpty() || ! isPlainFileName (info.file))
        return {};

    ValueTree v (ids::IMPORT);
    v.setProperty (ids::id, takeNextId (tree), nullptr);
    v.setProperty (ids::name, info.name.trim(), nullptr);
    v.setProperty (ids::file, info.file, nullptr);
    v.setProperty (ids::sourceName, File::createFileWithoutCheckingPath (info.sourceName).getFileName(), nullptr);   // (never a path)

    if (info.sourceRate > 0.0 && std::isfinite (info.sourceRate))   v.setProperty (ids::sourceRate, info.sourceRate, nullptr);
    if (info.sourceChannels > 0)                                    v.setProperty (ids::sourceChannels, info.sourceChannels, nullptr);
    if (std::isfinite (info.lufs))                                  v.setProperty (ids::lufs, info.lufs, nullptr);
    if (std::isfinite (info.peak))                                  v.setProperty (ids::peak, info.peak, nullptr);

    v.setProperty (ids::when, Time::getCurrentTime().toISO8601 (true), nullptr);
    v.setProperty (ids::gainDb, std::isfinite (info.gainDb) ? jlimit (minGainDb, maxGainDb, info.gainDb) : 0.0, nullptr);
    tree.appendChild (v, &undo);   // (after the tracks, as markers and band takes are)
    return v;
}

Array<ValueTree> Project::imports() const
{
    Array<ValueTree> all;

    for (const auto& child : tree)
        if (child.hasType (ids::IMPORT))
            all.add (child);

    return all;
}

ValueTree Project::importWithId (int id) const
{
    if (id > 0)
        for (const auto& child : tree)
            if (child.hasType (ids::IMPORT) && smallIntOf (child, ids::id) == id)
                return child;

    return {};
}

bool Project::hasBacking (const ValueTree& track) const   { return isTrackOf (tree, track) && smallIntOf (track, ids::backing) > 0; }

ValueTree Project::importOf (const ValueTree& track) const
{
    return hasBacking (track) ? importWithId (smallIntOf (track, ids::backing)) : ValueTree();
}

ValueTree Project::originalOf (const ValueTree& import) const
{
    if (import.hasType (ids::IMPORT) && import.getParent() == tree)
        for (const auto& child : tree)
            if (child.hasType (ids::TRACK) && smallIntOf (child, ids::backing) == smallIntOf (import, ids::id) && ! child.hasProperty (ids::stem))
                return child;

    return {};
}

Array<ValueTree> Project::partTracksOf (const ValueTree& import) const
{
    Array<ValueTree> parts;

    if (import.hasType (ids::IMPORT) && import.getParent() == tree)
        for (const auto& child : tree)
            if (child.hasType (ids::TRACK) && smallIntOf (child, ids::backing) == smallIntOf (import, ids::id) && child.hasProperty (ids::stem))
                parts.add (child);

    return parts;
}

bool Project::takesPart (const ValueTree& track) const   { return isTrackOf (tree, track) && mayHavePart (track); }

bool Project::setPart (const ValueTree& trackToChange, const String& part)
{
    auto track = trackToChange;

    if (! takesPart (track))
        return false;

    if (part.isEmpty() || part == "none")
    {
        track.removeProperty (ids::part, &undo);
        return true;
    }

    if (! isPartName (part))
        return false;

    track.setProperty (ids::part, part, &undo);
    track.removeProperty (ids::partWas, &undo);   // (given one by hand: nothing to give back any more)
    return true;
}

String Project::partOf (const ValueTree& track) const
{
    const auto part = textOf (track, ids::part);
    return isTrackOf (tree, track) && mayHavePart (track) && isPartName (part) ? part : String();
}

bool Project::mixLikeOtherTracks (const ValueTree& import)
{
    auto any = false;

    if (import.hasType (ids::IMPORT) && import.getParent() == tree)
        for (auto child : tree)
            if (child.hasType (ids::TRACK) && smallIntOf (child, ids::backing) == smallIntOf (import, ids::id) && partOf (child).isNotEmpty())
            {
                child.setProperty (ids::partWas, partOf (child), &undo);
                child.removeProperty (ids::part, &undo);
                any = true;
            }

    return any;
}

bool Project::leavePartsOutAgain (const ValueTree& import)
{
    auto any = false;

    if (import.hasType (ids::IMPORT) && import.getParent() == tree)
        for (auto child : tree)
            if (child.hasType (ids::TRACK) && smallIntOf (child, ids::backing) == smallIntOf (import, ids::id)
                && mayHavePart (child) && isPartName (textOf (child, ids::partWas)))
            {
                child.setProperty (ids::part, textOf (child, ids::partWas), &undo);
                child.removeProperty (ids::partWas, &undo);
                any = true;
            }

    return any;
}

bool Project::partsInForce (const ValueTree& import) const
{
    if (import.hasType (ids::IMPORT) && import.getParent() == tree)
        for (const auto& child : tree)
            if (child.hasType (ids::TRACK) && smallIntOf (child, ids::backing) == smallIntOf (import, ids::id) && partOf (child).isNotEmpty())
                return true;

    return false;
}

String Project::whyFixed (const ValueTree& clip) const
{
    // (until the views move an edit group together: docs/stem-split-plan.md appendix A 3, "The backing clips move as one")
    // (Mix them like other tracks clears the tracks' parts, so partsInForce is false and the clips move alone again)
    if (const auto import = isClipOf (tree, clip) ? importOf (clip.getParent()) : ValueTree(); partsInForce (import))
        return possessiveOf (textOf (import, ids::name)) + " parts can't be moved or cut yet: they'd stop lining up. "
               "Experimental > Mix them like other tracks lets you, but then everyone hears every part.";

    return {};
}

bool Project::moveStretch (const ValueTree& fromTrack, const ValueTree& toTrack, int64 from, int64 to, int64 crossfade)
{
    if (! isTrackOf (tree, fromTrack) || ! isTrackOf (tree, toTrack) || fromTrack == toTrack
         || isMidiTrack (fromTrack) || isMidiTrack (toTrack) || isFolder (fromTrack) || isFolder (toTrack)
         || ! fromTrack.hasProperty (ids::stem) || ! toTrack.hasProperty (ids::stem)
         || smallIntOf (fromTrack, ids::backing) <= 0 || smallIntOf (fromTrack, ids::backing) != smallIntOf (toTrack, ids::backing)
         || to <= from)
        return false;

    // Half the crossover on each side of a cut; never so long that the moved stretch's own two crossovers overlap.
    const auto half = jmax ((int64) 0, jmin (crossfade / 2, (to - from) / 2));

    Array<ValueTree> clips;

    for (const auto& clip : fromTrack)
        if (clip.hasType (ids::CLIP) && ! boolOf (clip, ids::mute) && intOf (clip, ids::start) < to && endOf (clip) > from)
            clips.add (clip);

    if (clips.isEmpty())
        return false;

    auto moved = false;

    for (auto clip : clips)
    {
        const auto start = intOf (clip, ids::start), end = endOf (clip), offset = intOf (clip, ids::offset);
        auto lo = jmax (start, from), hi = jmin (end, to);

        // (an end nearer the clip's own edge than half a crossover goes to that edge: no crossover is squeezed in there)
        if (lo - start < half)   lo = start;
        if (end - hi < half)     hi = end;

        // What was moved out of it before is not moved again: only the stretches between its gaps. Where one of them
        // meets an old gap, the two gaps join and the new stretch crosses over with the old one, at the old gap's end.
        std::vector<std::pair<int64, int64>> wanted { { lo, hi } };

        for (const auto& old : clip)
            if (old.hasType (ids::GAP))
            {
                const auto g0 = start + (intOf (old, ids::from) - offset), g1 = start + (intOf (old, ids::to) - offset);
                std::vector<std::pair<int64, int64>> left;

                for (const auto& [a, b] : wanted)
                {
                    if (g1 <= a || g0 >= b)   { left.push_back ({ a, b }); continue; }
                    if (a < g0)               left.push_back ({ a, g0 });
                    if (g1 < b)               left.push_back ({ g1, b });
                }

                wanted.swap (left);
            }

        for (const auto& [a, b] : wanted)
        {
            if (b <= a)
                continue;

            const auto h = jmin (half, (b - a) / 2);   // half of each crossover, centred on the gap's ends

            // The clip stays whole: the stretch becomes a gap in it, in the file's own samples.
            ValueTree gap (ids::GAP);
            gap.setProperty (ids::from, offset + (a - start), nullptr);
            gap.setProperty (ids::to, offset + (b - start), nullptr);
            gap.setProperty (ids::fadeIn, 2 * h, nullptr);
            clip.appendChild (gap, &undo);

            // The stretch on the other part, fading in and out across the same crossovers the gap's ends make.
            const auto movedStart = a > start ? a - h : start, movedEnd = b < end ? b + h : end;
            auto piece = clip.createCopy();
            piece.removeAllChildren (nullptr);   // (none of the clip's own gaps: what it plays is the stretch, whole)
            piece.setProperty (ids::id, takeNextId (tree), nullptr);
            piece.setProperty (ids::take, takeId(), nullptr);   // (a take group of its own: it is no take of anything beneath it)
            piece.setProperty (ids::start, movedStart, nullptr);
            piece.setProperty (ids::length, movedEnd - movedStart, nullptr);
            piece.setProperty (ids::offset, offset + (movedStart - start), nullptr);
            piece.setProperty (ids::fadeIn, a > start ? 2 * h : intOf (clip, ids::fadeIn), nullptr);
            piece.setProperty (ids::fadeOut, b < end ? 2 * h : intOf (clip, ids::fadeOut), nullptr);
            piece.setProperty (ids::adds, true, nullptr);
            ValueTree (toTrack).appendChild (piece, &undo);
            moved = true;
        }
    }

    return moved;
}

//==============================================================================
// COLOUR CODING
const std::vector<ColourScheme>& colourSchemes()
{
    //                          drums       guitar      bass        keys        vocals      other       (two more players)
    static const std::vector<ColourScheme> all {
        { "Live Room",      { 0xffe5647a, 0xfff7a64f, 0xff4f9df7, 0xffb58cf2, 0xff5fd38d, 0xff8a94a6, 0xff4fd3d9, 0xffe8d24a } },
        { "Bold",           { 0xffe53e3e, 0xfff6921e, 0xff2f7fe6, 0xff9b51e0, 0xff27ae60, 0xff7f8794, 0xff00b8c4, 0xfff2c81d } },
        { "Pastel",         { 0xfff4a3b0, 0xfff8cf9c, 0xffa3c8f8, 0xffd0b8f5, 0xffa8e0bd, 0xffb4bac6, 0xffa3e3e6, 0xfff1e6a0 } },
        { "Neon",           { 0xffff3b6b, 0xffff9f1c, 0xff2ec4ff, 0xffc77dff, 0xff3dff9a, 0xff9aa3b5, 0xff00f5d4, 0xfffaff00 } },
        { "Earth",          { 0xffc8553d, 0xffd9a441, 0xff4f7cac, 0xff8e6c8a, 0xff7ba05b, 0xff8c8577, 0xff5b9a94, 0xffc9b27c } },
        { "Colour-blind safe", { 0xffd55e00, 0xffe69f00, 0xff56b4e9, 0xffcc79a7, 0xff009e73, 0xff999999, 0xfff0e442, 0xff0072b2 } },
    };

    return all;
}

int instrumentInName (const String& trackName)
{
    const auto name = trackName.toLowerCase();
    StringArray words;
    words.addTokens (name.replaceCharacters ("-_()[]/.,:+&'", "             "), " ", {});
    words.removeEmptyStrings();

    // a long word is looked for anywhere ("drumkit", "vocals"); a short one must stand alone ("hat", not "that")
    const auto says = [&] (std::initializer_list<const char*> anywhere, std::initializer_list<const char*> alone)
    {
        for (auto* word : anywhere)
            if (name.contains (word))
                return true;

        for (auto* word : alone)
            if (words.contains (word))
                return true;

        return false;
    };

    enum { drums, guitar, bass, keys, vocals };

    if (says ({ "bass drum", "kick", "snare", "drum", "cymbal", "overhead", "percussion", "hihat", "crash", "tambourine", "cowbell" },
              { "kit", "tom", "toms", "hat", "hats", "ride", "oh", "perc", "cajon", "shaker" }))
        return drums;

    if (says ({ "bass" }, {}))
        return bass;

    if (says ({ "vocal", "voice", "singer", "choir", "harmon" }, { "vox", "mic", "bgv", "bv", "sing" }))
        return vocals;

    if (says ({ "keys", "keyboard", "piano", "synth", "organ", "rhodes", "wurli", "mellotron" }, { "key", "pad", "pads" }))
        return keys;

    if (says ({ "guitar", "electric", "acoustic", "rhythm", "strat", "tele", "les paul", "banjo", "mandolin", "ukulele" }, { "gtr", "gtrs", "lead", "solo", "riff" }))
        return guitar;

    return -1;
}

Colour ownColourOf (const ValueTree& track)
{
    auto source = track;
    const auto member = textOf (track, ids::member);

    if (member.isNotEmpty())
        for (const auto& other : track.getParent())
            if (other.hasType (ids::TRACK) && textOf (other, ids::member) == member)
            {
                source = other;
                break;
            }

    const auto colour = Colour::fromString (textOf (source, ids::colour));
    return colour.isTransparent() ? Colour (0xff4f9df7) : colour.withAlpha (1.0f);
}

Colour colourFor (const ValueTree& track, ColourBy by, int schemeIndex, const std::function<int (const String&)>& instrumentOfMember)
{
    if (by == ColourBy::own)
        return ownColourOf (track);

    const auto& schemes = colourSchemes();
    const auto& scheme = schemes[(size_t) jlimit (0, (int) schemes.size() - 1, schemeIndex)];
    const auto member = textOf (track, ids::member);
    auto slot = neutralColour;

    if (textOf (track, ids::kind) == "folder")
    {
        // a folder is not an instrument or a player: the neutral colour
    }
    else if (by == ColourBy::instrument)
    {
        auto instrument = instrumentInName (textOf (track, ids::name));

        if (instrument < 0 && member.isNotEmpty() && instrumentOfMember != nullptr)
            instrument = instrumentOfMember (member);

        if (isPositiveAndBelow (instrument, neutralColour))
            slot = instrument;
    }
    else if (member.isNotEmpty())
    {
        // players in the order their first tracks stand in the song
        static const int slots[] = { 0, 1, 2, 3, 4, 6, 7 };
        StringArray seen;

        for (const auto& other : track.getParent())
            if (other.hasType (ids::TRACK) && textOf (other, ids::member).isNotEmpty())
            {
                seen.addIfNotAlreadyThere (textOf (other, ids::member));

                if (textOf (other, ids::member) == member)
                    break;
            }

        slot = slots[(size_t) jmax (0, seen.size() - 1) % std::size (slots)];
    }

    return Colour (scheme.colours[slot]);
}
}
