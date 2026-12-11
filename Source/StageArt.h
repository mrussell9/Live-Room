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
    LIVEROOM_STAGE_ART=<catalogue folder>. With none that fits the app's places the Stage draws the older room picture.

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
        String id, station, kind, house; // kind: kit, keys, stand, amp, mic, cue. house: the room's own item there, if any
        int order = 0;                    // far (low) to near (high)
    };

    struct Layer   { Rectangle<int> box, shadowBox; int hitScale = 4; };

    File dir;
    String plateFile = "plate.png";      // stage.json's plate.png (8-bit RGB; the JPEG beside it is for shipping, not read yet)
    struct SmallerPlate { String file; double scale = 1.0; };
    std::vector<SmallerPlate> smallerPlates;   // the same plate scaled down once by the art ("plate@60.png", 0.6), for windows that need no more
    std::map<String, StringArray> standIn;     // an item with no picture in a spot: these, in order, may stand in for it
    std::map<String, String> plain;            // "amp", "bassAmp": the unbranded amp for a plugin the app does not know
    Rectangle<int> master, safe;
    float masterPerPt = 1.0f;             // master pixels per point at the smallest room (P2: the tags' build checks)
    std::vector<Place> places;
    std::vector<Spot> spots;              // the cue mixers' spots too
    std::map<String, std::map<String, Layer>> layers;

    static std::unique_ptr<Catalogue> read (const File& dir, String& error);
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

    bool operator== (const Piece& o) const   { return spot == o.spot && item == o.item && ownerId == o.ownerId && memberId == o.memberId; }
    bool operator!= (const Piece& o) const   { return ! operator== (o); }
};

/** The band on the spots: every place's pieces, the player's or the room's own, far to near. */
std::vector<Piece> layout (const Catalogue&, const Engine&);

/** The catalogue's item for an instrument's picture ("strat", "drums_black") or for the amp it plays through
    ("toneking_cream", "nolly_rhythm_lead", "darkglass_8x10_b7k"); empty for none. */
String itemFor (const Member&);
String ampItemFor (const Member&);
StringArray everyItemAsked();   // every item id itemFor and ampItemFor can ask for (a test holds it against art/items.json)

/** P1: the part of the master shown in a room area w x h (any unit): the safe frame whole and as large as it can be,
    centred across; spare height shared as the master's margins above and below it are. May reach past the master. */
Rectangle<double> cropFor (const Catalogue&, double w, double h);

/** The catalogue folder: the one built into the app; in a test copy (LIVEROOM_DATA_DIR set) LIVEROOM_STAGE_ART names
    another, and LIVEROOM_NO_STAGE_ART asks for none. None: the Stage draws the older room picture. */
File artFolder();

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
        Image picture;                     // the composite, at exactly the room area's device pixels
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

    /** Asks for a composite (message thread). It replaces any not started yet; onReady is called when it is there. */
    void request (const std::vector<Piece>&, int pixelW, int pixelH, float scale, Rectangle<double> crop);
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

    // the background thread's own
    std::map<String, std::unique_ptr<Decoded>> cache;
    std::unique_ptr<Base> base;
    std::vector<Image> pictures;           // composites made, reused once no frame holds them (the shown, the fading, the next)
    uint64 useCounter = 0;
    bool floorsTried = false;
    Image pictureFor (int w, int h);

    std::map<String, std::shared_ptr<const Mask>> hits, floors;   // (written by the thread under the lock, read by the message thread)
    JUCE_DECLARE_NON_COPYABLE (Art)
};
}
