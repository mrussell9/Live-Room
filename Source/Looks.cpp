#include "Looks.h"
#include "Engine.h"
#include "StageArt.h"
#include "Amp.h"

namespace looks
{
namespace
{
const char* const followsPlugin = "plugin";
const char* const followsSound = "sound";
const char* const boardPicture = "picture";
const char* const boardReal = "real";
const char* const boardOwn = "own";
const char* const noBoard = "none";
constexpr int mostPedals = 4, usualPedals = 3;

bool stringedType (const Member& m)   { return m.type == InstrumentType::guitar || m.type == InstrumentType::bass; }

// One to four pedals, from a stored word; 0 for anything else (not chosen, "none", a word from another build).
int pedalsIn (const String& board)
{
    const auto n = board.getIntValue();
    return n >= 1 && n <= mostPedals && board == String (n) ? n : 0;
}

String boardItem (int pedals)   { return "nam_board_" + String (jlimit (1, mostPedals, pedals)); }
}

//==============================================================================
String stackItem (const String& head, const String& cab)   { return "nam_" + head + "_" + cab; }

StringArray boardChoices()   { return { noBoard, "1", "2", "3", "4" }; }

bool known (const String& head, const String& cab, const String& board)
{
    return (head.isEmpty() || amp::headLooks().contains (head))
        && (cab.isEmpty() || amp::cabLooks().contains (cab))
        && (board.isEmpty() || boardChoices().contains (board));
}

StringArray everyItem()
{
    StringArray out;

    for (const auto& head : amp::headLooks())
        for (const auto& cab : amp::cabLooks())
            out.add (stackItem (head, cab));

    for (int n = 1; n <= mostPedals; ++n)
        out.add (boardItem (n));

    return out;
}

//==============================================================================
Rig rigFor (const Asked& a)
{
    Rig r;

    if (! a.stringed || ! a.hasPlugin)   // (1: keys, drums, a microphone; Direct)
        return r;

    r.follows = a.own.isNotEmpty() ? followsPlugin : a.builtIn ? followsSound : "";

    if (a.noAmp)                         // (1: No amp hides the whole rig)
        return r;

    // what stands there with nothing chosen and no look-alike (4, the built-in amp; 5, any other plugin)
    const auto head = a.builtIn ? (a.soundHead.isNotEmpty() ? a.soundHead : String ("plain")) : String (a.bass ? "bass" : "plain");
    const auto cab  = a.builtIn ? (a.soundCab.isNotEmpty() ? a.soundCab : String ("2x12")) : String (a.bass ? "4x10" : "2x12");
    const auto chose = a.head.isNotEmpty() || a.cab.isNotEmpty();

    if (chose)                           // (2: each part stands alone, the other as it would be)
    {
        r.amp.add (stackItem (a.head.isNotEmpty() ? a.head : head, a.cab.isNotEmpty() ? a.cab : cab));
    }
    else
    {
        if (a.own.isNotEmpty())          // (3: the look-alike, and behind it the generic amp for a spot that lacks its picture)
            r.amp.add (a.own);

        r.amp.add (stackItem (head, cab));
    }

    r.generic = chose || a.own.isEmpty();

    // The board belongs to the look that is shown (section 6's table).
    r.boardKind = ! r.generic ? boardOwn : a.builtIn ? boardReal : boardPicture;
    r.boardIsPicture = r.boardKind == boardPicture;

    if (a.board == noBoard)
        return r;

    if (! r.generic)
        r.board = a.ownBoard;
    else if (a.builtIn)
        r.board = a.pedals > 0 ? boardItem (a.pedals) : String();   // (the player's real board: an empty one is no board)
    else
        r.board = boardItem (pedalsIn (a.board) > 0 ? pedalsIn (a.board) : usualPedals);

    return r;
}

//==============================================================================
Asked askedFor (const Member& m)
{
    Asked a;
    a.stringed = stringedType (m);
    a.bass = m.type == InstrumentType::bass;
    a.hasPlugin = m.plugin.has_value();
    a.noAmp = m.amp == noAmp;

    if (! a.stringed)
        return a;   // (nothing else is looked at for it)

    a.head = m.ampHead;
    a.cab = m.ampCab;
    a.board = m.ampBoard;

    // The look-alike for one of the three, from today's code, untouched (plan section 5: Phase 2 changes only where
    // these two words come from). Both answer nothing for an instrument set to No amp, and a picker still has to know
    // what its look would follow: then they are asked about a stand-in that holds only what they read, shown.
    if (m.usesAmp())
    {
        a.own = stage::ampItemFor (m);
        a.ownBoard = stage::boardItemFor (m);
    }
    else if (a.noAmp && m.followsPlugin())
    {
        Member shown;
        shown.type = m.type;
        shown.plugin = m.plugin;
        shown.toneKingColour = m.toneKingColour;
        shown.nollyHead = m.nollyHead;
        shown.nollyCab = m.nollyCab;
        shown.darkglassPedal = m.darkglassPedal;
        shown.darkglassCab = m.darkglassCab;
        a.own = stage::ampItemFor (shown);
        a.ownBoard = stage::boardItemFor (shown);
    }

    // The built-in amp: by what the instrument's plugin is, so that it is the built-in amp while it loads too (its
    // sounds and its board are then not known yet: plain, 2x12 and no board until it has arrived).
    a.builtIn = m.plugin.has_value() && amp::isAmp (*m.plugin);

    if (const auto* builtIn = dynamic_cast<const amp::Processor*> (m.processor()))
    {
        // (the looks the band gave the files, as the Amp page shows them; none chosen, or a file gone: empty)
        const auto lookOf = [builtIn] (const amp::Processor::Chosen& c, const StringArray& all)
        {
            if (const auto s = builtIn->sounds().find (c.id); s && all.contains (s->look))
                return s->look;

            return String();
        };

        a.builtIn = true;
        a.soundHead = lookOf (builtIn->ampSound(), amp::headLooks());
        a.soundCab = lookOf (builtIn->cab(), amp::cabLooks());
        a.pedals = builtIn->board().size();
    }

    return a;
}

Rig rigOf (const Member& m)   { return rigFor (askedFor (m)); }

Rig rigIfShown (const Member& m)
{
    auto a = askedFor (m);
    a.noAmp = false;
    return rigFor (a);
}

//==============================================================================
var describe (const Rig& r)
{
    auto* o = new DynamicObject();
    Array<var> amp;

    for (const auto& item : r.amp)
        amp.add (item);

    o->setProperty ("amp", amp);
    o->setProperty ("board", r.board);
    o->setProperty ("boardIsPicture", r.boardIsPicture);
    o->setProperty ("generic", r.generic);
    o->setProperty ("follows", r.follows);
    o->setProperty ("boardKind", r.boardKind);
    return var (o);
}

String runTableTests (const File& in, const File& out)
{
    const auto root = JSON::parse (in);

    if (! root.isObject() || ! root["rigs"].isArray() || ! root["words"].isArray())
        return "could not read " + in.getFullPathName();

    const auto list = [] (const StringArray& words)
    {
        Array<var> made;

        for (const auto& w : words)
            made.add (w);

        return var (made);
    };

    Array<var> rigs, knowns;

    for (const auto& c : *root["rigs"].getArray())
    {
        Asked a;
        a.stringed = (bool) c["stringed"];
        a.bass = (bool) c["bass"];
        a.hasPlugin = (bool) c["hasPlugin"];
        a.noAmp = (bool) c["noAmp"];
        a.head = c["head"].toString();
        a.cab = c["cab"].toString();
        a.board = c["board"].toString();
        a.own = c["own"].toString();
        a.ownBoard = c["ownBoard"].toString();
        a.builtIn = (bool) c["builtIn"];
        a.soundHead = c["soundHead"].toString();
        a.soundCab = c["soundCab"].toString();
        a.pedals = (int) c["pedals"];
        rigs.add (describe (rigFor (a)));
    }

    for (const auto& w : *root["words"].getArray())
        knowns.add (known (w[0].toString(), w[1].toString(), w[2].toString()));

    auto* answers = new DynamicObject();
    var keep (answers);
    answers->setProperty ("rigs", rigs);
    answers->setProperty ("known", knowns);
    answers->setProperty ("heads", list (amp::headLooks()));
    answers->setProperty ("cabs", list (amp::cabLooks()));
    answers->setProperty ("boards", list (boardChoices()));
    answers->setProperty ("items", list (everyItem()));

    if (! out.replaceWithText (JSON::toString (keep)))
        return "could not write " + out.getFullPathName();

    return {};
}
}
