// (Apple's headers first, with their Point and Component kept out of JUCE's way)
#define Point CarbonDummyPointName
#define Component CarbonDummyCompName
#include <CoreGraphics/CoreGraphics.h>
#include <ImageIO/ImageIO.h>
#include <mach/mach.h>
#include <sys/mman.h>
#undef Point
#undef Component

#include "StageArt.h"
#include "StageArtCommon.h"   // (what the Mac's and Windows' Art share: StageArtCommon.cpp, step S3)
#include "Platform.h"
#include "Amp.h"
#include "AmpPage.h"   // (amp::findPaint: a pedal's paint, as plain values for the art's thread)
#include "Looks.h"

// JUCE's own description of what its CoreGraphics drawing asks an image for (the CGImage to draw), and the pointer
// type it is written with. Neither is among the headers JUCE hands out to plain C++, and the JUCE in third_party/ is
// the one this is written against (9.0.5): MappedPixels below answers it, so that a picture kept in our own memory is
// drawn without JUCE first copying it. After a JUCE update, see that ImagePixelData::getNativeExtensions is still
// what juce_CoreGraphicsContext_mac.mm calls.
#include <juce_core/native/juce_CFHelpers_mac.h>
#include <juce_graphics/images/juce_ImagePixelDataNativeExtensions.h>

namespace stage
{
//==============================================================================
// decoding: ImageIO into buffers of our own, the bytes as the file holds them (sRGB, as the art script writes them)

namespace
{
template <typename T> struct CF
{
    T ref = nullptr;
    CF (T r = nullptr) : ref (r) {}
    ~CF()                       { if (ref != nullptr) CFRelease (ref); }
    CF (const CF&) = delete;
    CF& operator= (const CF&) = delete;
    operator T() const          { return ref; }
};

/** Decoded pixels, tight rows: one channel (grey), or four (premultiplied B, G, R, A as JUCE and CoreGraphics keep them;
    asked for `straight`: R, G, B, A as the file holds them, not premultiplied: a pedal's paint layer, whose R and G are
    numbers and not a colour). */
struct Pixels
{
    int w = 0, h = 0, channels = 1;
    std::vector<uint8> data;
    int64 bytes() const   { return (int64) data.size(); }
};

bool decode (const File& file, int channels, Pixels& out, int subsample = 1, bool straight = false)
{
    MemoryBlock bytes;

    if (! file.loadFileAsData (bytes) || bytes.isEmpty())
        return false;

    CF<CFDataRef> data (CFDataCreateWithBytesNoCopy (nullptr, (const UInt8*) bytes.getData(), (CFIndex) bytes.getSize(), kCFAllocatorNull));
    CF<CGImageSourceRef> source (CGImageSourceCreateWithData (data, nullptr));

    if (source == nullptr)
        return false;

    const int factor = subsample;
    CF<CFNumberRef> factorNumber (CFNumberCreate (nullptr, kCFNumberIntType, &factor));
    const void* keys[] = { kCGImageSourceShouldCache, kCGImageSourceSubsampleFactor };
    const void* values[] = { kCFBooleanFalse, factorNumber.ref };
    CF<CFDictionaryRef> options (CFDictionaryCreate (nullptr, keys, values, subsample > 1 ? 2 : 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    CF<CGImageRef> image (CGImageSourceCreateImageAtIndex (source, 0, options));

    if (image == nullptr)
        return false;

    const auto w = (int) CGImageGetWidth (image), h = (int) CGImageGetHeight (image);
    const auto bpc = (int) CGImageGetBitsPerComponent (image), bpp = (int) CGImageGetBitsPerPixel (image);
    const auto stride = (int) CGImageGetBytesPerRow (image);
    const auto alpha = CGImageGetAlphaInfo (image);
    const auto little = (CGImageGetBitmapInfo (image) & kCGBitmapByteOrderMask) == kCGBitmapByteOrder32Little;
    out.w = w;
    out.h = h;
    out.channels = channels;
    out.data.assign ((size_t) (w * h * channels), 0);

    if (bpc == 8 && (bpp == 8 || bpp == 16 || bpp == 24 || bpp == 32))
    {
        CF<CFDataRef> raw (CGDataProviderCopyData (CGImageGetDataProvider (image)));

        if (raw == nullptr)
            return false;

        const auto* src = CFDataGetBytePtr (raw);
        const auto comps = bpp / 8;
        const auto first = alpha == kCGImageAlphaFirst || alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaNoneSkipFirst;
        const auto hasAlpha = alpha == kCGImageAlphaFirst || alpha == kCGImageAlphaLast || alpha == kCGImageAlphaPremultipliedFirst
                           || alpha == kCGImageAlphaPremultipliedLast || alpha == kCGImageAlphaOnly;
        const auto premultiplied = alpha == kCGImageAlphaPremultipliedFirst || alpha == kCGImageAlphaPremultipliedLast;

        // where each channel is in a pixel: r, g, b, a (-1: none)
        int r = 0, g = 0, b = 0, a = -1;

        if (comps == 1)        { r = g = b = 0; a = alpha == kCGImageAlphaOnly ? 0 : -1; }
        else if (comps == 2)   { r = g = b = first ? 1 : 0; a = hasAlpha ? (first ? 0 : 1) : -1; }
        else if (comps == 3)   { r = 0; g = 1; b = 2; }
        else
        {
            int order[4];   // big-endian: as stored
            if (first) { order[0] = 3; order[1] = 0; order[2] = 1; order[3] = 2; }   // A R G B -> index of r,g,b,a
            else       { order[0] = 0; order[1] = 1; order[2] = 2; order[3] = 3; }   // R G B A
            r = order[0]; g = order[1]; b = order[2]; a = hasAlpha ? order[3] : -1;

            if (little)   // 32-bit little-endian: the bytes reversed
            {
                r = 3 - r; g = 3 - g; b = 3 - b;
                if (a >= 0) a = 3 - a;
            }
        }

        for (int y = 0; y < h; ++y)
        {
            const auto* row = src + (size_t) y * (size_t) stride;
            auto* to = out.data.data() + (size_t) (y * w * channels);

            for (int x = 0; x < w; ++x, row += comps, to += channels)
            {
                if (channels == 1)
                {
                    to[0] = row[r];
                    continue;
                }

                const int av = a >= 0 ? row[a] : 255;
                int rv = row[r], gv = row[g], bv = row[b];

                if (straight)
                {
                    if (premultiplied && av > 0 && av < 255)
                    {
                        rv = jmin (255, (rv * 255 + av / 2) / av);
                        gv = jmin (255, (gv * 255 + av / 2) / av);
                        bv = jmin (255, (bv * 255 + av / 2) / av);
                    }

                    to[0] = (uint8) rv; to[1] = (uint8) gv; to[2] = (uint8) bv; to[3] = (uint8) av;
                    continue;
                }

                if (! premultiplied && av < 255)
                {
                    rv = (rv * av + 127) / 255;
                    gv = (gv * av + 127) / 255;
                    bv = (bv * av + 127) / 255;
                }

                to[0] = (uint8) bv; to[1] = (uint8) gv; to[2] = (uint8) rv; to[3] = (uint8) av;
            }
        }

        return true;
    }

    // anything else (16 bits a channel): drawn by CoreGraphics into our own buffer
    CF<CGColorSpaceRef> space (channels == 1 ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
    CF<CGContextRef> context (CGBitmapContextCreate (out.data.data(), (size_t) w, (size_t) h, 8, (size_t) (w * channels), space,
                                                     channels == 1 ? (CGBitmapInfo) kCGImageAlphaNone
                                                                   : (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little));
    if (context == nullptr)
        return false;

    CGContextDrawImage (context, CGRectMake (0, 0, w, h), image);

    if (straight && channels == 4)   // (drawn premultiplied B, G, R, A: back to R, G, B, A as the file has them, near enough)
        for (size_t i = 0; i < out.data.size(); i += 4)
        {
            auto* px = out.data.data() + i;
            const int av = px[3], bv = px[0], gv = px[1], rv = px[2];
            const auto un = [av] (int v) { return (uint8) (av > 0 ? jmin (255, (v * 255 + av / 2) / av) : 0); };
            px[0] = un (rv); px[1] = un (gv); px[2] = un (bv); px[3] = (uint8) av;
        }

    return true;
}

/** Memory of our own for a large picture, straight from the system and given back to it the moment it is let go.
    (malloc keeps large freed blocks counted against the app: measured, plan 9.6 and 10.3.) Zeroed when made. */
struct Mapped
{
    Mapped() = default;
    explicit Mapped (size_t bytes)  : size (bytes)
    {
        auto* p = bytes > 0 ? mmap (nullptr, bytes, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0) : MAP_FAILED;
        data = p == MAP_FAILED ? nullptr : (uint8*) p;

        if (data == nullptr)
            size = 0;
    }

    Mapped (const Mapped&) = delete;
    Mapped& operator= (const Mapped&) = delete;
    Mapped (Mapped&& o) noexcept  : data (o.data), size (o.size)   { o.data = nullptr; o.size = 0; }
    Mapped& operator= (Mapped&& o) noexcept                         { std::swap (data, o.data); std::swap (size, o.size); return *this; }
    ~Mapped()   { if (data != nullptr) munmap (data, size); }

    uint8* data = nullptr;
    size_t size = 0;
};

/** A finished picture in memory of our own (Mapped), as a JUCE image the views draw like any other (premultiplied
    B, G, R, A in rows of width x 4: what JUCE's own ARGB image and DrawInto expect).

    Why not JUCE's own image (NativeImageType): its pixels come from malloc, a block of the picture's size made at each
    visit to a room and freed at the next. CoreGraphics takes its buffers for drawing the plate from the same allocator
    and keeps them, marked as memory the system may empty, which costs nothing; but one that lands where a freed
    picture was cannot be emptied, and stays counted. Measured 2026-12-11 (plan 10.3): the two rooms taking turns on a
    5K screen, 568 MB after twenty-five visits and not level; in a model of nothing but the plate draw and a picture,
    +445 MB with the picture from malloc, +49 MB (the two pictures) with it mapped, and all of that back when both
    close. JUCE's image also copied its pixels once more for CoreGraphics, through malloc, the first time each frame was
    painted. Here the CGImage JUCE asks for is made over these very bytes.

    The mapping is let go when the last of this object and any CGImage made over it has gone (the provider keeps the
    mapping, not this object, which keeps the image). The bytes are written only by Art's thread and only while no
    frame holds the picture (Art::pictureFor); every write forgets the CGImage first. */
class MappedPixels final : public ImagePixelData
{
public:
    MappedPixels (int w, int h)
        : ImagePixelData (Image::ARGB, w, h),
          lineStride (jmax (1, w) * 4),
          memory (std::make_shared<Mapped> ((size_t) lineStride * (size_t) jmax (1, h)))
    {
    }

    ~MappedPixels() override   { forgetImage(); }

    bool ok() const   { return memory->data != nullptr; }

    std::unique_ptr<LowLevelGraphicsContext> createLowLevelContext() override
    {
        forgetImage();
        sendDataChangeMessage();
        return std::make_unique<LowLevelGraphicsSoftwareRenderer> (Image (ImagePixelData::Ptr (this)));
    }

    void initialiseBitmapData (Image::BitmapData& bitmap, int x, int y, Image::BitmapData::ReadWriteMode mode) override
    {
        const auto offset = (size_t) x * 4 + (size_t) y * (size_t) lineStride;
        bitmap.data = memory->data + offset;
        bitmap.size = (size_t) lineStride * (size_t) height - offset;
        bitmap.pixelFormat = pixelFormat;
        bitmap.lineStride = lineStride;
        bitmap.pixelStride = 4;

        if (mode != Image::BitmapData::readOnly)
        {
            forgetImage();
            sendDataChangeMessage();
        }
    }

    Ptr clone() override;
    std::unique_ptr<ImageType> createType() const override;

    NativeExtensions getNativeExtensions() override
    {
        struct Wrapped
        {
            CGContextRef getCGContext() const                                  { return nullptr; }   // (nothing of JUCE's draws into a picture this way)
            CFUniquePtr<CGImageRef> getCGImage (CGColorSpaceRef space) const   { return self->image (space); }
            juce::Point<int> getTopLeft() const                                { return {}; }

            ReferenceCountedObjectPtr<MappedPixels> self;
        };

        return NativeExtensions { Wrapped { this } };
    }

private:
    /** The picture as a CGImage over the mapped bytes themselves, made once and kept until the bytes are next written. */
    CFUniquePtr<CGImageRef> image (CGColorSpaceRef space)
    {
        const std::lock_guard<std::mutex> sl (imageLock);

        if (made == nullptr && ok())
        {
            auto* kept = new std::shared_ptr<Mapped> (memory);
            CF<CGDataProviderRef> provider (CGDataProviderCreateWithData (kept, memory->data, memory->size,
                                                                           [] (void* info, const void*, size_t) { delete (std::shared_ptr<Mapped>*) info; }));
            if (provider != nullptr)
                made = CGImageCreate ((size_t) width, (size_t) height, 8, 32, (size_t) lineStride, space,
                                      (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little,
                                      provider, nullptr, true, kCGRenderingIntentDefault);
        }

        // (none: JUCE then copies the pixels itself, as it does for any image that is not its own)
        return CFUniquePtr<CGImageRef> { made != nullptr ? CGImageRetain (made) : nullptr };
    }

    void forgetImage()
    {
        const std::lock_guard<std::mutex> sl (imageLock);

        if (made != nullptr)
            CGImageRelease (made);

        made = nullptr;
    }

    const int lineStride;
    std::shared_ptr<Mapped> memory;
    std::mutex imageLock;
    CGImageRef made = nullptr;
};

/** What makes another image like a picture (a copy of one, say): mapped too when it is ARGB, else JUCE's own. */
struct MappedImageType final : public ImageType
{
    ImagePixelData::Ptr create (Image::PixelFormat format, int w, int h, bool clear) const override
    {
        if (format == Image::ARGB)
            if (ImagePixelData::Ptr mapped (new MappedPixels (w, h)); static_cast<MappedPixels*> (mapped.get())->ok())
                return mapped;   // (mapped memory arrives zeroed)

        return NativeImageType().create (format, w, h, clear);
    }

    int getTypeID() const override   { return 0x4c52; }   // (JUCE's own are 1, 2 and 3)
};

ImagePixelData::Ptr MappedPixels::clone()
{
    auto copy = MappedImageType().create (pixelFormat, width, height, false);

    if (ok())
    {
        const Image::BitmapData to (Image (copy), Image::BitmapData::writeOnly);

        for (int y = 0; y < height; ++y)
            memcpy (to.getLinePointer (y), memory->data + (size_t) y * (size_t) lineStride, (size_t) lineStride);
    }

    return copy;
}

std::unique_ptr<ImageType> MappedPixels::createType() const   { return std::make_unique<MappedImageType>(); }

/** A file's picture as ImageIO hands it out: decoded when it is drawn, into ImageIO's own memory, and not kept. Its
    numbers are taken as sRGB whatever the file says, as decode() takes them. */
CGImageRef openImage (const File& file, int subsample = 1)
{
    const auto path = file.getFullPathName().toStdString();
    CF<CFURLRef> url (CFURLCreateFromFileSystemRepresentation (nullptr, (const UInt8*) path.data(), (CFIndex) path.size(), false));
    CF<CGImageSourceRef> source (url != nullptr ? CGImageSourceCreateWithURL (url, nullptr) : nullptr);

    if (source == nullptr)
        return nullptr;

    const int factor = subsample;
    CF<CFNumberRef> factorNumber (CFNumberCreate (nullptr, kCFNumberIntType, &factor));
    const void* keys[] = { kCGImageSourceShouldCache, kCGImageSourceSubsampleFactor };
    const void* values[] = { kCFBooleanFalse, factorNumber.ref };
    CF<CFDictionaryRef> options (CFDictionaryCreate (nullptr, keys, values, subsample > 1 ? 2 : 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks));
    auto* image = CGImageSourceCreateImageAtIndex (source, 0, options);

    if (image != nullptr && CGColorSpaceGetModel (CGImageGetColorSpace (image)) == kCGColorSpaceModelRGB)
    {
        CF<CGColorSpaceRef> space (CGColorSpaceCreateWithName (kCGColorSpaceSRGB));

        if (auto* same = CGImageCreateCopyWithColorSpace (image, space))
        {
            CGImageRelease (image);
            image = same;
        }
    }

    return image;
}

/** A CGImage over pixels it owns from now on (freed with it). */
CGImageRef makeImage (Pixels&& pixels)
{
    auto* owned = new std::vector<uint8> (std::move (pixels.data));
    CF<CGDataProviderRef> provider (CGDataProviderCreateWithData (owned, owned->data(), owned->size(),
                                                                  [] (void* info, const void*, size_t) { delete (std::vector<uint8>*) info; }));
    CF<CGColorSpaceRef> space (pixels.channels == 1 ? CGColorSpaceCreateDeviceGray() : CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
    return CGImageCreate ((size_t) pixels.w, (size_t) pixels.h, 8, (size_t) (8 * pixels.channels), (size_t) (pixels.w * pixels.channels), space,
                          pixels.channels == 1 ? (CGBitmapInfo) kCGImageAlphaNone : (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little,
                          provider, nullptr, false, kCGRenderingIntentDefault);
}

/** A CoreGraphics context drawing straight into a JUCE ARGB image (premultiplied BGRA, sRGB: as JUCE's own). */
struct DrawInto
{
    DrawInto (Image& image)  : data (image, Image::BitmapData::readWrite)
    {
        CF<CGColorSpaceRef> space (CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
        context = CGBitmapContextCreate (data.data, (size_t) data.width, (size_t) data.height, 8, (size_t) data.lineStride, space,
                                         (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little);
        CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
    }

    ~DrawInto()   { if (context != nullptr) CGContextRelease (context); }

    /** A rectangle in picture pixels, y down, as CoreGraphics wants it (y up). */
    CGRect flipped (Rectangle<double> r) const   { return CGRectMake (r.getX(), data.height - r.getBottom(), r.getWidth(), r.getHeight()); }

    Image::BitmapData data;
    CGContextRef context = nullptr;
};

/** The alpha of a picture, drawn at another size into one channel of our own (w x h). */
std::vector<uint8> alphaAt (CGImageRef image, Rectangle<double> where, int w, int h)
{
    std::vector<uint8> a ((size_t) (w * h), 0);
    CF<CGContextRef> context (CGBitmapContextCreate (a.data(), (size_t) w, (size_t) h, 8, (size_t) w, nullptr, (CGBitmapInfo) kCGImageAlphaOnly));

    if (context != nullptr)
    {
        CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
        CGContextDrawImage (context, CGRectMake (where.getX(), h - where.getBottom(), where.getWidth(), where.getHeight()), image);
    }

    return a;
}

/** A grey picture (a floor patch) drawn at another size into one grey channel of our own: its values, not its alpha. */
std::vector<uint8> greyAt (CGImageRef image, Rectangle<double> where, int w, int h)
{
    std::vector<uint8> a ((size_t) (w * h), 0);
    CF<CGColorSpaceRef> grey (CGColorSpaceCreateDeviceGray());
    CF<CGContextRef> context (CGBitmapContextCreate (a.data(), (size_t) w, (size_t) h, 8, (size_t) w, grey, (CGBitmapInfo) kCGImageAlphaNone));

    if (context != nullptr)
    {
        CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
        CGContextDrawImage (context, CGRectMake (where.getX(), h - where.getBottom(), where.getWidth(), where.getHeight()), image);
    }

    return a;
}

}

//==============================================================================
struct Art::Decoded
{
    CGImageRef beauty = nullptr, shadow = nullptr;
    int64 bytes = 0;
    uint64 lastUse = 0;
    ~Decoded()   { if (beauty != nullptr) CGImageRelease (beauty); if (shadow != nullptr) CGImageRelease (shadow); }
};

/** A layer drawn once at the picture's size, on whole pixels (P1): a change of band then only copies pixels. */
struct Scaled
{
    Rectangle<int> area, shadowArea;     // in picture pixels
    CGImageRef beauty = nullptr, shadow = nullptr;
    int64 bytes = 0;
    Scaled() = default;
    Scaled (const Scaled&) = delete;
    ~Scaled()   { if (beauty != nullptr) CGImageRelease (beauty); if (shadow != nullptr) CGImageRelease (shadow); }
};

struct Art::Base
{
    Mapped picture;                      // the plate's visible part at the picture's size, on the background: premultiplied B, G, R, A, rows of w * 4
    int w = 0, h = 0;
    Rectangle<double> crop;
    std::map<String, Patch> patches;
    std::map<String, Outline> outlines;  // each piece's outline at this size and crop, made once (spot/item)
    std::map<String, std::unique_ptr<Scaled>> scaled;   // each piece's layer at this size and crop, made once (spot/item)
};

Image Art::pictureFor (int w, int h)
{
    // a composite no frame holds any more (only this list does) is drawn over again: the same memory, not new each time
    // (2026-12-08: a new 21 MB picture per composite at 1920 kept malloc's freed blocks growing; since 2026-12-11 a
    //  picture is not malloc's at all)
    pictures.erase (std::remove_if (pictures.begin(), pictures.end(), [w, h] (const Image& i)
                                    { return (i.getWidth() != w || i.getHeight() != h) && i.getReferenceCount() <= 1; }), pictures.end());

    for (auto& i : pictures)
        if (i.getReferenceCount() <= 1)
            return i;

    // in memory of our own, not malloc's (see MappedPixels); JUCE's own image only if the system would not map it
    pictures.push_back (Image (MappedImageType().create (Image::ARGB, w, h, false)));
    return pictures.back();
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

    Pixels beauty, shadow;

    if (! decode (cat->file (spotId, item, ".png"), 4, beauty))
    {
        f.missing.add (spotId + "/" + item);
        return nullptr;
    }

    ++f.decoded;

    // a pedal's body: its paint layer tinted in the piece's paint, its other parts over it (section 6), and from here on
    // an ordinary beauty. The paint layer is held only while this is made.
    if (auto* info = cat->layer (spotId, item); info != nullptr && info->paint)
    {
        Pixels paint;

        if (! decode (cat->file (spotId, item, ".paint.png"), 4, paint, 1, true) || paint.w != beauty.w || paint.h != beauty.h)
        {
            f.missing.add (spotId + "/" + item + ".paint");
            return nullptr;
        }

        ++f.decoded;
        std::vector<uint8> tinted (beauty.data.size());
        tintPedal (cat->tint, *info, piece.paint, piece.sheen, paint.data.data(), beauty.data.data(), tinted.data(), beauty.w * beauty.h);
        beauty.data = std::move (tinted);
    }

    auto d = std::make_unique<Decoded>();
    d->bytes = beauty.bytes();
    d->beauty = makeImage (std::move (beauty));

    if (decode (cat->file (spotId, item, ".shadow.png"), 1, shadow))
    {
        ++f.decoded;
        d->bytes += shadow.bytes();
        d->shadow = makeImage (std::move (shadow));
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

            if (decode (cat->dir.getChildFile (p.floorFile), 1, px))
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
        pictures.erase (std::remove_if (pictures.begin(), pictures.end(), [] (const Image& i) { return i.getReferenceCount() <= 1; }), pictures.end());
        const auto b0 = Time::getMillisecondCounterHiRes();
        auto b = std::make_unique<Base>();
        b->w = W;
        b->h = H;
        b->crop = rq.crop;
        b->picture = Mapped ((size_t) W * (size_t) H * 4);

        // The plate is drawn by ImageIO straight into that picture: the file is never read into a buffer of ours and its
        // full-size pixels are never held by us (three full-size buffers passed through malloc here until 2026-12-10, 250 MB
        // that stayed counted after they were freed). The smallest plate that is large enough: one the art scaled down
        // ("smaller"), else the full one decoded at half or a quarter size when the picture is well under that.
        const auto plateArea = toPicture (cat->master);
        auto plateFile = cat->plateFile;
        auto plateWidth = (double) cat->master.getWidth();

        for (auto& smaller : cat->smallerPlates)
            if (const auto w = cat->master.getWidth() * smaller.scale; w < plateWidth && plateArea.getWidth() <= w * 1.05)
            {
                plateFile = smaller.file;
                plateWidth = w;
            }

        int subsample = 1;

        while (subsample < 4 && plateArea.getWidth() * (subsample * 2) <= plateWidth * 1.05)
            subsample *= 2;

        CF<CGColorSpaceRef> space (CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
        CF<CGContextRef> context (b->picture.data != nullptr
                                    ? CGBitmapContextCreate (b->picture.data, (size_t) W, (size_t) H, 8, (size_t) W * 4, space,
                                                             (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little)
                                    : nullptr);
        CF<CGImageRef> image (openImage (cat->dir.getChildFile (plateFile), subsample));

        if (context != nullptr)
        {
            CGContextSetRGBFillColor (context, background.getFloatRed(), background.getFloatGreen(), background.getFloatBlue(), 1.0);
            CGContextFillRect (context, CGRectMake (0, 0, W, H));

            if (image != nullptr)
            {
                ++f->decoded;
                CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
                CGContextDrawImage (context, CGRectMake (plateArea.getX(), H - plateArea.getBottom(), plateArea.getWidth(), plateArea.getHeight()), image);
            }
        }

        if (image == nullptr || context == nullptr)
            f->missing.add (plateFile);

        // the floor patches at this size: their light, and their edges (1 pt, 2 pt, dashed)
        for (auto& p : cat->places)
        {
            const auto mask = floorMask (p.id);

            if (mask == nullptr)
                continue;

            const auto at = toPicture (p.floorBox);
            const auto pad = (int) std::ceil (2.0 * rq.scale) + 2;
            const auto area = at.getSmallestIntegerContainer().expanded (pad);
            Pixels px { mask->w, mask->h, 1, mask->a };
            CF<CGImageRef> image (makeImage (std::move (px)));
            const auto a = greyAt (image, at - area.getPosition().toDouble(), area.getWidth(), area.getHeight());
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

    // 2. every shadow, then every beauty far to near, over a copy of the plate
    Image picture = pictureFor (W, H);
    {
        const Image::BitmapData to (picture, Image::BitmapData::writeOnly);

        if (base->picture.data != nullptr)
            for (int y = 0; y < H; ++y)
                memcpy (to.getLinePointer (y), base->picture.data + (size_t) y * (size_t) W * 4, (size_t) W * 4);
    }
    std::vector<Decoded*> layers;

    for (auto& piece : rq.pieces)
        layers.push_back (decodedLayer (piece, *f));

    // each layer at the picture's size, made once per size and crop (resampling 40 big layers each time cost ~0.4 s)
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
                Pixels px { slot->area.getWidth(), slot->area.getHeight(), 4, std::vector<uint8> ((size_t) (slot->area.getWidth() * slot->area.getHeight() * 4), 0) };
                CF<CGColorSpaceRef> space (CGColorSpaceCreateWithName (kCGColorSpaceSRGB));
                CF<CGContextRef> context (CGBitmapContextCreate (px.data.data(), (size_t) px.w, (size_t) px.h, 8, (size_t) px.w * 4, space,
                                                                 (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little));
                if (context != nullptr)
                {
                    const auto r = at - slot->area.getPosition().toDouble();
                    CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
                    CGContextDrawImage (context, CGRectMake (r.getX(), px.h - r.getBottom(), r.getWidth(), r.getHeight()), d->beauty);
                }

                slot->bytes += px.bytes();
                slot->beauty = makeImage (std::move (px));
            }

            if (d->shadow != nullptr)
            {
                const auto sat = toPicture (info->shadowBox);
                slot->shadowArea = sat.getSmallestIntegerContainer().getIntersection ({ 0, 0, W, H });

                if (! slot->shadowArea.isEmpty())
                {
                    auto grey = greyAt (d->shadow, sat - slot->shadowArea.getPosition().toDouble(), slot->shadowArea.getWidth(), slot->shadowArea.getHeight());
                    Pixels px { slot->shadowArea.getWidth(), slot->shadowArea.getHeight(), 1, std::move (grey) };
                    slot->bytes += px.bytes();
                    slot->shadow = makeImage (std::move (px));
                }
            }
        }

        drawn[i] = slot.get();
    }

    {
        DrawInto into (picture);
        CGContextSetInterpolationQuality (into.context, kCGInterpolationNone);   // (whole pixels, one to one)

        for (auto* sc : drawn)
            if (sc != nullptr && sc->shadow != nullptr)
            {
                // the shadow darkens what is under it by its value: black, with the shadow as its alpha
                const auto r = into.flipped (sc->shadowArea.toDouble());
                CGContextSaveGState (into.context);
                CGContextClipToMask (into.context, r, sc->shadow);
                CGContextSetRGBFillColor (into.context, 0, 0, 0, 1);
                CGContextFillRect (into.context, r);
                CGContextRestoreGState (into.context);
            }

        for (size_t i = 0; i < drawn.size(); ++i)
            if (auto* sc = drawn[i]; sc != nullptr && sc->beauty != nullptr)
            {
                const auto r = into.flipped (sc->area.toDouble());

                if (! rq.pieces[i].faded)
                {
                    CGContextDrawImage (into.context, r, sc->beauty);
                    continue;
                }

                // faded (on standby, in the equipment room): the piece darkened in a layer of its own, so only it is
                CGContextBeginTransparencyLayerWithRect (into.context, r, nullptr);
                CGContextDrawImage (into.context, r, sc->beauty);
                CGContextSetBlendMode (into.context, kCGBlendModeSourceAtop);
                CGContextSetRGBFillColor (into.context, 0.04, 0.04, 0.05, fadedDarkness);
                CGContextFillRect (into.context, r);
                CGContextEndTransparencyLayer (into.context);
                CGContextSetBlendMode (into.context, kCGBlendModeNormal);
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
        else if (auto* d = layers[i]; d != nullptr && info != nullptr)
        {
            const auto at = toPicture (info->box);
            const auto pad = (int) std::ceil (2.0 * rq.scale) + 2;
            o.area = at.getSmallestIntegerContainer().expanded (pad);
            const auto aw = o.area.getWidth(), ah = o.area.getHeight();
            const auto a = alphaAt (d->beauty, at - o.area.getPosition().toDouble(), aw, ah);
            auto thin = ring (a, aw, ah, jmax (1, roundToInt (rq.scale)), 100);
            auto thick = ring (a, aw, ah, jmax (2, roundToInt (2.0f * rq.scale)), 100);

            for (auto j : nearer)
            {
                const auto cover = alphaAt (layers[j]->beauty, toPicture (cat->layer (rq.pieces[j].spot, rq.pieces[j].item)->box) - o.area.getPosition().toDouble(), aw, ah);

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

            if (decode (cat->file (rq.pieces[i].spot, rq.pieces[i].item, ".hit.png"), 1, px))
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
