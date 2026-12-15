#include "Looks.h"
#include "Engine.h"
#include "StageArt.h"
#include "Amp.h"
#include "AmpPage.h"   // (amp::paints)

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
const char* const slate = "slate";   // the Boost's paint (page.json "board.boost"; Tests/amp_looks.py holds it)
const char* const cream = "cream";   // what the Pedals page paints a pedal whose paint it does not know (AmpPage.cpp, board::paintOf)
constexpr int mostPedals = 4, usualPedals = 3;   // a picture-only set: what the player can pick, and what stands unpicked
constexpr int mostKnobs = 4, boostKnobs = 2;     // (the Boost: page.json "board.boost", layout 2)

// Six spots are at least what the built-in amp's board can hold (the Boost and its added pedals), so "the first six"
// cannot leave a pedal out by accident (docs/room-pedals-plan.md section 3). An amp given more needs the owner's word
// on what the floor then shows, and the Gear sidebar's "6 of n" line.
static_assert (floorSpots >= amp::pedalPlaces + 1, "the floor has fewer spots than the built-in amp's board has places");

bool stringedType (const Member& m)   { return m.type == InstrumentType::guitar || m.type == InstrumentType::bass; }

// One to four pedals, from a stored word; 0 for anything else (not chosen, "none", a word from another build).
int pedalsIn (const String& board)
{
    const auto n = board.getIntValue();
    return n >= 1 && n <= mostPedals && board == String (n) ? n : 0;
}

String boardItem (int pedals)   { return "nam_board_" + String (jlimit (1, floorSpots, pedals)); }
String bodyItem (int knobs)     { return "nam_pedal_" + String (jlimit (1, mostKnobs, knobs)); }

/*  The lot the picture-only pedals' paints are drawn by. Written out here, and not juce::Random, so that it is the
    same in every build and on every computer for good: a band's colours must not change with a library. FNV-1a (64 bit)
    over the seed's UTF-8 bytes gives the start; each draw is one step of SplitMix64. Tests/amp_looks.py has the same
    sums in Python and holds the answers against them. */
struct Lot
{
    explicit Lot (const String& seed)
    {
        for (auto* p = seed.toRawUTF8(); *p != 0; ++p)
        {
            state ^= (uint64) (uint8) *p;
            state *= 1099511628211ull;
        }
    }

    int below (int n)   // 0 to n - 1
    {
        state += 0x9e3779b97f4a7c15ull;
        auto z = state;
        z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull;
        z = (z ^ (z >> 27)) * 0x94d049bb133111ebull;
        z ^= z >> 31;
        return (int) (z % (uint64) n);
    }

    uint64 state = 14695981039346656037ull;
};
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

    for (int n = 1; n <= floorSpots; ++n)
        out.add (boardItem (n));

    out.addArray (pedalBodies());
    return out;
}

StringArray pedalBodies()
{
    StringArray out;

    for (int k = 1; k <= mostKnobs; ++k)
        out.add (bodyItem (k));

    return out;
}

//==============================================================================
FloorPedal floorPedal (bool boost, const amp::PedalLook* look, const StringArray& paints)
{
    if (boost)
        return { bodyItem (boostKnobs), slate };

    // The floor never disagrees with the Pedals page (the coordinator, 2026-12-15): a paint the table does not have is
    // drawn as the page draws it (board::paintOf: Cream; a table with no Cream, its first paint).
    const auto paintAsThePageDraws = [&paints] (const String& id)
    {
        return paints.contains (id) ? id : paints.contains (cream) || paints.isEmpty() ? String (cream) : paints[0];
    };

    if (look == nullptr)   // (nothing known of it: Level alone, no paint)
        return { bodyItem (1), paintAsThePageDraws ({}) };

    const auto knobs = 1 + (look->drive ? 1 : 0) + (look->tone ? 1 : 0) + (look->blend ? 1 : 0);   // (Level, which every pedal has)
    return { bodyItem (knobs), paintAsThePageDraws (look->paint) };
}

Array<FloorPedal> pictureOnlyPedals (int n, const String& seed, const StringArray& paints)
{
    static constexpr int knobs[mostPedals] = { 2, 3, 4, 1 };   // (the set's knobs, as the first pictures of it had them)

    StringArray all;

    for (const auto& p : paints)   // (each paint once, none without a name)
        if (p.isNotEmpty())
            all.addIfNotAlreadyThere (p);

    // All four are always drawn, and the first n taken: so one pedal more or fewer changes no other pedal's paint.
    Lot lot (seed);
    StringArray left;   // the paints not yet used
    String last;
    Array<FloorPedal> out;

    for (int k = 0; k < mostPedals; ++k)
    {
        auto choices = left;
        choices.removeString (last);

        if (choices.isEmpty())   // (every paint has been used: all of them again, but not the neighbour's)
        {
            left = all;
            choices = left;
            choices.removeString (last);

            if (choices.isEmpty())   // (one paint in all: it is what there is)
                choices = left;
        }

        const auto paint = choices.isEmpty() ? String (slate) : choices[lot.below (choices.size())];
        left.removeString (paint);
        last = paint;

        if (k < jlimit (1, mostPedals, n))
            out.add (FloorPedal { bodyItem (knobs[k]), paint });
    }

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
    {
        r.board = a.ownBoard;   // (a look-alike's own board picture: its pedals are in it)
    }
    else if (a.builtIn)
    {
        // the player's real pedals, in their order, the first six of them; an empty board is no board
        for (int i = 0; i < jmin (floorSpots, a.floor.size()); ++i)
            r.pedals.add (a.floor.getReference (i));

        r.board = r.pedals.isEmpty() ? String() : boardItem (r.pedals.size());
    }
    else
    {
        r.pedals = pictureOnlyPedals (pedalsIn (a.board) > 0 ? pedalsIn (a.board) : usualPedals, a.seed, a.paints);
        r.board = boardItem (r.pedals.size());
    }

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
    a.seed = m.uid.isNotEmpty() ? m.uid : String (m.id);   // (the uid: the number changes when a saved player comes back)

    for (const auto& p : amp::paints())
        a.paints.add (p.id);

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

        // its board as the floor shows it: each pedal's knobs and paint as the library has them (a pedal's repaint or a
        // change of the board shows at the next asking), the Boost among them where the player put it. A pedal whose
        // file is not on this Mac has no look: then the knobs its settings hold and no paint, as the Pedals page draws
        // it (AmpPage.cpp, Page::artOf)
        for (const auto& e : builtIn->board())
        {
            amp::PedalLook look;

            if (e.pedal)
                look = e.pedal->look;
            else
            {
                look.drive = e.drive != nullptr;
                look.tone = e.tone != nullptr;
                look.blend = e.blend != nullptr;
            }

            a.floor.add (floorPedal (e.boost, &look, a.paints));
        }

        a.pedals = a.floor.size();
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
namespace
{
var describePedals (const Array<FloorPedal>& pedals)
{
    Array<var> out;

    for (const auto& p : pedals)
    {
        auto* o = new DynamicObject();
        o->setProperty ("body", p.body);
        o->setProperty ("paint", p.paint);
        out.add (var (o));
    }

    return var (out);
}

// The paints a case names, or the app's own when it names none.
StringArray paintsOf (const var& c)
{
    StringArray out;

    if (c["paints"].isArray())
        for (const auto& p : *c["paints"].getArray())
            out.add (p.toString());
    else
        for (const auto& p : amp::paints())
            out.add (p.id);

    return out;
}
}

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
    o->setProperty ("pedals", describePedals (r.pedals));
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

    Array<var> rigs, knowns, floors, pictures, paints;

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
        a.seed = c["seed"].toString();
        a.paints = paintsOf (c);

        if (c["floor"].isArray())
            for (const auto& p : *c["floor"].getArray())
                a.floor.add (FloorPedal { p["body"].toString(), p["paint"].toString() });

        a.pedals = a.floor.size();
        rigs.add (describe (rigFor (a)));
    }

    if (root["floor"].isArray())   // (one pedal of the built-in amp's board each: floorPedal)
        for (const auto& c : *root["floor"].getArray())
        {
            amp::PedalLook look;
            look.drive = (bool) c["look"]["drive"];
            look.tone = (bool) c["look"]["tone"];
            look.blend = (bool) c["look"]["blend"];
            look.paint = c["look"]["paint"].toString();
            floors.add (describePedals ({ floorPedal ((bool) c["boost"], c["look"].isObject() ? &look : nullptr, paintsOf (c)) })[0]);
        }

    if (root["picture"].isArray())   // (a picture-only set each: pictureOnlyPedals)
        for (const auto& c : *root["picture"].getArray())
            pictures.add (describePedals (pictureOnlyPedals ((int) c["n"], c["seed"].toString(), paintsOf (c))));

    for (const auto& p : amp::paints())
    {
        auto* o = new DynamicObject();
        o->setProperty ("id", p.id);
        o->setProperty ("name", p.name);
        o->setProperty ("hex", "#" + p.colour.toDisplayString (false));
        o->setProperty ("ink", "#" + p.ink.toDisplayString (false));
        o->setProperty ("sheen", (double) p.sheen);
        paints.add (var (o));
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
    answers->setProperty ("floor", floors);
    answers->setProperty ("picture", pictures);
    answers->setProperty ("bodies", list (pedalBodies()));
    answers->setProperty ("paints", paints);
    answers->setProperty ("floorSpots", floorSpots);
    answers->setProperty ("ampHolds", amp::pedalPlaces + 1);

    if (! out.replaceWithText (JSON::toString (keep)))
        return "could not write " + out.getFullPathName();

    return {};
}
}
