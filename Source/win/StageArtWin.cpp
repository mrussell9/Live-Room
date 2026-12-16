#include "../StageArt.h"
#include "../StageArtCommon.h"
#include "StagePixels.h"
#include "StageDecodeWin.h"

/*  THE ROOMS' PICTURES ON WINDOWS (docs/windows-port-plan.md 2.3.1, step W6): Windows' share of the Art, the part
    each system has its own of. The Mac's is Source/StageArt.cpp (CoreGraphics, ImageIO); what both share (request,
    rest, run, the masks, the helpers) is Source/StageArtCommon.cpp, and the catalogue and layouts are
    Source/StageCatalogue.cpp. The same steps as the Mac's build, in the same order, filling the same Frame:

      a file's pixels     Windows' own decoder, WIC (StageDecodeWin.cpp): grey as one byte a pixel, the beauty as
                          premultiplied B, G, R, A, a paint layer straight, as the file holds it
      the plate           the smallest of the catalogue's plates that is large enough (the 1.05 rule), read in bands
                          of rows and scaled as it is read: never held whole, never two at once
      scaling             Lanczos 3 on the stored values, its window widened by the reduction (StagePixels.cpp)
      the composite       loops over rows on whole pixels: a copy of the plate, each shadow, each beauty far to near,
                          a faded piece darkened first (the Mac's colour and fadedDarkness)
      the frame's picture JUCE's own image (NativeImageType), new for every composite and written once, whole,
                          through Image::BitmapData before the frame is handed over, never again (2.3.1 point 3:
                          on Windows that is the kind Direct2D keeps on the graphics card between paints, and an
                          image the art's thread writes is never one that has been painted). No juce::Graphics is
                          opened by the art on any image.

    Thread: the art's own ("Live Room stage art", low priority, StageArtCommon.cpp's run), which never touches the
    Engine or a Member and never takes the message lock. Nothing here is called from the audio thread.
*/
namespace stage
{
namespace
{
using Pixels = wic::Picture;

/** A grey picture (a floor patch, a shadow) at another size, into one channel of our own (w x h). */
std::vector<uint8> greyAt (const Pixels& p, Rectangle<double> where, int w, int h)
{
    std::vector<uint8> out ((size_t) jmax (0, w * h), 0);

    if (p.channels == 1 && ! p.data.empty())
        pixels::scale (p.data.data(), p.w, p.h, 1, out.data(), w, h, where);

    return out;
}
}

//==============================================================================
struct Art::Decoded
{
    Pixels beauty, shadow;          // (shadow.data empty: the piece has none)
    int64 bytes = 0;
    uint64 lastUse = 0;
};

namespace
{
/** A layer at the picture's size, on whole pixels (P1): a change of band then only blends pixels. */
struct Scaled
{
    Rectangle<int> area, shadowArea;     // in picture pixels
    std::vector<uint8> beauty, shadow;   // premultiplied B, G, R, A over area; one channel over shadowArea
    int64 bytes = 0;
};

/** The alpha of a piece at the picture's size, within `area` (picture pixels): taken from its layer at that size,
    which is that alpha already; outside the picture, nothing. (The Mac draws the alpha again for this: alphaAt.) */
std::vector<uint8> alphaWithin (const Scaled& s, Rectangle<int> area)
{
    std::vector<uint8> a ((size_t) jmax (0, area.getWidth() * area.getHeight()), 0);
    const auto both = s.area.getIntersection (area);

    if (s.beauty.empty() || both.isEmpty())
        return a;

    for (int y = both.getY(); y < both.getBottom(); ++y)
    {
        const auto* from = s.beauty.data() + ((size_t) (y - s.area.getY()) * (size_t) s.area.getWidth() + (size_t) (both.getX() - s.area.getX())) * 4;
        auto* to = a.data() + (size_t) (y - area.getY()) * (size_t) area.getWidth() + (size_t) (both.getX() - area.getX());
        pixels::channelOf (from, to, both.getWidth(), 3);
    }

    return a;
}
}

struct Art::Base
{
    std::vector<uint8> picture;          // the plate's visible part at the picture's size, on the background: premultiplied B, G, R, A, rows of w * 4
    int w = 0, h = 0;
    Rectangle<double> crop;
    std::map<String, Patch> patches;
    std::map<String, Outline> outlines;  // each piece's outline at this size and crop, made once (spot/item)
    std::map<String, std::unique_ptr<Scaled>> scaled;   // each piece's layer at this size and crop, made once (spot/item)
};

/*  A new image for every composite, JUCE's own kind, written once (see the top of this file). No list is kept: an
    image let go by every frame is given back to the system then (a block this large is the system's own on Windows,
    not the heap's to keep; measured by Tests/stage_rooms.py's level rule). */
Image Art::pictureFor (int w, int h)
{
    return Image (Image::ARGB, jmax (1, w), jmax (1, h), false);
}

Art::Art (std::unique_ptr<Catalogue> c)  : Thread ("Live Room stage art"), cat (std::move (c))
{
    JUCE_ASSERT_MESSAGE_THREAD
    everyRoom().add (this);
    startThread (Thread::Priority::low);
}

Art::~Art()
{
    JUCE_ASSERT_MESSAGE_THREAD
    everyRoom().removeFirstMatchingValue (this);
    cancelPendingUpdate();
    signalThreadShouldExit();
    notify();
    stopThread (5000);
}

void Art::letGo()
{
    // (the background thread's own: the frame last made keeps its picture, its outlines and its patches, which are
    //  shared images, and the hit masks stay for the message thread)
    base.reset();
    cache.clear();
    pictures.clear();
    holding = false;
}

Art::Decoded* Art::decodedLayer (const Piece& piece, Frame& f)
{
    const auto& spotId = piece.spot;
    const auto& item = piece.item;
    const auto key = layerKey (*cat, piece);

    if (auto found = cache.find (key); found != cache.end())
    {
        found->second->lastUse = ++useCounter;
        return found->second.get();
    }

    auto d = std::make_unique<Decoded>();

    if (! wic::decode (cat->file (spotId, item, ".png"), 4, d->beauty))
    {
        f.missing.add (spotId + "/" + item);
        return nullptr;
    }

    ++f.decoded;

    // a pedal's body: its paint layer tinted in the piece's paint, its other parts over it (docs/room-pedals-plan.md
    // section 6), and from here on an ordinary beauty. The paint layer is held only while this is made.
    if (auto* info = cat->layer (spotId, item); info != nullptr && info->paint)
    {
        Pixels paint;

        if (! wic::decode (cat->file (spotId, item, ".paint.png"), 4, paint, true) || paint.w != d->beauty.w || paint.h != d->beauty.h)
        {
            f.missing.add (spotId + "/" + item + ".paint");
            return nullptr;
        }

        ++f.decoded;
        std::vector<uint8> tinted (d->beauty.data.size());
        tintPedal (cat->tint, *info, piece.paint, piece.sheen, paint.data.data(), d->beauty.data.data(), tinted.data(), d->beauty.w * d->beauty.h);
        d->beauty.data = std::move (tinted);
    }

    d->bytes = d->beauty.bytes();

    if (wic::decode (cat->file (spotId, item, ".shadow.png"), 1, d->shadow))
    {
        ++f.decoded;
        d->bytes += d->shadow.bytes();
    }
    else
    {
        d->shadow = {};
    }

    d->lastUse = ++useCounter;
    return (cache[key] = std::move (d)).get();
}

void Art::trimCache (int64 limit)
{
    for (;;)
    {
        int64 total = 0;
        auto oldest = cache.end();

        for (auto i = cache.begin(); i != cache.end(); ++i)
        {
            total += i->second->bytes;

            if (oldest == cache.end() || i->second->lastUse < oldest->second->lastUse)
                oldest = i;
        }

        if (total <= limit || oldest == cache.end())
            return;

        cache.erase (oldest);
    }
}

std::shared_ptr<Art::Frame> Art::build (const Request& rq)
{
    const auto started = Time::getMillisecondCounterHiRes();
    auto f = std::make_shared<Frame>();
    f->crop = rq.crop;
    f->scale = rq.scale;
    f->pieces = rq.pieces;
    const auto W = rq.w, H = rq.h;
    const auto sx = (double) W / rq.crop.getWidth(), sy = (double) H / rq.crop.getHeight();
    const auto toPicture = [&] (Rectangle<int> master)
    {
        return Rectangle<double> ((master.getX() - rq.crop.getX()) * sx, (master.getY() - rq.crop.getY()) * sy, master.getWidth() * sx, master.getHeight() * sy);
    };

    // the floor patches' masks, once (small: the hit areas of free places)
    if (floors.empty() && ! floorsTried)
        for (auto& p : cat->places)
        {
            floorsTried = true;

            if (p.floorFile.isEmpty())   // (no patch in this catalogue: the place is offered by its house gear alone)
                continue;

            Pixels px;

            if (wic::decode (cat->dir.getChildFile (p.floorFile), 1, px))
            {
                auto m = std::make_shared<Mask>();
                m->box = p.floorBox;
                m->scale = 1;
                m->w = px.w;
                m->h = px.h;
                m->a = std::move (px.data);
                const ScopedLock sl (lock);
                floors[p.id] = m;
            }
            else
            {
                f->missing.add (p.floorFile);
            }
        }

    // 1. the plate's visible part, kept while the size and crop stay (a change of band needs only the layers again)
    if (base == nullptr || base->w != W || base->h != H || base->crop != rq.crop)
    {
        base.reset();   // (the old one goes before the new is made: never two plates at once)
        const auto b0 = Time::getMillisecondCounterHiRes();
        auto b = std::make_unique<Base>();
        b->w = W;
        b->h = H;
        b->crop = rq.crop;
        b->picture.assign ((size_t) W * (size_t) H * 4, 0);

        // The smallest plate that is large enough (the Mac's choice, 1.05). It is read in bands of rows and scaled as
        // it is read: its full-size pixels are never held. (WIC cannot read a PNG at half size, as ImageIO can: the
        // Mac's subsampling below the smallest plate has no like here, and is not needed for its time.)
        const auto plateArea = toPicture (cat->master);
        auto plateFile = cat->plateFile;
        auto plateWidth = (double) cat->master.getWidth();

        for (auto& smaller : cat->smallerPlates)
            if (const auto w = cat->master.getWidth() * smaller.scale; w < plateWidth && plateArea.getWidth() <= w * 1.05)
            {
                plateFile = smaller.file;
                plateWidth = w;
            }

        int pw = 0, ph = 0;
        auto ok = false;

        if (auto rows = wic::openRows (cat->dir.getChildFile (plateFile), pw, ph))
        {
            ok = pixels::scale (*rows, pw, ph, 4, b->picture.data(), W, H, plateArea);

            if (ok)
                ++f->decoded;
        }

        if (! ok)
            f->missing.add (plateFile);

        // on the background, where the plate does not reach
        {
            const auto bg = background.withAlpha (1.0f);
            const int bgB = bg.getBlue(), bgG = bg.getGreen(), bgR = bg.getRed();
            auto* p = b->picture.data();

            for (size_t i = 0, n = (size_t) W * (size_t) H; i < n; ++i, p += 4)
                if (const int k = 255 - p[3]; k > 0)
                {
                    p[0] = (uint8) (p[0] + pixels::times (bgB, k));
                    p[1] = (uint8) (p[1] + pixels::times (bgG, k));
                    p[2] = (uint8) (p[2] + pixels::times (bgR, k));
                    p[3] = 255;
                }
        }

        // the floor patches at this size: their light, and their edges (1 pt, 2 pt, dashed)
        for (auto& p : cat->places)
        {
            const auto mask = floorMask (p.id);

            if (mask == nullptr)
                continue;

            const auto at = toPicture (p.floorBox);
            const auto pad = (int) std::ceil (2.0 * rq.scale) + 2;
            const auto area = at.getSmallestIntegerContainer().expanded (pad);
            const Pixels px { mask->w, mask->h, 1, mask->a };
            const auto a = greyAt (px, at - area.getPosition().toDouble(), area.getWidth(), area.getHeight());
            Patch patch;
            patch.area = area;
            patch.fill = channelImage (a, area.getWidth(), area.getHeight());
            const auto thin = ring (a, area.getWidth(), area.getHeight(), jmax (1, roundToInt (rq.scale)), 110);
            patch.edge = channelImage (thin, area.getWidth(), area.getHeight());
            patch.wide = channelImage (ring (a, area.getWidth(), area.getHeight(), jmax (2, roundToInt (2.0f * rq.scale)), 110), area.getWidth(), area.getHeight());
            auto dashed = thin;
            const auto dash = jmax (3, roundToInt (4.0f * rq.scale));

            for (int y = 0; y < area.getHeight(); ++y)
                for (int x = 0; x < area.getWidth(); ++x)
                    if (((x + area.getX()) / dash) % 2 == 1)
                        dashed[(size_t) (y * area.getWidth() + x)] = 0;

            patch.dashed = channelImage (dashed, area.getWidth(), area.getHeight());
            b->patches[p.id] = std::move (patch);
        }

        base = std::move (b);
        f->baseMs = Time::getMillisecondCounterHiRes() - b0;
    }

    std::vector<Decoded*> layers;

    for (auto& piece : rq.pieces)
        layers.push_back (decodedLayer (piece, *f));

    // each layer at the picture's size, made once per size and crop
    std::vector<const Scaled*> drawn (rq.pieces.size(), nullptr);

    for (size_t i = 0; i < rq.pieces.size(); ++i)
    {
        auto* d = layers[i];
        auto* info = cat->layer (rq.pieces[i].spot, rq.pieces[i].item);

        if (d == nullptr || info == nullptr)
            continue;

        const auto key = layerKey (*cat, rq.pieces[i]);   // (a pedal repainted is another layer)
        auto& slot = base->scaled[key];

        if (slot == nullptr)
        {
            slot = std::make_unique<Scaled>();
            const auto at = toPicture (info->box);
            slot->area = at.getSmallestIntegerContainer().getIntersection ({ 0, 0, W, H });

            if (! slot->area.isEmpty())
            {
                slot->beauty.assign ((size_t) (slot->area.getWidth() * slot->area.getHeight() * 4), 0);
                pixels::scale (d->beauty.data.data(), d->beauty.w, d->beauty.h, 4, slot->beauty.data(),
                               slot->area.getWidth(), slot->area.getHeight(), at - slot->area.getPosition().toDouble());
                slot->bytes += (int64) slot->beauty.size();
            }

            if (! d->shadow.data.empty())
            {
                const auto sat = toPicture (info->shadowBox);
                slot->shadowArea = sat.getSmallestIntegerContainer().getIntersection ({ 0, 0, W, H });

                if (! slot->shadowArea.isEmpty())
                {
                    slot->shadow = greyAt (d->shadow, sat - slot->shadowArea.getPosition().toDouble(), slot->shadowArea.getWidth(), slot->shadowArea.getHeight());
                    slot->bytes += (int64) slot->shadow.size();
                }
            }
        }

        drawn[i] = slot.get();
    }

    // 2. a copy of the plate, every shadow, then every beauty far to near: written once, whole, into a new picture
    Image picture = pictureFor (W, H);
    {
        const Image::BitmapData to (picture, Image::BitmapData::writeOnly);

        for (int y = 0; y < H; ++y)
            memcpy (to.getLinePointer (y), base->picture.data() + (size_t) y * (size_t) W * 4, (size_t) W * 4);

        for (auto* sc : drawn)
            if (sc != nullptr && ! sc->shadow.empty())
                for (int y = 0; y < sc->shadowArea.getHeight(); ++y)
                    pixels::shadowOver (to.getPixelPointer (sc->shadowArea.getX(), sc->shadowArea.getY() + y),
                                        sc->shadow.data() + (size_t) y * (size_t) sc->shadowArea.getWidth(), sc->shadowArea.getWidth());

        for (size_t i = 0; i < drawn.size(); ++i)
            if (auto* sc = drawn[i]; sc != nullptr && ! sc->beauty.empty())
                for (int y = 0; y < sc->area.getHeight(); ++y)
                {
                    auto* d = to.getPixelPointer (sc->area.getX(), sc->area.getY() + y);
                    const auto* s = sc->beauty.data() + (size_t) y * (size_t) sc->area.getWidth() * 4;

                    if (rq.pieces[i].faded)   // (on standby, in the equipment room: the piece darkened, only it)
                        pixels::fadedOver (d, s, sc->area.getWidth(), fadedDarkness);
                    else
                        pixels::over (d, s, sc->area.getWidth());
                }
    }

    // 3. each piece's outline at this size, from its alpha; its hit mask, kept for the message thread
    for (size_t i = 0; i < rq.pieces.size(); ++i)
    {
        Outline o;
        auto* info = cat->layer (rq.pieces[i].spot, rq.pieces[i].item);

        // Only where the piece itself is seen (the owner's word of 2026-12-11): what stands nearer the camera and overlaps
        // it takes its part of the ring away. The nearer pieces that overlap are part of the outline's key.
        std::vector<size_t> nearer;

        if (info != nullptr && layers[i] != nullptr)
        {
            const auto mine = toPicture (info->box).getSmallestIntegerContainer().expanded ((int) std::ceil (2.0 * rq.scale) + 2);

            for (size_t j = i + 1; j < rq.pieces.size(); ++j)
                if (auto* other = cat->layer (rq.pieces[j].spot, rq.pieces[j].item); other != nullptr && layers[j] != nullptr
                                                                                   && toPicture (other->box).getSmallestIntegerContainer().intersects (mine))
                    nearer.push_back (j);
        }

        auto outlineKey = rq.pieces[i].spot + "/" + rq.pieces[i].item;

        for (auto j : nearer)
            outlineKey << "|" << rq.pieces[j].spot << "/" << rq.pieces[j].item;

        if (auto made = base->outlines.find (outlineKey); made != base->outlines.end())
        {
            o = made->second;   // (the same images: shared, not copied)
            f->outlineBytes += channelBytes (o.thin) + channelBytes (o.thick);
        }
        else if (layers[i] != nullptr && info != nullptr && drawn[i] != nullptr)
        {
            const auto at = toPicture (info->box);
            const auto pad = (int) std::ceil (2.0 * rq.scale) + 2;
            o.area = at.getSmallestIntegerContainer().expanded (pad);
            const auto aw = o.area.getWidth(), ah = o.area.getHeight();
            const auto a = alphaWithin (*drawn[i], o.area);
            auto thin = pixels::ring (a, aw, ah, jmax (1, roundToInt (rq.scale)), 100);   // (the shared ring's answer, faster: StagePixels.h)
            auto thick = pixels::ring (a, aw, ah, jmax (2, roundToInt (2.0f * rq.scale)), 100);

            for (auto j : nearer)
            {
                if (drawn[j] == nullptr)
                    continue;

                const auto cover = alphaWithin (*drawn[j], o.area);

                for (size_t k = 0; k < cover.size(); ++k)
                    if (cover[k] > 64)
                        thin[k] = thick[k] = 0;
            }

            o.thin = channelImage (thin, aw, ah);
            o.thick = channelImage (thick, aw, ah);
            f->outlineBytes += channelBytes (o.thin) + channelBytes (o.thick);
            base->outlines[outlineKey] = o;
        }

        f->outlines.push_back (std::move (o));

        const auto key = rq.pieces[i].spot + "/" + rq.pieces[i].item;
        bool known;
        {
            const ScopedLock sl (lock);
            known = hits.count (key) > 0;
        }

        if (! known && info != nullptr)
        {
            Pixels px;

            if (wic::decode (cat->file (rq.pieces[i].spot, rq.pieces[i].item, ".hit.png"), 1, px))
            {
                auto m = std::make_shared<Mask>();
                m->box = info->hitBox;   // (box, unless the layer says otherwise)
                m->scale = info->hitScale;
                m->w = px.w;
                m->h = px.h;
                m->a = std::move (px.data);
                const ScopedLock sl (lock);
                hits[key] = m;
            }
        }
    }

    trimCache (cacheLimit);
    f->picture = picture;
    f->patches = base->patches;
    f->ms = Time::getMillisecondCounterHiRes() - started;

    for (auto& c : cache)
        f->cacheBytes += c.second->bytes;

    for (auto& sc : base->scaled)
        f->scaledBytes += sc.second->bytes;

    f->baseBytes = (int64) W * H * 4;
    f->pictureBytes = (int64) W * H * 4;

    for (auto& p : f->patches)
        f->outlineBytes += channelBytes (p.second.fill) + channelBytes (p.second.edge) + channelBytes (p.second.wide) + channelBytes (p.second.dashed);
    {
        const ScopedLock sl (lock);

        for (auto& m : hits)     f->maskBytes += (int64) m.second->a.size();
        for (auto& m : floors)   f->maskBytes += (int64) m.second->a.size();
    }

    return f;
}
}
