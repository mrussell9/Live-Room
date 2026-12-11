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

namespace stage
{
//==============================================================================
// stage.json

namespace
{
Rectangle<int> rectOf (const var& v)
{
    // (a missing or null box is an empty one: stage.json may say "floor": null for a catalogue made without patches)
    if (! v.isArray() || v.size() < 4)
        return {};

    return { (int) v[0], (int) v[1], (int) v[2], (int) v[3] };
}

Kind kindOf (const String& s)
{
    return s == "drum" ? Kind::drum : s == "keys" ? Kind::keys : s == "stringed" ? Kind::stringed : Kind::vocal;
}
}

std::unique_ptr<Catalogue> Catalogue::read (const File& dir, String& error)
{
    const auto json = JSON::parse (dir.getChildFile ("stage.json"));

    if (! json.isObject())
    {
        error = "no stage.json in " + dir.getFullPathName();
        return {};
    }

    auto c = std::make_unique<Catalogue>();
    c->dir = dir;
    c->master = { 0, 0, (int) json["master"][0], (int) json["master"][1] };
    c->safe = rectOf (json["safe"]);
    if (const auto plate = json["plate"]["png"].toString(); plate.isNotEmpty())
        c->plateFile = plate;

    // the same plate at smaller sizes, if the catalogue has them ("smaller": [ { "png": "plate@60.png", "scale": 0.6 } ])
    if (auto* list = json["plate"]["smaller"].getArray())
        for (auto& v : *list)
            if (const auto scale = (double) v["scale"]; scale > 0.0 && scale < 1.0 && dir.getChildFile (v["png"].toString()).existsAsFile())
                c->smallerPlates.push_back ({ v["png"].toString(), scale });

    // what stands in for an item the catalogue has no picture of in a spot, in the order to try them; and the plain,
    // unbranded gear for a plugin the app does not know (docs/stage-photoreal-plan.md 10.4)
    if (auto* standIns = json["standIn"].getDynamicObject())
        for (auto& item : standIns->getProperties())
            if (auto* list = item.value.getArray())
                for (auto& other : *list)
                    c->standIn[item.name.toString()].add (other.toString());

    if (auto* plain = json["plain"].getDynamicObject())
        for (auto& kind : plain->getProperties())
            c->plain[kind.name.toString()] = kind.value.toString();

    c->masterPerPt = (float) c->safe.getWidth() / 816.0f;   // (art/stage/room.json tags.safeWidthPt: the smallest room)

    if (auto* list = json["stations"].getArray())
        for (auto& s : *list)
        {
            Place p;
            p.id = s["id"].toString();
            p.name = s["name"].toString();
            p.kind = kindOf (s["kind"].toString());
            // (a catalogue still being made can lack a place's tag: it is not used, and the room keeps its older picture)
            if (! s["tagAnchor"].isArray() || s["tagAnchor"].size() < 2)
            {
                error = "stage.json has no name tag for " + p.id + " (is the catalogue still being made?)";
                return {};
            }

            p.tagAnchor = { (float) s["tagAnchor"][0], (float) s["tagAnchor"][1] };
            p.tagFloats = (bool) s["tagFloats"];
            p.tagWidthPt = s["tagWidth"].isVoid() || s["tagWidth"].isUndefined() ? 120.0f : (float) s["tagWidth"];
            p.cue = s["cue"].toString();
            if (s["floor"].isObject())   // (null: this catalogue has no floor patch for the place)
            {
                p.floorFile = s["floor"]["png"].toString();
                p.floorBox = rectOf (s["floor"]["box"]);
            }

            c->places.push_back (p);
        }

    if (auto* list = json["spots"].getArray())
        for (auto& s : *list)
            c->spots.push_back ({ s["id"].toString(), s["station"].toString(), s["kind"].toString(), s["house"].toString(), (int) s["order"] });

    if (auto* cues = json["cues"].getDynamicObject())
        for (auto& cue : cues->getProperties())
            c->spots.push_back ({ cue.name.toString(), cue.name.toString().fromFirstOccurrenceOf (".", false, false), "cue", {}, (int) cue.value["order"] });

    if (auto* spots = json["layers"].getDynamicObject())
        for (auto& spot : spots->getProperties())
            if (auto* items = spot.value.getDynamicObject())
                for (auto& item : items->getProperties())
                    c->layers[spot.name.toString()][item.name.toString()] = { rectOf (item.value["box"]), rectOf (item.value["shadowBox"]),
                                                                              item.value.hasProperty ("hitScale") ? (int) item.value["hitScale"] : 4 };

    std::stable_sort (c->spots.begin(), c->spots.end(), [] (const Spot& a, const Spot& b) { return a.order < b.order; });

    if (c->master.isEmpty() || c->safe.isEmpty() || c->places.empty())
    {
        error = "stage.json has no master, safe frame or places";
        return {};
    }

    // the app's table of places (StagePlaces.cpp) seats the band; a catalogue drawn for other places is refused (ids and
    // names in order, and the orders of preference). The pictures made for the older room of 14 places are, since
    // 2026-12-10: the Stage then keeps its older room picture (RoomComponent without art)
    const auto& table = plan();
    auto same = table.stations.size() == c->places.size();

    for (size_t i = 0; same && i < c->places.size(); ++i)
        same = table.stations[i].id == c->places[i].id && table.stations[i].name == c->places[i].name;

    const auto order = [&json] (const char* key)
    {
        StringArray out;

        if (auto* list = json["prefer"][key].getArray())
            for (auto& v : *list)
                out.add (v.toString());

        return out;
    };

    same = same && order ("drums") == table.drums && order ("keys") == table.keys && order ("guitar") == table.guitar
                && order ("bass") == table.bass && order ("vocals") == table.vocals;

    if (! same)
    {
        error = "stage.json's places are not the app's table of places (Source/StagePlaces.cpp)";
        return {};
    }

    return c;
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
    return dir.getChildFile ("layers").getChildFile (spotId).getChildFile (item + suffix);
}

//==============================================================================
// the band on the spots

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
        case InstrumentType::bass:    return m.model == 1 ? "pjbass" : "pbass";   // (art::models' third bass, the 4001, is not in the room's catalogue)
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

    if (m.followsDarkglass())
        return String ("darkglass_") + (m.darkglassCab == 1 ? "8x10" : "2x10") + "_" + (m.darkglassPedal == 1 ? "vdu" : "b7k");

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

    for (auto cab : { "2x10", "8x10" })
        for (auto pedal : { "b7k", "vdu" })
            out.add (String ("darkglass_") + cab + "_" + pedal);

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

std::vector<Piece> layout (const Catalogue& c, const Engine& engine)
{
    std::map<String, const Member*> at;   // place -> the player standing there

    for (auto* m : engine.members)
        if (m->ownerId == 0 && m->station.isNotEmpty())
            at[m->station] = m;

    std::vector<Piece> out;

    // one spot: the player's item if the catalogue has its picture, else the room's own item there, if any
    const auto put = [&] (const Catalogue::Spot& s, const String& item, int ownerId, int memberId)
    {
        if (item.isNotEmpty() && c.layer (s.id, item) != nullptr)
            return out.push_back ({ s.id, item, s.station, s.order, ownerId, memberId, false, {} });

        // no picture of that model here: what stage.json says may stand in for it, electric for electric, bass for bass
        // (P16, decided 2026-12-09; the table is the catalogue's own since 2026-12-10, plan 10.4)
        if (const auto others = c.standIn.find (item); others != c.standIn.end())
            for (auto& other : others->second)
                if (c.layer (s.id, other) != nullptr)
                    return out.push_back ({ s.id, other, s.station, s.order, ownerId, memberId, false, {} });

        if (s.house.isNotEmpty() && c.layer (s.id, s.house) != nullptr)
            out.push_back ({ s.id, s.house, s.station, s.order, ownerId, 0, true, item });
    };

    for (auto& s : c.spots)
    {
        if (s.kind == "cue")   // a cue mixer only at an occupied place (owner, P15); the front mics' one when any of the three is
        {
            const auto taken = s.station == "v" ? (at.count ("v1") + at.count ("v2") + at.count ("v3")) > 0 : at.count (s.station) > 0;

            if (taken && c.layer (s.id, "cue") != nullptr)
                out.push_back ({ s.id, "cue", s.station, s.order, s.station == "v" ? 0 : at[s.station]->id, 0, false, {} });

            continue;
        }

        const auto found = at.find (s.station);

        if (found == at.end())
        {
            put (s, {}, 0, 0);
            continue;
        }

        auto& player = *found->second;
        const auto instruments = engine.instrumentsOf (player);
        auto* live = engine.activeInstrument (player);
        auto* mic = player.type == InstrumentType::vocals ? &player : engine.micOf (player.id);
        const Member* chosen = nullptr;
        String item;

        const auto first = [&instruments] (std::function<bool (const Member&)> wanted) -> const Member*
        {
            for (auto* m : instruments)
                if (wanted (*m))
                    return m;

            return nullptr;
        };

        if (s.kind == "kit")
        {
            chosen = first ([] (const Member& m) { return m.type == InstrumentType::drums; });
        }
        else if (s.kind == "keys")
        {
            chosen = first ([] (const Member& m) { return m.type == InstrumentType::keys; });
        }
        else if (s.kind == "stand")   // A: the first guitar or bass, B: the second; with three or more the live one is always drawn (on B)
        {
            Array<const Member*> stringed;

            for (auto* m : instruments)
                if (m->type == InstrumentType::guitar || m->type == InstrumentType::bass)
                    stringed.add (m);

            const auto b = s.id.endsWith ("standB");

            if (b && stringed.size() >= 3 && live != nullptr && stringed.indexOf (live) >= 2)
                chosen = live;
            else
                chosen = stringed[b ? 1 : 0];
        }
        else if (s.kind == "amp")   // the live instrument's amp; with nothing live (or no amp on it), the first that has one
        {
            if (live != nullptr && live->usesAmp())
                chosen = live;
            else
                chosen = first ([] (const Member& m) { return m.usesAmp(); });

            item = chosen != nullptr ? ampItemFor (*chosen) : String();

            // a guitar or bass through a plugin the app does not know: the catalogue's plain amp, if it has one (plan 10.4)
            if (chosen == nullptr && ! c.plain.empty())
                if (auto* other = first ([] (const Member& m) { return (m.type == InstrumentType::guitar || m.type == InstrumentType::bass)
                                                                    && m.plugin.has_value() && m.amp != noAmp && ! m.followsPlugin(); }))
                {
                    const auto plain = c.plain.find (other->type == InstrumentType::bass ? "bassAmp" : "amp");

                    if (plain != c.plain.end())
                    {
                        chosen = other;
                        item = plain->second;
                    }
                }
        }
        else if (s.kind == "mic")
        {
            chosen = mic;
        }

        if (chosen != nullptr && item.isEmpty())
            item = itemFor (*chosen);

        put (s, item, player.id, chosen != nullptr ? chosen->id : 0);
    }

    return out;   // (far to near: the spots are sorted by order)
}

Rectangle<double> cropFor (const Catalogue& c, double w, double h)
{
    const auto safe = c.safe.toDouble();

    if (w <= 0.0 || h <= 0.0)
        return safe;

    const auto s = jmin (w / safe.getWidth(), h / safe.getHeight());
    const auto vw = w / s, vh = h / s;
    const auto above = safe.getY(), below = (double) c.master.getHeight() - safe.getBottom();
    const auto share = above + below > 0.0 ? above / (above + below) : 0.5;
    return { safe.getCentreX() - vw * 0.5, safe.getY() - (vh - safe.getHeight()) * share, vw, vh };
}

File artFolder()
{
    // The room is the catalogue built into the app (Resources/stage), in every copy (2026-12-10: the still room is the
    // Stage's home, plan 10). The two switches are for test copies, which have a data folder of their own.
    const auto testCopy = SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isNotEmpty();

    if (testCopy && SystemStats::getEnvironmentVariable ("LIVEROOM_NO_STAGE_ART", {}).isNotEmpty())   // (asking for the older room)
        return {};

    // LIVEROOM_STAGE_ART: another catalogue folder (the stage-artist's builds)
    const auto path = testCopy ? SystemStats::getEnvironmentVariable ("LIVEROOM_STAGE_ART", {}) : String();

    if (path.isNotEmpty())
        return File::isAbsolutePath (path) && File (path).getChildFile ("stage.json").existsAsFile() ? File (path) : File();

    const auto bundled = File::getSpecialLocation (File::currentApplicationFile).getChildFile ("Contents/Resources/stage");
    return bundled.getChildFile ("stage.json").existsAsFile() ? bundled : File();
}

int64 footprint()
{
    task_vm_info_data_t info {};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    return task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count) == KERN_SUCCESS ? (int64) info.phys_footprint : 0;
}

bool Art::Mask::hits (Point<double> p, int threshold) const
{
    const auto x = (int) std::floor ((p.x - box.getX()) / scale), y = (int) std::floor ((p.y - box.getY()) / scale);
    return x >= 0 && y >= 0 && x < w && y < h && a[(size_t) (y * w + x)] > threshold;
}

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

/** Decoded pixels, tight rows: one channel (grey), or four (premultiplied B, G, R, A as JUCE and CoreGraphics keep them). */
struct Pixels
{
    int w = 0, h = 0, channels = 1;
    std::vector<uint8> data;
    int64 bytes() const   { return (int64) data.size(); }
};

bool decode (const File& file, int channels, Pixels& out, int subsample = 1)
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
    // a composite no frame holds any more (only this list does) is drawn over again: the same blocks, not new ones each time
    // (memory, 2026-12-08: a new 21 MB picture per composite at 1920 kept malloc's freed blocks growing)
    pictures.erase (std::remove_if (pictures.begin(), pictures.end(), [w, h] (const Image& i)
                                    { return (i.getWidth() != w || i.getHeight() != h) && i.getReferenceCount() <= 1; }), pictures.end());

    for (auto& i : pictures)
        if (i.getReferenceCount() <= 1)
            return i;

    pictures.push_back (Image (Image::ARGB, w, h, false, NativeImageType()));
    return pictures.back();
}

Art::Art (std::unique_ptr<Catalogue> c)  : Thread ("Live Room stage art"), cat (std::move (c))
{
    startThread (Thread::Priority::low);
}

Art::~Art()
{
    cancelPendingUpdate();
    signalThreadShouldExit();
    notify();
    stopThread (5000);
}

void Art::request (const std::vector<Piece>& pieces, int w, int h, float scale, Rectangle<double> crop)
{
    const ScopedLock sl (lock);
    pending = Request { pieces, jmax (1, w), jmax (1, h), scale, crop };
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
        {
            const ScopedLock sl (lock);
            std::swap (next, pending);
            working = next.has_value();
        }

        if (! next.has_value())
        {
            wait (-1);
            continue;
        }

        auto built = build (*next);
        {
            const ScopedLock sl (lock);
            frame = std::move (built);
            working = false;
        }
        triggerAsyncUpdate();
    }
}

Art::Decoded* Art::decodedLayer (const String& spotId, const String& item, Frame& f)
{
    const auto key = spotId + "/" + item;

    if (auto found = cache.find (key); found != cache.end())
    {
        found->second->lastUse = ++useCounter;
        return found->second.get();
    }

    Pixels beauty, shadow;

    if (! decode (cat->file (spotId, item, ".png"), 4, beauty))
    {
        f.missing.add (key);
        return nullptr;
    }

    ++f.decoded;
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
        layers.push_back (decodedLayer (piece.spot, piece.item, *f));

    // each layer at the picture's size, made once per size and crop (resampling 40 big layers each time cost ~0.4 s)
    std::vector<const Scaled*> drawn (rq.pieces.size(), nullptr);

    for (size_t i = 0; i < rq.pieces.size(); ++i)
    {
        auto* d = layers[i];
        auto* info = cat->layer (rq.pieces[i].spot, rq.pieces[i].item);

        if (d == nullptr || info == nullptr)
            continue;

        const auto key = rq.pieces[i].spot + "/" + rq.pieces[i].item;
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

        for (auto* sc : drawn)
            if (sc != nullptr && sc->beauty != nullptr)
                CGContextDrawImage (into.context, into.flipped (sc->area.toDouble()), sc->beauty);
    }

    // 3. each piece's outline at this size, from its alpha; its hit mask, kept for the message thread
    for (size_t i = 0; i < rq.pieces.size(); ++i)
    {
        Outline o;
        auto* info = cat->layer (rq.pieces[i].spot, rq.pieces[i].item);
        const auto outlineKey = rq.pieces[i].spot + "/" + rq.pieces[i].item;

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
            o.thin = channelImage (ring (a, aw, ah, jmax (1, roundToInt (rq.scale)), 100), aw, ah);
            o.thick = channelImage (ring (a, aw, ah, jmax (2, roundToInt (2.0f * rq.scale)), 100), aw, ah);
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
                m->box = info->box;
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
