#pragma once

#include "Engine.h"
#include "StagePlaces.h"

/*  THE PHOTOREAL ROOM (Design/03-stage.md revision P, P1, P2, P4, P7; docs/stage-photoreal-plan.md 2.5 and 3).

    The room is one fixed camera's picture (the *plate*) with every piece of gear rendered in place, in its own
    *spot*, by art/stage_catalogue.py. stage.json lists the places, the spots and, per spot, the pictures there are
    (a beauty with its alpha, a shadow, a quarter-scale hit mask). The app lays the band out on the spots (layout),
    and a background thread builds ONE composite at the room area's exact device pixels: the plate's visible part,
    every shadow, every beauty far to near. paint() draws that one image and the outlines; nothing is scaled or
    filtered while painting.

    The catalogue is the one built into the app (Resources/stage); a test copy may name another with
    LIVEROOM_STAGE_ART=<catalogue folder>. With none that fits the app's places the Stage draws the plain room (a dark
    room with a title and one line: RoomComponent::paint), never an older picture.

    TWO ROOMS (Design/03-stage.md revision T). The live room, with the band on its eight places, and the equipment
    room, with one player's own gear at the front of a room that is otherwise scenery. Each is a catalogue of the same
    format with its own table: the live room's places must be the app's (StagePlaces.cpp), as before; the equipment
    room's is one place, "eq". Catalogue::read is told which it is reading and refuses the other. Each room has its own
    Art. Only one room's pictures are decoded at a time: an Art that is asked for a composite makes every other Art let
    go of all it holds but the frame it last made (the picture that is shown, or slid away), and an Art nothing has been
    asked of for a while does the same by itself. What a room costs is then its one picture and its outlines.

    Threads: Catalogue and layout are message-thread work (layout reads the Engine). Art owns one low-priority thread
    ("Live Room stage art") that decodes files and builds pictures; it never touches the Engine or a Member, and
    nothing here goes near the audio thread. Pictures are decoded with ImageIO (no JUCE image loader: it decodes a
    grey PNG into four bytes a pixel and copies it twice), and kept only as long as the budget allows (layer cache,
    least recently used out first).
    Memory (plan 10.3): no large buffer that lives for one composite comes from malloc, which keeps freed large blocks
    counted against the app. The plate is drawn by ImageIO straight into the picture it is for, and that picture is
    mapped memory of our own (Mapped in the .cpp), given back the moment it is let go.
*/
namespace stage
{
/** Which room a catalogue is of (see TWO ROOMS above). */
enum class Room { live, equipment };

/** stage.json, read once. Boxes are in master pixels (the half-size catalogue's master is 3000 x 1800). */
struct Catalogue
{
    struct Place
    {
        String id, name;
        Kind kind = Kind::vocal;
        Point<float> tagAnchor;           // a floor tag's centre; a floating tag's bottom centre (P2)
        bool tagFloats = false;
        float tagWidthPt = 120.0f;        // the widest its tag may be, at the smallest room (816 pt across the safe frame)
        String cue;                       // its cue mixer's spot ("cue.s3"; the three front mics share "cue.v"); the booth has none
        String floorFile;                 // the floor patch (one grey channel) and where it goes
        Rectangle<int> floorBox;
    };

    struct Spot
    {
        String id, station, kind, house; // kind: kit, keys, stand, amp, board, lead, mic (and cue, in the older room). house: the room's own item there, if any
        int order = 0;                    // far (low) to near (high)
    };

    struct Layer   { Rectangle<int> box, shadowBox; int hitScale = 4; };

    File dir;
    Room room = Room::live;
    String plateFile = "plate.png";      // stage.json's plate.png (8-bit RGB; the JPEG beside it is for shipping, not read yet)
    struct SmallerPlate { String file; double scale = 1.0; };
    std::vector<SmallerPlate> smallerPlates;   // the same plate scaled down once by the art ("plate@60.png", 0.6), for windows that need no more
    std::map<String, StringArray> standIn;     // an item with no picture in a spot: these, in order, may stand in for it
    std::map<String, String> plain;            // "amp", "bassAmp": the unbranded amp for a plugin the app does not know
    std::map<String, String> leads;            // the leads' picture for an amp as drawn ("toneking_red": "lead_toneking"), or for an amp with one
                                               // board ("darkglass_2x10+board_darkglass_vdu"), which is looked for first
    Rectangle<int> master, safe;
    float masterPerPt = 1.0f;             // master pixels per point at the smallest room (P2: the tags' build checks)
    std::vector<Place> places;
    std::vector<Spot> spots;              // the cue mixers' spots too
    std::map<String, std::map<String, Layer>> layers;

    /*  Room::live: the places must be the app's table, ids and names in order and the orders of preference, or the
        catalogue is refused. Room::equipment: exactly one place, "eq" (its spots: eq.stand, eq.stand2, eq.stand3, eq.amp,
        eq.board, eq.lead, eq.kit, eq.keys, eq.mic, eq.mic2; one that is missing is simply not drawn); a live room's
        catalogue is refused here, and this one there. */
    static std::unique_ptr<Catalogue> read (const File& dir, String& error, Room = Room::live);
    const Place* place (const String& id) const;
    const Spot* spot (const String& id) const;
    const Layer* layer (const String& spot, const String& item) const;
    File file (const String& spot, const String& item, const String& suffix) const;   // suffix: ".png", ".shadow.png", ".hit.png"
};

/** What stands in one spot (P4, P7). */
struct Piece
{
    String spot, item, station;
    int order = 0;
    int ownerId = 0;          // the player at that place (0: a free place)
    int memberId = 0;         // the instrument or microphone it is (0: the room's own gear, or a cue mixer)
    bool house = false;       // the room's own gear
    String wanted;            // the player's own item when the catalogue has no picture of it: the house item, or nothing, stands in
    bool faded = false;       // drawn darker: an instrument on standby, in the equipment room (the owner's word of 2026-12-11)

    bool operator== (const Piece& o) const   { return spot == o.spot && item == o.item && ownerId == o.ownerId && memberId == o.memberId && faded == o.faded; }
    bool operator!= (const Piece& o) const   { return ! operator== (o); }
};

/** The band on the spots: every place's pieces, the player's or the room's own, far to near.

    A place shows one setup: a keyboard, or a guitar or bass with its rig, never both (the live instrument decides; with
    nothing live, the player's first instrument that is one of them). Where a place has one stand it holds the live
    guitar or bass, else the one the amp belongs to, else the first.

    The rig is the amp, the pedalboard and the leads between them and the instrument; which amp and which board is
    looks::rigOf's (Source/Looks.h, docs/amp-looks-plan.md sections 5 and 6): a spot draws the first of the rig's amps it
    has a picture of, else the catalogue's plain amp. The board and the leads are all or nothing, and never without their
    amp: a board is shown only when the rig's first amp is drawn there (not one behind it, not a plain one, not the room's
    own), an instrument is drawn on the stand, the board's picture is there and the catalogue names a picture of the
    leads for that amp (Catalogue::leads) which is there too. So no lead ever runs to something
    that is not drawn, and no board lies there without its leads (Tests/stage_leads.py). */
std::vector<Piece> layout (const Catalogue&, const Engine&);

/** The equipment room (revision T3): one player's own gear on the front spots of an equipment catalogue, far to near.
    Centre: the instrument shown (the one given; else the live one; else their first): a guitar or bass on eq.stand with
    its rig (eq.amp, eq.board, eq.lead, by layout's rules), a kit on eq.kit, a keyboard on eq.keys, a singer's
    microphone on eq.mic. Right: up to two other guitars or basses of theirs (eq.stand2, eq.stand3). Left: their own
    microphone when it is not in the centre (eq.mic2). Anything more is not drawn. Nothing for a player who is not there. */
std::vector<Piece> layoutEquipment (const Catalogue&, const Engine&, int playerId, int shownInstrumentId);

/** The catalogue's item for an instrument's picture ("strat", "drums_black") or for the amp it plays through
    ("toneking_cream", "nolly_rhythm_lead", "darkglass_8x10": the cab alone, its pedal is on the board) or for the
    pedalboard of that plugin ("board_toneking", "board_nolly", "board_darkglass_b7k", "board_darkglass_vdu"); empty for
    none. The leads' pictures are named by the catalogue, not here (Catalogue::leads). */
String itemFor (const Member&);
String ampItemFor (const Member&);   // (the look-alikes; the rooms ask looks::rigOf, which asks these two)
String boardItemFor (const Member&);
StringArray everyItemAsked();   // every item id the three above can ask for (a test holds it against art/items.json; looks::everyItem
                                // joins it once step 1d's generic pictures are in the room)

/** P1: the part of the master shown in a room area w x h (any unit): the safe frame whole and as large as it can be,
    centred across; spare height shared as the master's margins above and below it are. May reach past the master. */
Rectangle<double> cropFor (const Catalogue&, double w, double h);

/** The catalogue folder: the one built into the app (Resources/stage; the equipment room's is Resources/stage-equipment);
    in a test copy (LIVEROOM_DATA_DIR set) LIVEROOM_STAGE_ART names another (LIVEROOM_EQUIPMENT_ART for the equipment
    room), and LIVEROOM_NO_STAGE_ART asks for none of either. None: the Stage draws the plain room (RoomComponent::paint),
    and the equipment room its plain ground. */
File artFolder (Room = Room::live);

/** This process's physical footprint, in bytes (what Activity Monitor calls Memory). */
int64 footprint();

//==============================================================================
class Art final : private Thread,
                  private AsyncUpdater
{
public:
    explicit Art (std::unique_ptr<Catalogue>);
    ~Art() override;

    const Catalogue& catalogue() const   { return *cat; }

    struct Mask              // one grey channel kept in memory: a hit mask, a floor patch
    {
        Rectangle<int> box;                // in master pixels
        int scale = 1;                     // master pixels per mask pixel
        int w = 0, h = 0;
        std::vector<uint8> a;
        bool hits (Point<double> master, int threshold) const;
    };

    struct Outline           // a piece's outline at the picture's size: 1 pt and 2 pt rings around its alpha (P1)
    {
        Rectangle<int> area;               // in picture pixels
        Image thin, thick;                 // one channel
    };

    struct Patch             // a place's floor patch at the picture's size (P4): its light, and its edges
    {
        Rectangle<int> area;
        Image fill, edge, wide, dashed;    // one channel each: the patch; a 1 pt, a 2 pt and a dashed 1 pt edge
    };

    struct Frame
    {
        Image picture;                     // the composite: at the room area's device pixels, or at the art's own size where that is smaller (request)
        Rectangle<double> crop;            // the part of the master it shows
        float scale = 1.0f;                // picture pixels per point
        std::vector<Piece> pieces;
        std::vector<Outline> outlines;     // one per piece, same order
        std::map<String, Patch> patches;   // per place
        int64 scaledBytes = 0;             // the layers at the picture's size, kept while the size and crop stay
        double ms = 0.0, baseMs = 0.0;     // how long it took; of that, the plate (0 when it was kept)
        int64 cacheBytes = 0, baseBytes = 0, pictureBytes = 0, outlineBytes = 0, maskBytes = 0;
        int decoded = 0;                   // files decoded for it
        StringArray missing;               // pictures stage.json names that could not be read
    };

    /** Asks for a composite (message thread). It replaces any not started yet; onReady is called when it is there.
        The picture made is never larger than the crop is in the art's own pixels (a 5K room gets the art 1:1 and the view
        scales it): read a frame's size and scale from the frame, not from what was asked.
        Every other Art is told to rest: one room's pictures at a time. */
    void request (const std::vector<Piece>&, int pixelW, int pixelH, float scale, Rectangle<double> crop);

    /** This room is not the one being worked in: once it has nothing left to build it lets go of the plate at the
        picture's size, the decoded pictures, the layers at that size and every composite no frame holds. latest() and
        the hit masks stay, so what it shows can still be drawn, slid and pointed at. The next request builds them again
        (the plate's time, about 0.2 s at 1440 x 900). It also happens by itself restAfterMs after the last composite. */
    void rest();
    int restAfterMs = 10000;               // (set before the first request; a test may shorten it)
    std::shared_ptr<const Frame> latest() const;
    std::function<void()> onReady;
    bool busy() const;

    /** Message thread: the hit masks of what was laid out last, and the floor patches (loaded with the first frame). */
    const Mask* hitMask (const String& spot, const String& item) const;
    const Mask* floorMask (const String& place) const;

    int64 cacheLimit = 24 * 1024 * 1024;   // decoded layers kept for the next composite (least recently used out first). They are only
                                           // needed again at another window size: 24 MB holds a band of eight's (64 until 2026-12-10, plan 10.3)
    Colour background { 0xff121212 };      // where the picture has no plate (set before the first request)

private:
    struct Request { std::vector<Piece> pieces; int w = 0, h = 0; float scale = 1; Rectangle<double> crop; };
    struct Decoded;
    struct Base;

    void run() override;
    void handleAsyncUpdate() override;
    std::shared_ptr<Frame> build (const Request&);
    Decoded* decodedLayer (const String& spot, const String& item, Frame&);
    void trimCache (int64 limit);

    std::unique_ptr<Catalogue> cat;
    mutable CriticalSection lock;          // guards pending, frame, the masks' maps
    std::optional<Request> pending;
    std::shared_ptr<const Frame> frame;
    bool working = false;
    bool restAsked = false;

    // the background thread's own
    std::map<String, std::unique_ptr<Decoded>> cache;
    std::unique_ptr<Base> base;
    std::vector<Image> pictures;           // composites made, reused once no frame holds them (the shown, the fading, the next)
    uint64 useCounter = 0;
    bool floorsTried = false;
    bool holding = false;                  // something rest() would let go of is held
    Image pictureFor (int w, int h);
    void letGo();

    std::map<String, std::shared_ptr<const Mask>> hits, floors;   // (written by the thread under the lock, read by the message thread)
    JUCE_DECLARE_NON_COPYABLE (Art)
};

/** Test aid (the driver's `do engine rooms`, Tests/stage_rooms.py): what the two rooms cost together at a picture of
    w x h pixels. Builds the live room for the band as it is, then the equipment room for one player (the live room then
    rests), goes back and forth as a person would, lets both rest and closes them, and writes this process's footprint
    and each frame's own figures after every step to a JSON file. No window is involved, so any size can be asked for
    (a 5K screen's). It holds the message thread until it is done. Empty when it went through, else what was wrong. */
String measureRooms (const File& liveCatalogue, const File& equipmentCatalogue, int w, int h, const Engine&, int playerId, const File& out);
}
