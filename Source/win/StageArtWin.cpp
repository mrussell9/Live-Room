#include "../StageArt.h"
#include "../Looks.h"
#include "../Platform.h"

/*  THE ROOMS WITH NO PICTURES: Windows' body of everything Source/StageArt.h declares, until the rooms' pictures are
    built for Windows (docs/windows-port-plan.md 2.3 and step W6). The Mac's is Source/StageArt.cpp, which decodes and
    composes with CoreGraphics and ImageIO and is not built here.

    Written in step W1 ("it compiles") and COMPILED AND LINKED ONLY: Live Room was not started in that step. That a
    plain room draws and works for a player with the built-in amp is step W2's to see. Brought up to StageArt.h as it
    stood after the merge of devel of 2026-12-15 (fa747c4: the room pedals, the old Stage taken out), again compiled
    and linked only.

    What "plain" is. The app already draws both rooms without pictures when stage::artFolder answers no folder: the
    Stage its plain room, a dark room with a title and one line (RoomComponent in MainComponent.cpp: plainTitle and
    plainText, whose Windows words say the room's picture is not in the Windows version yet; never an older picture,
    the first room is gone since 666f758), the equipment room its plain blocks (GearRoom.cpp), the sidebar its drawn
    shapes (GearSidebar.cpp). So here:

      artFolder                     no folder, for either room. Nothing then reads a catalogue or makes an Art.
      itemFor, ampItemFor,          THE REAL ANSWERS, because they are not about pictures: they say what an instrument
      boardItemFor,                 is, and the plain equipment room (GearRoom::pieces), the sidebar, Looks.cpp (which
      everyItemAsked                amp and pedalboard an instrument shows) and Remote.cpp (which items a phone may
                                    ask a picture of) ask them with no catalogue at all.
                                    COPIED from StageArt.cpp as it stood at e657c26, word for word. A copy drifts: it
                                    goes when the plan's step S3 (on the Mac) splits StageArt.cpp into the catalogue,
                                    which every system builds, and the pictures. Until then a change to those four
                                    functions on the Mac has to be made here too. (builtInAmpItem, the fifth until
                                    06dd2a0, is gone from the Mac and from here: looks::rigOf answers for the built-in
                                    amp, and Looks.cpp is built on every system.)
      Catalogue::read               refuses, with a sentence. Its small lookups (place, spot, layer, file) are whole,
                                    COPIED likewise at e657c26 (file follows a layer's "shadow" and "hit").
      tintPedal                     not here: Source/StageTint.cpp, plain C++ that every system builds. Nothing calls
                                    it on Windows until W6 (the Mac's caller is Art::decodedLayer).
      layout, layoutEquipment,      empty or the least answer: they are only ever asked with a catalogue that was
      cropFor                       read, and none is.
      Art                           its empty form: no thread is started, nothing is decoded, no frame is ever made.
      measureRooms                  refuses, with a sentence (Tests/stage_rooms.py is the Mac's until W6).
      footprint                     platform::memoryFootprint (Platform.h), which is itself 0 until its own step.

    The test aids that read a catalogue without its pictures (`do engine pieces`, Tests/stage_leads.py and the like)
    therefore answer "refused" on Windows until S3 or W6, whichever comes first.
*/
namespace stage
{
//==============================================================================
// stage.json: not read here

std::unique_ptr<Catalogue> Catalogue::read (const File&, String& error, Room, const Plan*)
{
    error = "the rooms' pictures are not built for Windows yet (docs/windows-port-plan.md, step W6)";
    return {};
}

const Catalogue::Place* Catalogue::place (const String& id) const
{
    for (auto& p : places)
        if (p.id == id)
            return &p;

    return nullptr;
}

const Catalogue::Spot* Catalogue::spot (const String& id) const
{
    for (auto& s : spots)
        if (s.id == id)
            return &s;

    return nullptr;
}

const Catalogue::Layer* Catalogue::layer (const String& spotId, const String& item) const
{
    if (const auto s = layers.find (spotId); s != layers.end())
        if (const auto i = s->second.find (item); i != s->second.end())
            return &i->second;

    return nullptr;
}

File Catalogue::file (const String& spotId, const String& item, const String& suffix) const
{
    const auto folder = dir.getChildFile ("layers").getChildFile (spotId);

    // (a pedal's four bodies at a spot share one shadow and one hit mask: the layer names them, section 7)
    if (auto* l = layer (spotId, item))
    {
        if (suffix == ".shadow.png" && l->shadowFile.isNotEmpty())   return folder.getChildFile (l->shadowFile);
        if (suffix == ".hit.png" && l->hitFile.isNotEmpty())         return folder.getChildFile (l->hitFile);
    }

    return folder.getChildFile (item + suffix);
}

//==============================================================================
// what an instrument is, in the catalogue's words: copied from StageArt.cpp (see the top of this file)

String itemFor (const Member& m)
{
    const auto pick = [&m] (std::initializer_list<const char*> names)
    {
        const auto n = (int) names.size();
        return String (names.begin()[((m.model % n) + n) % n]);
    };

    switch (m.type)
    {
        case InstrumentType::drums:   return pick ({ "drums_blue", "drums_black" });
        case InstrumentType::guitar:  return pick ({ "strat", "lespaul", "es335", "acoustic" });
        case InstrumentType::bass:    return m.model == 1 ? "pjbass" : "pbass";   // (a third bass, the 4001, is not in the room's catalogue)
        case InstrumentType::keys:    return "keys";
        case InstrumentType::vocals:  return "mic";
    }

    return {};
}

String ampItemFor (const Member& m)
{
    if (! m.usesAmp())
        return {};

    static const char* const nolly[] = { "clean", "crunch", "rhythm", "lead" };

    if (m.followsToneKing())
    {
        static const char* const colours[] = { "turquoise", "red", "brown", "cream" };
        return String ("toneking_") + colours[jlimit (0, 3, m.toneKingColour)];
    }

    if (m.followsNolly())
        return String ("nolly_") + nolly[jlimit (0, 3, m.nollyHead)] + "_" + nolly[jlimit (0, 3, m.nollyCab)];

    if (m.followsDarkglass())   // (the cab alone: its pedal lies on the board since the room of eight, plan 10.1)
        return String ("darkglass_") + (m.darkglassCab == 1 ? "8x10" : "2x10");

    return {};
}

String boardItemFor (const Member& m)
{
    if (! m.usesAmp())   // (a hidden amp hides the whole rig; a plugin the app does not know has no board)
        return {};

    if (m.followsToneKing())    return "board_toneking";
    if (m.followsNolly())       return "board_nolly";
    if (m.followsDarkglass())   return m.darkglassPedal == 1 ? "board_darkglass_vdu" : "board_darkglass_b7k";

    return {};
}

StringArray everyItemAsked()
{
    StringArray out { "drums_blue", "drums_black", "strat", "lespaul", "es335", "acoustic", "pbass", "pjbass", "keys", "mic", "cue" };
    static const char* const nolly[] = { "clean", "crunch", "rhythm", "lead" };

    for (auto c : { "turquoise", "red", "brown", "cream" })
        out.add (String ("toneking_") + c);

    for (auto h : nolly)
        for (auto c : nolly)
            out.add (String ("nolly_") + h + "_" + c);

    for (auto item : { "darkglass_2x10", "darkglass_8x10", "board_toneking", "board_nolly", "board_darkglass_b7k", "board_darkglass_vdu" })
        out.add (item);

    // what looks::rigOf can ask for beyond the look-alikes: the generic stacks, the boards (the chains) and the pedal bodies
    for (auto& item : looks::everyItem())
        out.addIfNotAlreadyThere (item);

    // (and what the two functions above really give, for every model number and choice a member can hold)
    Member m;

    for (auto type : { InstrumentType::drums, InstrumentType::guitar, InstrumentType::bass, InstrumentType::keys, InstrumentType::vocals })
        for (int model = -1; model < 6; ++model)
        {
            m.type = type;
            m.model = model;
            out.addIfNotAlreadyThere (itemFor (m));
        }

    return out;
}

//==============================================================================
// the band on the spots: never asked without a catalogue

std::vector<Stored> storedIn (const Catalogue& c, const Engine& engine)
{
    return store (engine.ownedForStorage(), storageSpace (c));
}

std::vector<Piece> layout (const Catalogue&, const Engine&)
{
    return {};
}

std::vector<Piece> layoutEquipment (const Catalogue&, const Engine&, int, int)
{
    return {};
}

Rectangle<double> cropFor (const Catalogue& c, double, double)
{
    return c.safe.toDouble();
}

File artFolder (Room, const String&)
{
    return {};   // (no folder: every room is drawn plain. LIVEROOM_STAGE_ART and LIVEROOM_EQUIPMENT_ART are not read here)
}

int64 footprint()
{
    return platform::memoryFootprint();
}

//==============================================================================
// Art, in its empty form

bool Art::Mask::hits (Point<double> p, int threshold) const
{
    const auto x = (int) std::floor ((p.x - box.getX()) / scale), y = (int) std::floor ((p.y - box.getY()) / scale);
    return x >= 0 && y >= 0 && x < w && y < h && a[(size_t) (y * w + x)] > threshold;
}

struct Art::Decoded {};
struct Art::Base {};

// (no thread is started: there is nothing for it to build)
Art::Art (std::unique_ptr<Catalogue> c)  : Thread ("Live Room stage art"), cat (std::move (c))
{
    JUCE_ASSERT_MESSAGE_THREAD
    ignoreUnused (working, restAsked, useCounter, floorsTried, holding);   // (the Mac's thread's own; nothing here reads them)
}

Art::~Art()
{
    JUCE_ASSERT_MESSAGE_THREAD
    cancelPendingUpdate();
}

void Art::request (const std::vector<Piece>&, int, int, float, Rectangle<double>)
{
    JUCE_ASSERT_MESSAGE_THREAD   // (no composite is made, so onReady is never called and latest() stays empty)
}

void Art::rest()
{
}

std::shared_ptr<const Art::Frame> Art::latest() const
{
    const ScopedLock sl (lock);
    return frame;
}

bool Art::busy() const
{
    return false;
}

const Art::Mask* Art::hitMask (const String&, const String&) const
{
    return nullptr;
}

const Art::Mask* Art::floorMask (const String&) const
{
    return nullptr;
}

void Art::handleAsyncUpdate()
{
}

void Art::run()
{
}

// (the rest of Art's private work, so that nothing of the class is left without a body)
std::shared_ptr<Art::Frame> Art::build (const Request&)                         { return {}; }
Art::Decoded* Art::decodedLayer (const Piece&, Frame&)                          { return nullptr; }
void Art::trimCache (int64)                                                     {}
Image Art::pictureFor (int, int)                                                { return {}; }
void Art::letGo()                                                               {}

//==============================================================================
String measureRooms (const File&, const File&, int, int, const Engine&, int, const File&)
{
    return "the rooms' pictures are not built for Windows yet (docs/windows-port-plan.md, step W6)";
}
}
