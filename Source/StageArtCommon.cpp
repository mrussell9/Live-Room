#include "StageArt.h"
#include "StageArtCommon.h"
#include "Platform.h"

/*  THE ART'S SHARED RULES, every system's (docs/windows-port-plan.md 2.3.1, step S3): one room's pictures at a time
    and never larger than the art (request, rest, run: docs/architecture.md 4.2), the frame handed over, the hit and
    floor masks, the small helpers both systems' build uses (StageArtCommon.h), and the test aid measureRooms. Moved
    here unchanged from Source/StageArt.cpp. What decodes, scales and composes is each system's own:
    Source/StageArt.cpp (the Mac: CoreGraphics, ImageIO) and Source/win/StageArtWin.cpp (Windows).
*/
namespace stage
{
bool Art::Mask::hits (Point<double> p, int threshold) const
{
    const auto x = (int) std::floor ((p.x - box.getX()) / scale), y = (int) std::floor ((p.y - box.getY()) / scale);
    return x >= 0 && y >= 0 && x < w && y < h && a[(size_t) (y * w + x)] > threshold;
}

//==============================================================================
// the helpers both systems' build uses (declared in StageArtCommon.h)

/** The pixels within r of a shape (a > threshold), minus the shape: a ring r pixels wide, as one channel. */
std::vector<uint8> ring (const std::vector<uint8>& a, int w, int h, int r, int threshold)
{
    std::vector<uint8> inside ((size_t) (w * h)), out ((size_t) (w * h), 0);

    for (size_t i = 0; i < inside.size(); ++i)
        inside[i] = a[i] > threshold ? 1 : 0;

    std::vector<Point<int>> disc;

    for (int dy = -r; dy <= r; ++dy)
        for (int dx = -r; dx <= r; ++dx)
            if (dx * dx + dy * dy <= r * r + r)   // (a round pen)
                disc.push_back ({ dx, dy });

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            if (inside[(size_t) (y * w + x)])
                continue;

            for (auto d : disc)
            {
                const auto nx = x + d.x, ny = y + d.y;

                if (nx >= 0 && ny >= 0 && nx < w && ny < h && inside[(size_t) (ny * w + nx)])
                {
                    out[(size_t) (y * w + x)] = 255;
                    break;
                }
            }
        }

    return out;
}

Image channelImage (const std::vector<uint8>& a, int w, int h)
{
    Image image (Image::SingleChannel, jmax (1, w), jmax (1, h), true);
    Image::BitmapData to (image, Image::BitmapData::writeOnly);

    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            *to.getPixelPointer (x, y) = a[(size_t) (y * w + x)];

    return image;
}

int64 channelBytes (const Image& i)   { return i.isValid() ? (int64) i.getWidth() * i.getHeight() : 0; }

/** A layer as it is kept, decoded and scaled: its spot and item, and for a pedal's body its paint too. */
String layerKey (const Catalogue& cat, const Piece& piece)
{
    auto key = piece.spot + "/" + piece.item;

    if (auto* info = cat.layer (piece.spot, piece.item); info != nullptr && info->paint)
        key << "@" << piece.paint.toDisplayString (false) << "/" << String (piece.sheen, 3);

    return key;
}

Array<Art*>& everyRoom()   // (message thread only: made, asked and deleted there)
{
    static Array<Art*> all;
    return all;
}

//==============================================================================
void Art::request (const std::vector<Piece>& pieces, int w, int h, float scale, Rectangle<double> crop)
{
    JUCE_ASSERT_MESSAGE_THREAD

    for (auto* other : everyRoom())   // one room's pictures at a time (see TWO ROOMS in the header)
        if (other != this)
            other->rest();

    // Never more pixels than the art has for this crop. A larger picture is the plate and every layer scaled up, which
    // looks no sharper than the view scaling the finished picture (it does: it draws a frame into its crop's rectangle
    // whatever the picture's size) and costs the square of it in memory: 48 MB a picture at 5120 x 2478 against 27.
    // (2026-12-10, Tests/stage_rooms.py: +48 MB a visit at 5120 wide from a 3840 crop, 768 MB after thirteen, put down
    // then to CoreGraphics keeping a buffer for every plate it scaled up. That was the wrong owner: it was the
    // pictures passing through malloc, see MappedPixels. The cap stays for the reason above.) `scale` stays picture
    // pixels per point, so lines keep their width.
    w = jmax (1, w);
    h = jmax (1, h);

    if (const auto most = (int) std::floor (crop.getWidth()); most >= 1 && w > most)
    {
        const auto k = (double) most / (double) w;
        h = jmax (1, roundToInt ((double) h * k));
        scale = (float) ((double) scale * k);
        w = most;
    }

    const ScopedLock sl (lock);
    pending = Request { pieces, w, h, scale, crop };
    restAsked = false;   // (this room is the one wanted now)
    notify();
}

void Art::rest()
{
    const ScopedLock sl (lock);
    restAsked = true;
    notify();
}

std::shared_ptr<const Art::Frame> Art::latest() const
{
    const ScopedLock sl (lock);
    return frame;
}

bool Art::busy() const
{
    const ScopedLock sl (lock);
    return working || pending.has_value();
}

const Art::Mask* Art::hitMask (const String& spot, const String& item) const
{
    const ScopedLock sl (lock);
    const auto found = hits.find (spot + "/" + item);
    return found != hits.end() ? found->second.get() : nullptr;
}

const Art::Mask* Art::floorMask (const String& placeId) const
{
    const ScopedLock sl (lock);
    const auto found = floors.find (placeId);
    return found != floors.end() ? found->second.get() : nullptr;
}

void Art::handleAsyncUpdate()
{
    if (onReady != nullptr)
        onReady();
}

void Art::run()
{
    while (! threadShouldExit())
    {
        std::optional<Request> next;
        auto resting = false;
        {
            const ScopedLock sl (lock);
            std::swap (next, pending);
            working = next.has_value();
            resting = restAsked && ! working;
            restAsked = restAsked && working;   // (asked while there is still something to build: after it)
        }

        if (! next.has_value())
        {
            if (resting && holding)
                letGo();

            // nothing asked of this room for a while: the same, by itself
            if (! wait (holding ? restAfterMs : -1) && holding)
            {
                const ScopedLock sl (lock);
                restAsked = ! pending.has_value();
            }

            continue;
        }

        holding = true;
        auto built = build (*next);
        {
            const ScopedLock sl (lock);
            frame = std::move (built);
            working = false;
        }
        triggerAsyncUpdate();
    }
}


String measureRooms (const File& liveDir, const File& equipmentDir, int w, int h, const Engine& engine, int playerId, const File& out,
                     const File& pictures)
{
    JUCE_ASSERT_MESSAGE_THREAD
    String error;
    auto liveCat = Catalogue::read (liveDir, error);

    if (liveCat == nullptr)
        return "the live room: " + error;

    auto eqCat = Catalogue::read (equipmentDir, error, Room::equipment);

    if (eqCat == nullptr)
        return "the equipment room: " + error;

    Array<var> steps;
    const auto megabytes = [] (int64 bytes) { return (double) bytes / 1048576.0; };
    const auto start = footprint();
   #if JUCE_WINDOWS
    const auto startCommit = platform::privateCommit();
   #endif

    // The reference pictures (docs/windows-port-plan.md 2.3.1 point 7; Tests/stage_reference.py): with a folder given,
    // each room's first composite as a PNG and what must be equal between the Mac and Windows, to the pixel, as JSON.
    Array<var> reference;

    const auto keep = [&] (const String& room, const Art& art, const File& catalogueDir)
    {
        const auto f = art.latest();

        if (pictures == File() || f == nullptr)
            return;

        pictures.createDirectory();
        const auto name = room + "-" + String (w) + "x" + String (h) + ".png";
        const auto file = pictures.getChildFile (name);
        file.deleteFile();

        if (FileOutputStream stream (file); stream.openedOk())
            PNGImageFormat().writeImageToStream (f->picture, stream);

        const auto rect = [] (auto r) { return var (Array<var> { r.getX(), r.getY(), r.getWidth(), r.getHeight() }); };
        auto* o = new DynamicObject();
        MemoryBlock json;
        catalogueDir.getChildFile ("stage.json").loadFileAsData (json);
        o->setProperty ("room", room);
        o->setProperty ("picture", name);
        o->setProperty ("stageJsonSha256", platform::sha256Hex (json.getData(), json.getSize()));
        o->setProperty ("w", f->picture.getWidth());
        o->setProperty ("h", f->picture.getHeight());
        o->setProperty ("crop", rect (f->crop));
        o->setProperty ("scale", f->scale);
        o->setProperty ("missing", f->missing.size());

        Array<var> pieces, outlines, grid;

        for (auto& p : f->pieces)
        {
            auto* x = new DynamicObject();
            x->setProperty ("spot", p.spot);
            x->setProperty ("item", p.item);
            x->setProperty ("faded", p.faded);
            x->setProperty ("paint", p.paint.isTransparent() ? String() : "#" + p.paint.toDisplayString (false));
            pieces.add (var (x));
        }

        for (auto& ol : f->outlines)
            outlines.add (rect (ol.area));

        // which piece is hit at each point of a 64 x 32 grid over the crop (the nearest whose mask says so; -1: none)
        for (int gy = 0; gy < 32; ++gy)
            for (int gx = 0; gx < 64; ++gx)
            {
                const Point<double> mp { f->crop.getX() + f->crop.getWidth() * (gx + 0.5) / 64.0, f->crop.getY() + f->crop.getHeight() * (gy + 0.5) / 32.0 };
                auto hit = -1;

                for (int i = (int) f->pieces.size(); --i >= 0;)
                    if (auto* m = art.hitMask (f->pieces[(size_t) i].spot, f->pieces[(size_t) i].item); m != nullptr && m->hits (mp, 127))
                    {
                        hit = i;
                        break;
                    }

                grid.add (hit);
            }

        o->setProperty ("pieces", pieces);
        o->setProperty ("outlines", outlines);
        o->setProperty ("hitGrid", grid);
        reference.add (var (o));
    };

    const auto note = [&] (const String& what, const Art* shown)
    {
        auto* o = new DynamicObject();
        o->setProperty ("step", what);
        o->setProperty ("footprintMB", megabytes (footprint()));
        o->setProperty ("overStartMB", megabytes (footprint() - start));
       #if JUCE_WINDOWS
        // (Windows' two more, docs/windows-port-plan.md 2.3.1 point 5: growth is judged on commit too, and the card's)
        o->setProperty ("commitMB", megabytes (platform::privateCommit()));
        o->setProperty ("commitOverStartMB", megabytes (platform::privateCommit() - startCommit));
        o->setProperty ("peakCommitMB", megabytes (platform::peakPrivateCommit()));
        o->setProperty ("cardMB", megabytes (platform::graphicsMemory()));
       #endif

        if (shown != nullptr)
            if (const auto f = shown->latest())
            {
                o->setProperty ("ms", f->ms);
                o->setProperty ("plateMs", f->baseMs);
                o->setProperty ("w", f->picture.getWidth());    // (the size it was made at: the cap, to the pixel)
                o->setProperty ("h", f->picture.getHeight());
                o->setProperty ("pieces", (int) f->pieces.size());
                o->setProperty ("missing", f->missing.size());
                o->setProperty ("pictureMB", megabytes (f->pictureBytes));
                o->setProperty ("plateMB", megabytes (f->baseBytes));
                o->setProperty ("decodedMB", megabytes (f->cacheBytes));
                o->setProperty ("scaledMB", megabytes (f->scaledBytes));
                o->setProperty ("outlineMB", megabytes (f->outlineBytes));
                o->setProperty ("maskMB", megabytes (f->maskBytes));
            }

        steps.add (var (o));
    };

    // (the art thread hands a frame over under its lock: the message thread, which this holds, is not needed for it)
    const auto built = [] (Art& art, const std::shared_ptr<const Art::Frame>& old)
    {
        for (int i = 0; i < 3000; ++i)
        {
            if (const auto f = art.latest(); f != nullptr && f != old && ! art.busy())
                return true;

            Thread::sleep (10);
        }

        return false;
    };

    note ("before", nullptr);
    {
        Art live (std::move (liveCat));
        const auto livePieces = layout (live.catalogue(), engine);
        const auto liveCrop = cropFor (live.catalogue(), w, h);
        live.request (livePieces, w, h, 2.0f, liveCrop);

        if (! built (live, nullptr))
            return "the live room's picture was not made in 30 s";

        note ("the live room built", &live);
        keep ("live", live, liveDir);

        Art equipment (std::move (eqCat));
        const auto eqPieces = layoutEquipment (equipment.catalogue(), engine, playerId, 0);
        const auto eqCrop = cropFor (equipment.catalogue(), w, h);
        equipment.request (eqPieces, w, h, 2.0f, eqCrop);

        if (! built (equipment, nullptr))
            return "the equipment room's picture was not made in 30 s";

        Thread::sleep (500);   // (the live room lets go on its own thread)
        note ("the equipment room built, the live room resting", &equipment);
        keep ("equipment", equipment, equipmentDir);

        auto before = live.latest();
        live.request (livePieces, w, h, 2.0f, liveCrop);
        built (live, before);
        Thread::sleep (500);
        note ("the live room built again, the equipment room resting", &live);

        const auto visits = [&] (int times)   // back and forth, as a person choosing gear for one player after another
        {
            for (int i = 0; i < times; ++i)
            {
                before = equipment.latest();
                equipment.request (eqPieces, w, h, 2.0f, eqCrop);
                built (equipment, before);
                before = live.latest();
                live.request (livePieces, w, h, 2.0f, liveCrop);
                built (live, before);
            }

            Thread::sleep (500);
        };

        visits (5);
        note ("after five more visits to each", &live);
        visits (20);   // (does it level off? the plan's method: it must)
        note ("after twenty-five more visits to each", &live);

        live.rest();
        Thread::sleep (500);
        note ("both resting", &live);
    }

    Thread::sleep (300);
    note ("both closed", nullptr);

    auto* root = new DynamicObject();
    root->setProperty ("w", w);
    root->setProperty ("h", h);
    root->setProperty ("steps", steps);
    out.replaceWithText (JSON::toString (var (root)));

    if (pictures != File())
    {
        auto* r = new DynamicObject();
        r->setProperty ("w", w);
        r->setProperty ("h", h);
        r->setProperty ("system", SystemStats::getOperatingSystemName());
        r->setProperty ("rooms", reference);
        pictures.getChildFile ("reference-" + String (w) + "x" + String (h) + ".json").replaceWithText (JSON::toString (var (r)));
    }

    return {};
}
}
