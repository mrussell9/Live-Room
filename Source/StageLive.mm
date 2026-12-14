/*  THE LIVE ROOM, the engine's side (docs/stage-photoreal-plan.md section 9; phase L0, the prototype).

    The only file that includes the engine's headers. See StageLive.h for what the rest of the app may know, and for
    the threads. In short: the message thread leaves the latest wish in `Wish` under a short lock; one render thread,
    which owns everything of Filament's, picks it up, draws while something is changing and sleeps otherwise.

    Filament starts threads of its own (one that talks to Metal, and its job workers, limited here to two). None of
    them is a real-time thread and none joins the audio workgroup. */

#include "StageLive.h"
#include "StageLivePath.h"

#import <AppKit/AppKit.h>
#import <ImageIO/ImageIO.h>
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <array>
#include <deque>
#include <functional>
#include <dlfcn.h>
#include <mach/mach.h>
#include <pthread.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#include <backend/PixelBufferDescriptor.h>
#include <filament/Camera.h>
#include <filament/ColorGrading.h>
#include <filament/Engine.h>
#include <filament/IndirectLight.h>
#include <filamat/MaterialBuilder.h>
#include <filament/LightManager.h>
#include <filament/Material.h>
#include <filament/MaterialInstance.h>
#include <filament/TextureSampler.h>
#include <filament/Options.h>
#include <filament/RenderableManager.h>
#include <filament/Renderer.h>
#include <filament/Scene.h>
#include <filament/Skybox.h>
#include <filament/SwapChain.h>
#include <filament/Texture.h>
#include <filament/ToneMapper.h>
#include <filament/TransformManager.h>
#include <filament/View.h>
#include <filament/Viewport.h>
#include <filament-iblprefilter/IBLPrefilterContext.h>
#include <gltfio/AssetLoader.h>
#include <gltfio/FilamentAsset.h>
#include <gltfio/MaterialProvider.h>
#include <gltfio/ResourceLoader.h>
#include <gltfio/TextureProvider.h>
#include <gltfio/materials/uberarchive.h>
#include <math/mat3.h>
#include <math/mat4.h>
#include <math/vec3.h>
#include <utils/EntityManager.h>
#include <utils/NameComponentManager.h>
#pragma clang diagnostic pop

//======================================================================================================================
/*  The view the room is drawn in. Its layer is a CAMetalLayer the engine presents into. It takes no mouse: a click goes
    to whatever of Live Room's is at that point (the Stage does its own picking, plan 9.7). */
@interface LiveRoomMetalView : NSView
@end

@implementation LiveRoomMetalView
- (instancetype) initWithFrame: (NSRect) frame
{
    if ((self = [super initWithFrame: frame]) != nil)
    {
        self.wantsLayer = YES;
        self.layerContentsRedrawPolicy = NSViewLayerContentsRedrawNever;
    }
    return self;
}
- (CALayer*) makeBackingLayer
{
    CAMetalLayer* layer = [CAMetalLayer layer];
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.opaque = YES;
    layer.framebufferOnly = NO;                         // (L0 reads frames back for its pictures)
    layer.allowsNextDrawableTimeout = YES;
    if (CGColorSpaceRef srgb = CGColorSpaceCreateWithName (kCGColorSpaceSRGB))
    {
        layer.colorspace = srgb;                        // the pictures are sRGB, whatever the display is
        CGColorSpaceRelease (srgb);
    }
    return layer;
}
- (BOOL) wantsUpdateLayer            { return YES; }
- (BOOL) isOpaque                    { return YES; }
- (NSView*) hitTest: (NSPoint) point { (void) point; return nil; }
@end

//======================================================================================================================
namespace stage
{
namespace
{
using namespace filament;
using filament::math::double3;
using filament::math::float3;
using filament::math::mat3f;
using filament::math::mat4f;
using Clock = std::chrono::steady_clock;

std::string str (NSString* s)             { const char* c = [s isKindOfClass: [NSString class]] ? [s UTF8String] : nullptr; return c != nullptr ? c : ""; }
NSString* ns (const std::string& s)       { NSString* n = [NSString stringWithUTF8String: s.c_str()]; return n != nil ? n : @""; }

double msSince (Clock::time_point t)   { return std::chrono::duration<double, std::milli> (Clock::now() - t).count(); }

/** The study's metres (x across, y into the room, z up) as the models have them (y up, -z into the room). */
double3 fromStudy (double x, double y, double z)   { return { x, z, -y }; }

double3 lookDirection (const Pose& p)
{
    const auto h = p.heading * M_PI / 180.0, t = p.pitch * M_PI / 180.0;
    const double dx = -std::sin (h) * std::cos (t), dy = std::cos (h) * std::cos (t), dz = std::sin (t);
    return fromStudy (dx, dy, dz);
}

using stage::path::ease;

//======================================================================================================================
/*  Blender's Filmic with a look, read from Blender's own tables (9.2: "Filmic measured from Blender"). The tables are
    read from the Blender on this Mac while this is a prototype; shipping them is a licence question for L1.

    scene linear (Rec.709) -> log2 over 25 stops -> the desaturation cube -> the look's contrast curve -> display.
    The engine wants linear Rec.2020 in and out, and applies the display's curve itself, so the display value is
    taken back through the sRGB curve before it is returned. */
struct BlenderFilmic final : public ToneMapper
{
    std::vector<float> curve;               // the look's 1D table over 0..1
    std::vector<float> cube;                // the desaturation cube, r fastest... as read (see at())
    int n = 0;
    bool ok = false;

    /** After the engine has built its own table from this one: the tables read from disk are not needed again. */
    void forget()   { curve = {}; cube = {}; }

    bool load (const std::string& folder, const std::string& look)
    {
        {
            std::ifstream in (folder + "/" + look);
            std::string line;
            bool values = false;
            while (std::getline (in, line))
            {
                if (line.find ('{') != std::string::npos) { values = true; continue; }
                if (line.find ('}') != std::string::npos) break;
                if (values) curve.push_back (std::strtof (line.c_str(), nullptr));
            }
        }
        {
            std::ifstream in (folder + "/filmic_desat65cube.spi3d");
            std::string line;
            std::getline (in, line); std::getline (in, line);
            int a = 0, b = 0, c = 0;
            in >> a >> b >> c;
            if (a > 1 && a == b && b == c)
            {
                n = a;
                cube.assign ((size_t) (n * n * n * 3), 0.0f);
                int i, j, k; float r, g, bl;
                while (in >> i >> j >> k >> r >> g >> bl)
                    if (i >= 0 && i < n && j >= 0 && j < n && k >= 0 && k < n)
                    {
                        auto* at = &cube[(size_t) (((i * n + j) * n + k) * 3)];
                        at[0] = r; at[1] = g; at[2] = bl;
                    }
            }
        }
        ok = curve.size() >= 16 && n > 1;
        return ok;
    }

    float3 cubeAt (float3 c) const
    {
        const auto f = c * (float) (n - 1);
        const int i0 = std::clamp ((int) f.x, 0, n - 2), j0 = std::clamp ((int) f.y, 0, n - 2), k0 = std::clamp ((int) f.z, 0, n - 2);
        const float u = std::clamp (f.x - (float) i0, 0.0f, 1.0f), v = std::clamp (f.y - (float) j0, 0.0f, 1.0f), w = std::clamp (f.z - (float) k0, 0.0f, 1.0f);
        const auto at = [this] (int i, int j, int k) { auto* p = &cube[(size_t) (((i * n + j) * n + k) * 3)]; return float3 { p[0], p[1], p[2] }; };
        const auto x00 = at (i0, j0, k0) * (1 - u) + at (i0 + 1, j0, k0) * u,         x10 = at (i0, j0 + 1, k0) * (1 - u) + at (i0 + 1, j0 + 1, k0) * u;
        const auto x01 = at (i0, j0, k0 + 1) * (1 - u) + at (i0 + 1, j0, k0 + 1) * u, x11 = at (i0, j0 + 1, k0 + 1) * (1 - u) + at (i0 + 1, j0 + 1, k0 + 1) * u;
        return (x00 * (1 - v) + x10 * v) * (1 - w) + (x01 * (1 - v) + x11 * v) * w;
    }

    float curveAt (float x) const
    {
        const auto f = std::clamp (x, 0.0f, 1.0f) * (float) (curve.size() - 1);
        const auto i = std::min ((size_t) f, curve.size() - 2);
        return curve[i] + (curve[i + 1] - curve[i]) * (f - (float) i);
    }

    float3 operator() (float3 c) const noexcept override
    {
        static const mat3f to709   {  1.6605f, -0.1246f, -0.0182f,   -0.5876f,  1.1329f, -0.1006f,   -0.0728f, -0.0083f,  1.1187f };
        static const mat3f to2020  {  0.6274f,  0.0691f,  0.0164f,    0.3293f,  0.9195f,  0.0880f,    0.0433f,  0.0113f,  0.8956f };
        auto v = to709 * c;
        const auto shape = [] (float x)
        {
            const float lo = -12.473931188f, hi = 12.526068812f;
            return std::clamp ((std::log2 (std::max (x, 1.0e-9f)) - lo) / (hi - lo), 0.0f, 1.0f);
        };
        v = cubeAt ({ shape (v.x), shape (v.y), shape (v.z) }) / 0.66f;
        const auto linear = [] (float s) { return s <= 0.04045f ? s / 12.92f : std::pow ((s + 0.055f) / 1.055f, 2.4f); };
        return to2020 * float3 { linear (curveAt (v.x)), linear (curveAt (v.y)), linear (curveAt (v.z)) };
    }
};

//======================================================================================================================
std::string readFile (const std::string& path)
{
    std::ifstream in (path, std::ios::binary);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

id jsonOf (const std::string& text)
{
    if (text.empty()) return nil;
    NSData* data = [NSData dataWithBytes: text.data() length: text.size()];
    return [NSJSONSerialization JSONObjectWithData: data options: 0 error: nil];
}

double numberAt (NSArray* a, NSUInteger i, double fallback = 0.0)
{
    return (a != nil && [a isKindOfClass: [NSArray class]] && i < a.count) ? [a[i] doubleValue] : fallback;
}

/** How many triangles a .glb draws: each mesh's index counts, times the nodes that use it. */
long long trianglesIn (const std::string& glb)
{
    if (glb.size() < 20 || std::memcmp (glb.data(), "glTF", 4) != 0) return 0;
    uint32_t length = 0;
    std::memcpy (&length, glb.data() + 12, 4);
    if (20 + (size_t) length > glb.size()) return 0;
    NSDictionary* doc = jsonOf (glb.substr (20, length));
    if (! [doc isKindOfClass: [NSDictionary class]]) return 0;
    NSArray* accessors = doc[@"accessors"];
    NSArray* meshes = doc[@"meshes"];
    std::vector<long long> perMesh;
    for (NSDictionary* mesh in meshes)
    {
        long long count = 0;
        for (NSDictionary* prim in mesh[@"primitives"])
        {
            NSNumber* indices = prim[@"indices"];
            NSNumber* position = prim[@"attributes"][@"POSITION"];
            NSNumber* use = indices != nil ? indices : position;
            if (use != nil && use.unsignedIntegerValue < accessors.count)
                count += [accessors[use.unsignedIntegerValue][@"count"] longLongValue] / 3;
        }
        perMesh.push_back (count);
    }
    long long total = 0;
    for (NSDictionary* node in doc[@"nodes"])
        if (NSNumber* mesh = node[@"mesh"]; mesh != nil && mesh.unsignedIntegerValue < perMesh.size())
            total += perMesh[mesh.unsignedIntegerValue];
    return total;
}

/** A .glb taken apart: its description and its binary part (the pictures are in there). */
struct Glb
{
    NSDictionary* doc = nil;
    const uint8_t* bin = nullptr;
    size_t binSize = 0;
    std::string folder;                     // where the .glb is, for pictures it names by file
    std::string stem;                       // its file name without ".glb", for the compressed copies of its pictures

    explicit Glb (const std::string& bytes, const std::string& itsFolder = {}, const std::string& itsStem = {})  : folder (itsFolder), stem (itsStem)
    {
        if (bytes.size() < 20 || std::memcmp (bytes.data(), "glTF", 4) != 0) return;
        uint32_t length = 0;
        std::memcpy (&length, bytes.data() + 12, 4);
        if (20 + (size_t) length > bytes.size()) return;
        doc = jsonOf (bytes.substr (20, length));
        if (! [doc isKindOfClass: [NSDictionary class]]) { doc = nil; return; }
        const auto next = 20 + (size_t) length;
        if (next + 8 <= bytes.size())
        {
            uint32_t size = 0;
            std::memcpy (&size, bytes.data() + next, 4);
            if (next + 8 + size <= bytes.size()) { bin = (const uint8_t*) bytes.data() + next + 8; binSize = size; }
        }
    }

    /** The compressed copy of the picture a texture uses, if Tests/stage_live_compress.m has written one:
        <folder>/compressed/<model>.image<n>.ktx. Mapped, not read: only the pages sent to the GPU are touched. */
    NSData* compressedPicture (NSNumber* texture) const
    {
        NSArray* textures = doc[@"textures"];
        if (stem.empty() || texture == nil || texture.unsignedIntegerValue >= textures.count) return nil;
        NSNumber* source = textures[texture.unsignedIntegerValue][@"source"];
        NSArray* images = doc[@"images"];
        if (source == nil || source.unsignedIntegerValue >= images.count) return nil;
        return compressedCopy (images[source.unsignedIntegerValue], source.unsignedLongValue);
    }

    /** A picture the model names by file (maps/<name>.png) has its copy at compressed/<name>.ktx; one inside the model at
        compressed/<model>.image<n>.ktx. */
    NSData* compressedCopy (NSDictionary* image, unsigned long n) const
    {
        NSString* uri = image[@"uri"];
        NSString* file = [uri isKindOfClass: [NSString class]] && ! [uri hasPrefix: @"data:"]
                            ? [NSString stringWithFormat: @"%@/compressed/%@.ktx", ns (folder), (uri.stringByRemovingPercentEncoding ?: uri).lastPathComponent.stringByDeletingPathExtension]
                            : [NSString stringWithFormat: @"%@/compressed/%@.image%lu.ktx", ns (folder), ns (stem), n];
        return [NSData dataWithContentsOfFile: file options: NSDataReadingMappedIfSafe error: nil];
    }

    /** The encoded bytes (PNG, JPEG) of the picture a texture uses. */
    NSData* picture (NSNumber* texture) const
    {
        NSArray* textures = doc[@"textures"];
        NSArray* images = doc[@"images"];
        NSArray* views = doc[@"bufferViews"];
        if (texture == nil || texture.unsignedIntegerValue >= textures.count) return nil;
        NSNumber* source = textures[texture.unsignedIntegerValue][@"source"];
        if (source == nil || source.unsignedIntegerValue >= images.count) return nil;
        NSNumber* view = images[source.unsignedIntegerValue][@"bufferView"];
        if (NSString* uri = images[source.unsignedIntegerValue][@"uri"]; view == nil && [uri isKindOfClass: [NSString class]] && ! [uri hasPrefix: @"data:"])
            return [NSData dataWithContentsOfFile: [ns (folder) stringByAppendingPathComponent: uri.stringByRemovingPercentEncoding ?: uri]];   // (a picture kept as a file beside the model)
        if (view == nil || view.unsignedIntegerValue >= views.count || bin == nullptr) return nil;
        const auto offset = (size_t) [views[view.unsignedIntegerValue][@"byteOffset"] unsignedLongLongValue];
        const auto length = (size_t) [views[view.unsignedIntegerValue][@"byteLength"] unsignedLongLongValue];
        if (offset + length > binSize) return nil;
        return [NSData dataWithBytesNoCopy: (void*) (bin + offset) length: length freeWhenDone: NO];
    }
};

/** A picture that the engine's model reader must not read from its file: its entry becomes twelve bytes that only say
    its number ("LRPIC" and seven digits, as a data: address). The reader reads a picture's whole .png into memory before
    it asks who decodes it; for a picture with a compressed copy those bytes were read, compared and thrown away, and
    stayed counted against the app (plan 9.11). GearPictures knows a picture by this number. */
void numberThePictures (NSMutableDictionary* doc, const std::function<bool (unsigned long)>& which)
{
    NSMutableArray* images = doc[@"images"];
    if (! [images isKindOfClass: [NSMutableArray class]] || ! which) return;
    for (NSUInteger n = 0; n < images.count; ++n)
    {
        if (! which ((unsigned long) n)) continue;
        NSString* tag = [NSString stringWithFormat: @"LRPIC%07lu", (unsigned long) n];
        NSString* address = [@"data:image/png;base64," stringByAppendingString: [[tag dataUsingEncoding: NSASCIIStringEncoding] base64EncodedStringWithOptions: 0]];
        NSMutableDictionary* entry = [NSMutableDictionary dictionaryWithDictionary: @{ @"uri": address, @"mimeType": @"image/png" }];
        if (NSString* name = images[n][@"name"]) entry[@"name"] = name;
        images[n] = entry;
    }
}

/*  The engine's model loader keeps a second set of texture coordinates only if the model's own material uses one.
    The export's room materials do not (a lightmap is not something glTF can say), so before the room is handed to the
    loader each of its materials is given a reference that does: its emissive picture, on set 1 (and a colour picture
    on set 0 if it had none, so that the two sets keep their order). The pictures named are never used: the room's
    meshes get the room's own material (lightTheRoom). Returns the .glb again with that change, or "" if it cannot. */
std::string withSecondCoordinates (const std::string& bytes, const std::function<bool (unsigned long)>& numbered = {})
{
    if (bytes.size() < 20 || std::memcmp (bytes.data(), "glTF", 4) != 0) return {};
    uint32_t length = 0;
    std::memcpy (&length, bytes.data() + 12, 4);
    const auto binAt = 20 + (size_t) length;
    if (binAt > bytes.size()) return {};
    NSData* json = [NSData dataWithBytes: bytes.data() + 20 length: length];
    NSMutableDictionary* doc = [NSJSONSerialization JSONObjectWithData: json options: NSJSONReadingMutableContainers error: nil];
    if (! [doc isKindOfClass: [NSMutableDictionary class]] || [doc[@"textures"] count] == 0) return {};

    for (NSMutableDictionary* material in doc[@"materials"])
    {
        // A material that glows (the downlights' lenses, the sconces, the track heads' lenses, the screen) is left as it
        // is: its meshes carry no baked light and keep the engine's own material, and the picture reference given to the
        // others below would multiply its glow by a picture that is never loaded. That is why the ceiling's recessed
        // lamps were dark until 2026-12-10.
        auto glows = false;
        if (NSArray* e = material[@"emissiveFactor"]; [e isKindOfClass: [NSArray class]])
            for (NSNumber* v in e) glows = glows || v.doubleValue > 0.0;
        if (glows && material[@"emissiveTexture"] == nil) continue;
        NSMutableDictionary* pbr = material[@"pbrMetallicRoughness"];
        if (pbr == nil) { pbr = [NSMutableDictionary dictionary]; material[@"pbrMetallicRoughness"] = pbr; }
        if (pbr[@"baseColorTexture"] == nil) pbr[@"baseColorTexture"] = @{ @"index": @0, @"texCoord": @0 };
        material[@"emissiveTexture"] = @{ @"index": @0, @"texCoord": @1 };
    }
    numberThePictures (doc, numbered);

    NSData* changed = [NSJSONSerialization dataWithJSONObject: doc options: NSJSONWritingWithoutEscapingSlashes error: nil];     // ("image\/png" is not a kind of picture the reader knows)
    if (changed == nil) return {};
    std::string text ((const char*) changed.bytes, changed.length);
    while (text.size() % 4 != 0) text += ' ';

    std::string out;
    const auto u32 = [&out] (uint32_t v) { out.append ((const char*) &v, 4); };
    const auto rest = bytes.size() - binAt;
    out.append ("glTF", 4); u32 (2); u32 ((uint32_t) (12 + 8 + text.size() + rest));
    u32 ((uint32_t) text.size()); out.append ("JSON", 4); out += text;
    out.append (bytes, binAt, rest);
    return out;
}

/** A piece of gear without the glTF material extensions that make the engine draw the screen twice. Measured on the
    trial amp (plan 9.11): KHR_materials_ior and KHR_materials_specular on two small materials (a pilot jewel, a leather
    handle) select the engine's refracting material, which keeps a blurred copy of the whole screen and stops 4x
    anti-aliasing's samples living only inside the GPU's pass: 232 MB at 2880 x 1428 for a jewel six pixels wide.
    Transmission and volume do the same by design. Returns the .glb without them and says which materials had them;
    "" if there was nothing to take out (the caller then uses the file as it is). */
std::string withoutCostlyExtensions (const std::string& bytes, std::string& said, const std::function<bool (unsigned long)>& numbered = {})
{
    if (bytes.size() < 20 || std::memcmp (bytes.data(), "glTF", 4) != 0) return {};
    uint32_t length = 0;
    std::memcpy (&length, bytes.data() + 12, 4);
    const auto binAt = 20 + (size_t) length;
    if (binAt > bytes.size()) return {};
    NSMutableDictionary* doc = [NSJSONSerialization JSONObjectWithData: [NSData dataWithBytes: bytes.data() + 20 length: length] options: NSJSONReadingMutableContainers error: nil];
    if (! [doc isKindOfClass: [NSMutableDictionary class]]) return {};

    NSArray* costly = @[ @"KHR_materials_ior", @"KHR_materials_specular", @"KHR_materials_transmission", @"KHR_materials_volume" ];
    int taken = 0;
    for (NSMutableDictionary* material in doc[@"materials"])
    {
        NSMutableDictionary* extensions = material[@"extensions"];
        if (! [extensions isKindOfClass: [NSMutableDictionary class]]) continue;
        auto had = false;
        for (NSString* name in costly) if (extensions[name] != nil) { [extensions removeObjectForKey: name]; had = true; }
        if (had) { said += (taken++ ? ", " : "") + std::string (str (material[@"name"] ?: @"(unnamed)").c_str()); }
        if (extensions.count == 0) [material removeObjectForKey: @"extensions"];
    }
    auto anyNumbered = false;
    numberThePictures (doc, [&] (unsigned long n) { const auto yes = numbered && numbered (n); anyNumbered = anyNumbered || yes; return yes; });
    if (taken == 0 && ! anyNumbered) return {};
    for (NSString* key in @[ @"extensionsUsed", @"extensionsRequired" ])
        if (NSArray* used = doc[key]) doc[key] = [used filteredArrayUsingPredicate: [NSPredicate predicateWithBlock: ^BOOL (id name, NSDictionary*) { return ! [costly containsObject: name]; }]];

    NSData* changed = [NSJSONSerialization dataWithJSONObject: doc options: NSJSONWritingWithoutEscapingSlashes error: nil];     // ("image\/png" is not a kind of picture the reader knows)
    if (changed == nil) return {};
    std::string text ((const char*) changed.bytes, changed.length);
    while (text.size() % 4 != 0) text += ' ';
    std::string out;
    const auto u32 = [&out] (uint32_t v) { out.append ((const char*) &v, 4); };
    const auto rest = bytes.size() - binAt;
    out.append ("glTF", 4); u32 (2); u32 ((uint32_t) (12 + 8 + text.size() + rest));
    u32 ((uint32_t) text.size()); out.append ("JSON", 4); out += text;
    out.append (bytes, binAt, rest);
    return out;
}

/** Linear RGB of a lamp's colour temperature, brightest channel 1 (a fit good enough for 2000 to 6500 K). */
float3 kelvin (double k)
{
    const double t = k / 100.0;
    const double r = t <= 66.0 ? 255.0 : 329.698727446 * std::pow (t - 60.0, -0.1332047592);
    const double g = t <= 66.0 ? 99.4708025861 * std::log (t) - 161.1195681661 : 288.1221695283 * std::pow (t - 60.0, -0.0755148492);
    const double b = t >= 66.0 ? 255.0 : (t <= 19.0 ? 0.0 : 138.5177312231 * std::log (t - 10.0) - 305.0447927307);
    const auto lin = [] (double v) { v = std::clamp (v / 255.0, 0.0, 1.0); return (float) std::pow (v, 2.2); };
    return { lin (r), lin (g), lin (b) };
}

bool writePng (const std::string& file, const uint8_t* rgba, int w, int h, bool flip)
{
    std::vector<uint8_t> rows ((size_t) w * (size_t) h * 4);
    for (int y = 0; y < h; ++y)
        std::memcpy (rows.data() + (size_t) y * (size_t) w * 4, rgba + (size_t) (flip ? h - 1 - y : y) * (size_t) w * 4, (size_t) w * 4);

    bool ok = false;
    CGColorSpaceRef space = CGColorSpaceCreateWithName (kCGColorSpaceSRGB);
    CGDataProviderRef provider = CGDataProviderCreateWithData (nullptr, rows.data(), rows.size(), nullptr);
    CGImageRef image = CGImageCreate ((size_t) w, (size_t) h, 8, 32, (size_t) w * 4, space,
                                      (CGBitmapInfo) ((uint32_t) kCGBitmapByteOrderDefault | (uint32_t) kCGImageAlphaNoneSkipLast),
                                      provider, nullptr, false, kCGRenderingIntentDefault);
    NSURL* url = [NSURL fileURLWithPath: ns (file)];
    if (CGImageDestinationRef dest = CGImageDestinationCreateWithURL ((__bridge CFURLRef) url, (__bridge CFStringRef) UTTypePNG.identifier, 1, nullptr))
    {
        CGImageDestinationAddImage (dest, image, nullptr);
        ok = CGImageDestinationFinalize (dest);
        CFRelease (dest);
    }
    CGImageRelease (image); CGDataProviderRelease (provider); CGColorSpaceRelease (space);
    return ok;
}

struct Control
{
    utils::Entity entity;
    mat4f rest;
    float3 axis { 0, 1, 0 };
    float from = -150.0f, to = 150.0f;      // degrees at 0 and at 1; or metres along the axis if `slides`
    bool slides = false;
};
} // namespace

//======================================================================================================================
struct Live::Impl
{
    Options options;
    LiveRoomMetalView* view = nil;
    CAMetalLayer* layer = nil;

    std::thread thread;
    mutable std::mutex lock;                // guards `wish`, `shown`, `published`; held only to copy
    std::condition_variable wake;

    struct Wish
    {
        bool quit = false, dirty = true;
        int width = 0, height = 0;
        std::optional<Pose> cut;
        std::optional<std::pair<Pose, double>> move;
        std::vector<std::pair<std::string, float>> controls;
        std::vector<std::string> shots;
        int tier = 0;
        std::optional<path::SafeArea> safe;
        std::optional<Live::CloseUpLight> closeUpLight;
        std::optional<std::vector<Box>> keepOut;
        std::string strip;                  // (tests: a folder for every frame around the end of the next move)
        bool cheapMoves = false;            // (plan 9.3: with players' sound running, a move is drawn at tier 1 and only its last still at the full tier)
        bool resetStats = false;
    } wish;
    float arrive = 1.0f, arriveShown = -1.0f;   // how far the full tier's extras have faded in after a cheap move (0..1), and what was last set

    Pose shown;                             // where the camera was in the last frame
    LiveStats published;
    std::atomic<bool> movingNow { false };
    std::atomic<int> shotsDone { 0 };

    // ---- the render thread's own, from here down ----
    Engine* engine = nullptr;
    Renderer* renderer = nullptr;
    SwapChain* swapChain = nullptr;
    Scene* scene = nullptr;
    View* sceneView = nullptr;
    Camera* camera = nullptr;
    utils::Entity cameraEntity;
    ColorGrading* grading = nullptr;
    IndirectLight* indirect = nullptr;
    Skybox* skybox = nullptr;
    Texture* environment = nullptr;
    Texture* reflections = nullptr;
    Texture* irradiance = nullptr;
    utils::NameComponentManager* names = nullptr;
    gltfio::MaterialProvider* materials = nullptr;
    gltfio::AssetLoader* loader = nullptr;
    gltfio::ResourceLoader* resources = nullptr;
    gltfio::TextureProvider* stb = nullptr;
    gltfio::TextureProvider* ktx = nullptr;
    gltfio::ResourceLoader* shapesOnly = nullptr;       // for the room: its shapes, not its pictures (those go to its own material)
    Material* roomMaterial = nullptr;
    std::vector<MaterialInstance*> roomInstances;
    std::vector<Texture*> ownTextures;
    std::map<std::string, Texture*> lightmaps;
    Texture* white = nullptr;
    Texture* flat = nullptr;
    float lightmapScale = 1.0f;
    double lastFloatMean = 0.0;
    int readyLightPictures = 0, decodedLightPictures = 0;
    int msaa = 4;
    float fullScale = 1.0f;
    bool softShadows = false, occlusion = true;
    bool readable = true;
    // The memory cuts of plan 9.6 (2026-12-10). Each can be left out by name in LIVEROOM_STAGE_LIVE_KEEP (words separated
    // by spaces), so that a test can measure what each one gives: "staging cube".
    bool cutStaging = true, cutCube = true;
    int loadingTicks = 0;
    int moveFrame = 0;                      // frames drawn in the move now running
    bool skippedSince = false;              // the engine said "skip" since the last frame drawn
    double wokeLateMs = 0.0;                // how late the render thread woke for this tick
    bool warmUpWanted = false;              // live.json `warmUp`; a test may switch it on with LIVEROOM_STAGE_LIVE_WARM=1
    bool depthOfField = true;               // live.json `depthOfField`; a test may switch it off with LIVEROOM_STAGE_LIVE_DOF=0
    long long textureBytes = 0;
    int compressedPictures = 0;
    std::vector<gltfio::FilamentAsset*> assets;
    std::vector<utils::Entity> lights;
    struct ShadowedSpot { utils::Entity light; double3 lands; int mapSize; };
    std::vector<ShadowedSpot> shadowedSpots;
    int shadowMapFar = 1024, shadowNear = 2;
    std::map<std::string, Control> controls;
    BlenderFilmic filmic;

    int width = 0, height = 0, tier = -1;
    Pose pose, moveFrom, moveTo, moveEnd;           // moveTo: the end with its lens already fitted; moveEnd: the view as given
    path::Route moveRoute;
    path::SafeArea safe;
    std::vector<Box> gearBoxes, extraBoxes;         // as modelled; keepOut() grows them
    Box roomInside;                                 // where the camera may be: the walls and ceiling moved in
    double keepOutMargin = 0.3;                     // metres the camera stays from gear, the kit and the walls (plan 9.4)
    path::Fit fitted;                               // the lens of the frame being drawn
    Live::CloseUpLight closeUp;                     // lights.json `closeUp`, live.json `closeUpLight`, or a test's
    std::array<utils::Entity, 5> closeUpLamps;       // the middle and the four corners of the soft box
    double dofNearest = 1.0;                        // no depth of field for a view focused nearer than this (a close-up is to work in)
    Clock::time_point moveStart;
    double moveSeconds = 0.0;
    bool inMove = false;
    double exposureStops = 0.0;
    float spotScale = 1.0f;
    int shadowMap = 1024;
    LiveStats stats;
    std::vector<double> frameMs, gpuMs, intervalMs;
    uint32_t lastGpuFrame = 0;
    Clock::time_point started, lastFrameEnd;
    bool hadFrame = false;

    //==================================================================================================================
    void note (const std::string& s)   { stats.notes.push_back (s); }

    void publish()
    {
        const auto sorted = [] (std::vector<double> v) { std::sort (v.begin(), v.end()); return v; };
        const auto at = [] (const std::vector<double>& v, double q) { return v.empty() ? 0.0 : v[std::min (v.size() - 1, (size_t) (q * (double) v.size()))]; };
        const auto f = sorted (frameMs), g = sorted (gpuMs), i = sorted (intervalMs);
        stats.medianFrameMs = at (f, 0.5);  stats.p95FrameMs = at (f, 0.95);  stats.worstFrameMs = f.empty() ? 0.0 : f.back();
        stats.medianGpuMs = at (g, 0.5);    stats.p95GpuMs = at (g, 0.95);    stats.worstGpuMs = g.empty() ? 0.0 : g.back();
        stats.medianIntervalMs = at (i, 0.5);  stats.worstIntervalMs = i.empty() ? 0.0 : i.back();
        stats.framesSinceReset = (long long) frameMs.size();
        stats.width = width; stats.height = height; stats.tier = tier; stats.moving = inMove;
        stats.lensMm = fitted.lensMm; stats.rigWhole = fitted.whole;
        stats.routeTurnDeg = moveRoute.turnDeg; stats.routeLiftDeg = moveRoute.liftDeg; stats.routeBackOff = moveRoute.backOff;
        stats.routeMetres = moveRoute.length; stats.routeClear = moveRoute.clear; stats.routeBlocked = moveRoute.blocked;

        thread_basic_info_data_t info;
        mach_msg_type_number_t count = THREAD_BASIC_INFO_COUNT;
        const auto self = mach_thread_self();
        if (thread_info (self, THREAD_BASIC_INFO, (thread_info_t) &info, &count) == KERN_SUCCESS)
            stats.renderThreadCpuSeconds = (double) info.user_time.seconds + (double) info.user_time.microseconds * 1.0e-6
                                         + (double) info.system_time.seconds + (double) info.system_time.microseconds * 1.0e-6;
        mach_port_deallocate (mach_task_self(), self);

        const std::lock_guard<std::mutex> guard (lock);
        published = stats;
        shown = pose;
    }

    //==================================================================================================================
    bool start()
    {
        started = Clock::now();

        if (const char* keep = std::getenv ("LIVEROOM_STAGE_LIVE_KEEP"))
        {
            const std::string words = std::string (" ") + keep + " ";
            const auto kept = [&words] (const char* w) { return words.find (std::string (" ") + w + " ") != std::string::npos; };
            cutStaging = ! kept ("staging"); cutCube = ! kept ("cube");
            note (std::string ("memory cuts left out by the test: ") + keep);
        }
        Engine::Config config;
        config.jobSystemThreadCount = 2;                        // (9.3: the engine's workers are limited to two)
        engine = Engine::Builder().backend (Engine::Backend::METAL).config (&config).build();
        if (engine == nullptr) { stats.error = "the 3D engine would not start"; return false; }

        // Readable (frames can be copied back for a test's picture) unless LIVEROOM_STAGE_LIVE_SHOTS=0. Outside tests
        // nothing reads a frame back; what the flag costs is measured in plan 9.11.
        if (const char* off = std::getenv ("LIVEROOM_STAGE_LIVE_SHOTS"); off != nullptr && off[0] == '0' && layer != nil) readable = false;
        stats.readable = readable;
        swapChain = layer != nil ? engine->createSwapChain ((__bridge void*) layer, readable ? SwapChain::CONFIG_READABLE : 0)
                                 : engine->createSwapChain ((uint32_t) width, (uint32_t) height, SwapChain::CONFIG_READABLE);
        renderer = engine->createRenderer();
        scene = engine->createScene();
        sceneView = engine->createView();
        cameraEntity = utils::EntityManager::get().create();
        camera = engine->createCamera (cameraEntity);
        camera->setExposure (1.0f);                             // the models' light is in the renders' own units (see lights())
        sceneView->setScene (scene);
        sceneView->setCamera (camera);

        Renderer::ClearOptions clear;
        clear.clearColor = { 0.0f, 0.0f, 0.0f, 1.0f };
        clear.clear = true;
        renderer->setClearOptions (clear);

        // (a test may name its own list of models and settings in place of the folder's live.json: LIVEROOM_STAGE_LIVE_MANIFEST=<file>)
        const char* ownManifest = std::getenv ("LIVEROOM_STAGE_LIVE_MANIFEST");
        NSDictionary* manifest = jsonOf (readFile (ownManifest != nullptr ? std::string (ownManifest) : options.folder + "/live.json"));
        if (! [manifest isKindOfClass: [NSDictionary class]]) { manifest = @{}; note ("no live.json: every .glb in the folder, lights from the study"); }
        // LIVEROOM_STAGE_LIVE_SET="msaa=0 shadowMap=512": numbers put over live.json's, for a test that measures what a setting costs
        if (const char* set = std::getenv ("LIVEROOM_STAGE_LIVE_SET"))
        {
            NSMutableDictionary* changed = [manifest mutableCopy];
            for (NSString* pair in [[NSString stringWithUTF8String: set] componentsSeparatedByString: @" "])
                if (NSArray* kv = [pair componentsSeparatedByString: @"="]; kv.count == 2) changed[kv[0]] = @([kv[1] doubleValue]);
            manifest = changed;
            note (std::string ("live.json's settings changed by the test: ") + set);
        }

        // the look the room's Cycles pictures are shown with comes with the export (lights.json's "look"); live.json may trim it
        NSDictionary* exported = jsonOf (readFile (options.folder + "/lights.json"));
        NSDictionary* shownWith = [exported isKindOfClass: [NSDictionary class]] && [exported[@"look"] isKindOfClass: [NSDictionary class]] ? exported[@"look"] : @{};
        exposureStops = manifest[@"exposure"] != nil ? [manifest[@"exposure"] doubleValue] : shownWith[@"exposureStops"] != nil ? [shownWith[@"exposureStops"] doubleValue] : -1.0;
        spotScale = manifest[@"spotScale"] != nil ? [manifest[@"spotScale"] floatValue] : 1.0f;
        // 1024 for every spot. Measured (plan 9.11): ten maps at 2048 are 49 MB more than ten at 1024 and the amp's shadow looks
        // the same; two at 2048 with eight at 1024 cost as much as ten at 2048, because the engine keeps every map at the
        // size of the largest. So sharpenShadowsFor below gains nothing with this engine and does nothing by default.
        shadowMap = manifest[@"shadowMap"] != nil ? [manifest[@"shadowMap"] intValue] : 1024;
        shadowMapFar = manifest[@"shadowMapFar"] != nil ? [manifest[@"shadowMapFar"] intValue] : std::min (1024, shadowMap);
        shadowNear = manifest[@"shadowNear"] != nil ? [manifest[@"shadowNear"] intValue] : 2;
        lightmapScale = manifest[@"lightmapScale"] != nil ? [manifest[@"lightmapScale"] floatValue]
                      : [exported isKindOfClass: [NSDictionary class]] && exported[@"lightmapScale"] != nil ? [exported[@"lightmapScale"] floatValue] : 1.0f;
        msaa = manifest[@"msaa"] != nil ? [manifest[@"msaa"] intValue] : 4;                     // 4, or 0 for none
        fullScale = manifest[@"renderScale"] != nil ? [manifest[@"renderScale"] floatValue] : 1.0f;   // of the view's pixels, at tier 0
        softShadows = [manifest[@"softShadows"] boolValue];
        occlusion = manifest[@"occlusion"] != nil ? (bool) [manifest[@"occlusion"] boolValue] : true;
        depthOfField = manifest[@"depthOfField"] != nil ? (bool) [manifest[@"depthOfField"] boolValue] : true;
        // The warm-up is off unless asked for (live.json `warmUp`, LIVEROOM_STAGE_LIVE_WARM=1): it left 150 to 180 MB
        // behind in the app (plan 9.11), which the 600 MB limit has no room for.
        warmUpWanted = manifest[@"warmUp"] != nil ? (bool) [manifest[@"warmUp"] boolValue] : false;
        if (const char* set = std::getenv ("LIVEROOM_STAGE_LIVE_WARM")) warmUpWanted = set[0] == '1';
        if (const char* off = std::getenv ("LIVEROOM_STAGE_LIVE_DOF"); off != nullptr && off[0] == '0') depthOfField = false;

        look (manifest);
        models (manifest);
        if (NSDictionary* study = jsonOf (readFile (options.studyFile)); [study isKindOfClass: [NSDictionary class]] && [study[@"room"] isKindOfClass: [NSDictionary class]])
        {
            // where the camera may be: inside the walls by the margin, off the floor, and under the track lights
            const auto w = [study[@"room"][@"width"] doubleValue], d = [study[@"room"][@"depth"] doubleValue], h = [study[@"room"][@"height"] doubleValue];
            if (w > 1.0 && d > 1.0 && h > 1.0) roomInside = { -w * 0.5 + keepOutMargin, keepOutMargin, 0.15, w * 0.5 - keepOutMargin, d - keepOutMargin, std::min (h - keepOutMargin, 2.9) };
        }
        light (manifest);
        surroundings (manifest);
        parts (manifest);
        return true;
    }

    //==================================================================================================================
    void look (NSDictionary* manifest)
    {
        NSString* folder = manifest[@"filmicFolder"] != nil ? manifest[@"filmicFolder"]
                                                            : @"/Applications/Blender.app/Contents/Resources/3.6/datafiles/colormanagement/filmic";
        NSString* table = manifest[@"filmicLook"] != nil ? manifest[@"filmicLook"] : @"filmic_to_0-85_1-011.spi1d";   // Medium High Contrast
        ColorGrading::Builder builder;
        builder.quality (ColorGrading::QualityLevel::ULTRA).exposure ((float) exposureStops);
        if (filmic.load (str (folder).c_str(), str (table).c_str()))
        {
            builder.toneMapper (&filmic);
            note ("tone curve: Blender's Filmic, " + std::string (str (table).c_str()));
        }
        else
        {
            static const ACESLegacyToneMapper fallback;
            builder.toneMapper (&fallback);
            note ("tone curve: the engine's own (Blender's Filmic tables were not found)");
        }
        grading = builder.build (*engine);
        sceneView->setColorGrading (grading);
        filmic.forget();                        // (the tables are in the engine's own now: 3 MB)
    }

    //==================================================================================================================
    /*  Pictures the engine's own loader does not handle for us: the room's maps (so that they can go to the room's own
        material) and the float pictures (the lightmaps, the surroundings). Each is decoded by ImageIO into one buffer
        which is handed to the engine and freed when it has been sent to the GPU: no second copy is kept (9.6's rule). */
    Texture* pictureTexture (NSData* encoded, bool colour, bool ours = true)
    {
        if (encoded == nil) return nullptr;
        CGImageSourceRef source = CGImageSourceCreateWithData ((__bridge CFDataRef) encoded, nullptr);
        if (source == nullptr) return nullptr;
        CGImageRef image = CGImageSourceCreateImageAtIndex (source, 0, nullptr);
        CFRelease (source);
        if (image == nullptr) return nullptr;

        const auto w = CGImageGetWidth (image), h = CGImageGetHeight (image);
        auto* pixels = (uint8_t*) std::calloc (w * h, 4);
        CGColorSpaceRef space = CGColorSpaceCreateDeviceRGB();          // (no colour conversion: the maps' own numbers)
        CGContextRef ctx = CGBitmapContextCreate (pixels, w, h, 8, w * 4, space, (CGBitmapInfo) ((uint32_t) kCGBitmapByteOrderDefault | (uint32_t) kCGImageAlphaNoneSkipLast));
        CGColorSpaceRelease (space);
        if (ctx == nullptr) { std::free (pixels); CGImageRelease (image); return nullptr; }
        CGContextSetBlendMode (ctx, kCGBlendModeCopy);
        CGContextDrawImage (ctx, CGRectMake (0, 0, (CGFloat) w, (CGFloat) h), image);
        CGContextRelease (ctx);
        CGImageRelease (image);

        auto* texture = Texture::Builder().width ((uint32_t) w).height ((uint32_t) h).levels (0xff)
                            .format (colour ? Texture::InternalFormat::SRGB8_A8 : Texture::InternalFormat::RGBA8)
                            .sampler (Texture::Sampler::SAMPLER_2D).usage (Texture::Usage::DEFAULT | Texture::Usage::GEN_MIPMAPPABLE).build (*engine);
        texture->setImage (*engine, 0, Texture::PixelBufferDescriptor (pixels, w * h * 4, Texture::Format::RGBA, Texture::Type::UBYTE,
                                                                       [] (void* buffer, size_t, void*) { std::free (buffer); }));
        texture->generateMipmaps (*engine);
        if (ours) ownTextures.push_back (texture);
        textureBytes += (long long) (w * h * 4 * 4 / 3);
        ++stats.textures;
        return texture;
    }

    /** A picture already compressed for the GPU (ASTC 4x4 or 8x8 in a KTX 1 file, every size of it inside): each size is sent as
        it is, never opened out to 4 bytes a pixel. A sixteenth of the bytes of pictureTexture() on the way in (nothing is
        decoded) and a quarter once there. Returns nullptr for anything it does not know, and the caller decodes the PNG. */
    Texture* compressedTexture (NSData* file, bool colour, bool ours = true)
    {
        static const uint8_t magic[12] = { 0xAB, 'K', 'T', 'X', ' ', '1', '1', 0xBB, '\r', '\n', 0x1A, '\n' };
        if (file == nil || file.length < 68 || std::memcmp (file.bytes, magic, 12) != 0) return nullptr;
        uint32_t head[13];
        std::memcpy (head, (const uint8_t*) file.bytes + 12, sizeof (head));
        const uint32_t glFormat = head[4], w = head[6], h = head[7], faces = head[10], levels = head[11], keyBytes = head[12];
        const uint32_t block = glFormat == 0x93B0 ? 4u : glFormat == 0x93B7 ? 8u : 0u;        // (RGBA ASTC 4x4, or 8x8)
        if (head[0] != 0x04030201 || block == 0 || faces != 1 || levels == 0 || w == 0 || h == 0) return nullptr;

        const auto format = block == 8 ? (colour ? Texture::InternalFormat::SRGB8_ALPHA8_ASTC_8x8 : Texture::InternalFormat::RGBA_ASTC_8x8)
                                       : (colour ? Texture::InternalFormat::SRGB8_ALPHA8_ASTC_4x4 : Texture::InternalFormat::RGBA_ASTC_4x4);
        const auto kind = block == 8 ? (colour ? backend::CompressedPixelDataType::SRGB8_ALPHA8_ASTC_8x8 : backend::CompressedPixelDataType::RGBA_ASTC_8x8)
                                     : (colour ? backend::CompressedPixelDataType::SRGB8_ALPHA8_ASTC_4x4 : backend::CompressedPixelDataType::RGBA_ASTC_4x4);
        if (! Texture::isTextureFormatSupported (*engine, format)) return nullptr;

        auto* texture = Texture::Builder().width (w).height (h).levels ((uint8_t) levels).format (format)
                            .sampler (Texture::Sampler::SAMPLER_2D).build (*engine);
        size_t at = 64 + keyBytes, total = 0;
        for (uint32_t level = 0; level < levels; ++level)
        {
            uint32_t size = 0;
            if (at + 4 > file.length) break;
            std::memcpy (&size, (const uint8_t*) file.bytes + at, 4);
            at += 4;
            const auto lw = std::max (1u, w >> level), lh = std::max (1u, h >> level);
            if (size != ((lw + block - 1) / block) * ((lh + block - 1) / block) * 16 || at + size > file.length) break;
            // the file stays mapped until the engine has sent this size to the GPU (the descriptor holds it)
            texture->setImage (*engine, level, Texture::PixelBufferDescriptor ((const uint8_t*) file.bytes + at, size, kind, size,
                                   [] (void*, size_t, void* held) { CFRelease ((CFTypeRef) held); }, (void*) CFBridgingRetain (file)));
            at += (size + 3) & ~3u;
            total += size;
            if (level + 1 == levels) { if (ours) ownTextures.push_back (texture); textureBytes += (long long) total; ++stats.textures; ++compressedPictures; return texture; }
        }
        engine->destroy (texture);      // (a file cut short)
        return nullptr;
    }

    /** The gear's pictures, for the engine's glTF reader: the compressed copy where there is one, else the PNG decoded
        here. One texture for each picture (the reader asks once per picture and colour kind), made at once; the reader's
        asset owns it. Before a model is read, `expect` is told where its pictures lie in the file. */
    struct GearPictures : gltfio::TextureProvider
    {
        Impl& owner;
        std::vector<NSData*> known;         // the compressed copy of each of the model's pictures, by its number; nil where there is none
        std::deque<Texture*> ready;
        size_t pushed = 0, popped = 0;
        int readCompressed = 0, decoded = 0;

        explicit GearPictures (Impl& o) : owner (o) {}

        /** Before a model is read: which of its pictures have a compressed copy. Those are numbered in the model given to
            the reader (numberThePictures), so the reader hands us twelve bytes and never opens the .png. */
        void expect (const Glb& glb)
        {
            known.clear();
            NSArray* images = glb.doc[@"images"];
            for (NSUInteger n = 0; n < images.count; ++n)
                known.push_back (glb.compressedCopy (images[n], (unsigned long) n));
        }
        bool has (unsigned long n) const    { return n < known.size() && known[n] != nil; }

        Texture* pushTexture (const uint8_t* data, size_t byteCount, const char*, TextureFlags flags) override
        {
            const bool colour = any (flags & TextureFlags::sRGB);
            Texture* made = nullptr;
            auto numbered = false;
            if (byteCount == 12 && std::memcmp (data, "LRPIC", 5) == 0)
            {
                numbered = true;
                const auto n = (size_t) std::strtoul (std::string ((const char*) data + 5, 7).c_str(), nullptr, 10);
                if (n < known.size() && known[n] != nil && (made = owner.compressedTexture (known[n], colour, false)) != nullptr) ++readCompressed;
            }
            if (made == nullptr && ! numbered)
            {
                made = owner.pictureTexture ([NSData dataWithBytesNoCopy: (void*) data length: byteCount freeWhenDone: NO], colour, false);
                if (made != nullptr) ++decoded;
            }
            if (made != nullptr) { ++pushed; ready.push_back (made); }
            return made;
        }
        Texture* popTexture() override              { if (ready.empty()) return nullptr; auto* t = ready.front(); ready.pop_front(); ++popped; return t; }
        void updateQueue() override                 {}
        const char* getPushMessage() const override { return nullptr; }
        const char* getPopMessage() const override  { return nullptr; }
        void waitForCompletion() override           {}
        void cancelDecoding() override              {}
        size_t getPushedCount() const override      { return pushed; }
        size_t getPoppedCount() const override      { return popped; }
        size_t getDecodedCount() const override     { return pushed; }
    };
    std::unique_ptr<GearPictures> gearPictures;

    Texture* solid (uint8_t r, uint8_t g, uint8_t b)
    {
        auto* pixel = (uint8_t*) std::malloc (4);
        pixel[0] = r; pixel[1] = g; pixel[2] = b; pixel[3] = 255;
        auto* texture = Texture::Builder().width (1).height (1).levels (1).format (Texture::InternalFormat::RGBA8).sampler (Texture::Sampler::SAMPLER_2D).build (*engine);
        texture->setImage (*engine, 0, Texture::PixelBufferDescriptor (pixel, 4, Texture::Format::RGBA, Texture::Type::UBYTE, [] (void* buffer, size_t, void*) { std::free (buffer); }));
        ownTextures.push_back (texture);
        return texture;
    }

    /** An .exr (or .hdr) as a texture of small floats (4 bytes a pixel). `mirror` flips it left to right. */
    /** The same picture already as the GPU keeps it (compressed/<name>.ktx, written by Tests/stage_live_compress.m
        --lights): the file is mapped and sent as it is, nothing decoded and nothing on the heap. */
    Texture* readyFloatTexture (const std::string& file, bool mips, int* widthOut, int* heightOut)
    {
        NSString* path = ns (file);
        NSString* copy = [[[path.stringByDeletingLastPathComponent stringByAppendingPathComponent: @"compressed"]
                              stringByAppendingPathComponent: path.lastPathComponent.stringByDeletingPathExtension] stringByAppendingPathExtension: @"ktx"];
        NSData* mapped = [NSData dataWithContentsOfFile: copy options: NSDataReadingMappedAlways error: nil];
        static const uint8_t magic[12] = { 0xAB, 'K', 'T', 'X', ' ', '1', '1', 0xBB, '\r', '\n', 0x1A, '\n' };
        if (mapped == nil || mapped.length < 68 || std::memcmp (mapped.bytes, magic, 12) != 0) return nullptr;
        uint32_t head[13];
        std::memcpy (head, (const uint8_t*) mapped.bytes + 12, sizeof (head));
        const uint32_t w = head[6], h = head[7], levels = head[11];
        if (head[0] != 0x04030201 || head[1] != 0x8C3B || head[4] != 0x8C3A || head[10] != 1 || levels == 0 || w == 0 || h == 0) return nullptr;

        const auto wanted = mips ? levels : 1u;
        // (the surroundings' filter makes the smaller sizes again itself, and the engine refuses unless the picture allows it)
        auto* texture = Texture::Builder().width (w).height (h).levels ((uint8_t) wanted).format (Texture::InternalFormat::R11F_G11F_B10F)
                            .sampler (Texture::Sampler::SAMPLER_2D).usage (Texture::Usage::DEFAULT | Texture::Usage::GEN_MIPMAPPABLE).build (*engine);
        size_t at = 64 + head[12];
        for (uint32_t level = 0; level < levels; ++level)
        {
            uint32_t size = 0;
            if (at + 4 > mapped.length) break;
            std::memcpy (&size, (const uint8_t*) mapped.bytes + at, 4);
            at += 4;
            const auto lw = std::max (1u, w >> level), lh = std::max (1u, h >> level);
            if (size != lw * lh * 4 || at + size > mapped.length) break;
            if (level < wanted)
                texture->setImage (*engine, level, Texture::PixelBufferDescriptor ((const uint8_t*) mapped.bytes + at, size, Texture::Format::RGB, Texture::Type::UINT_10F_11F_11F_REV,
                                       [] (void*, size_t, void* held) { CFRelease ((CFTypeRef) held); }, (void*) CFBridgingRetain (mapped)));
            if (level + 1 == levels)
            {
                // the smallest size is one pixel: the whole picture's mean (its green, as the decoded path notes)
                uint32_t one = 0;
                std::memcpy (&one, (const uint8_t*) mapped.bytes + at, 4);
                const auto g = (one >> 11) & 0x7ffu;
                lastFloatMean = (g >> 6) == 0 ? (double) (g & 63u) / 64.0 / 16384.0 : std::ldexp (1.0 + (double) (g & 63u) / 64.0, (int) (g >> 6) - 15);
                textureBytes += (long long) ((size_t) w * h * 4 * (mips ? 4 : 3) / 3);
                ++stats.textures; ++readyLightPictures;
                if (widthOut != nullptr)  *widthOut = (int) w;
                if (heightOut != nullptr) *heightOut = (int) h;
                return texture;
            }
            at += size;
        }
        engine->destroy (texture);
        return nullptr;
    }

    Texture* floatTexture (const std::string& file, bool mips, bool mirror, int* widthOut = nullptr, int* heightOut = nullptr)
    {
        if (! mirror)
            if (auto* ready = readyFloatTexture (file, mips, widthOut, heightOut)) return ready;
        ++decodedLightPictures;
        NSURL* url = [NSURL fileURLWithPath: ns (file)];
        CGImageSourceRef source = CGImageSourceCreateWithURL ((__bridge CFURLRef) url, nullptr);
        if (source == nullptr) return nullptr;
        CGImageRef image = CGImageSourceCreateImageAtIndex (source, 0, nullptr);
        CFRelease (source);
        if (image == nullptr) return nullptr;

        const auto w = CGImageGetWidth (image), h = CGImageGetHeight (image);
        auto* half = (uint16_t*) std::calloc (w * h, 8);
        CGColorSpaceRef space = CGColorSpaceCreateWithName (kCGColorSpaceExtendedLinearSRGB);
        CGContextRef ctx = CGBitmapContextCreate (half, w, h, 16, w * 8, space,
                                                  (CGBitmapInfo) ((uint32_t) kCGBitmapFloatComponents | (uint32_t) kCGBitmapByteOrder16Little | (uint32_t) kCGImageAlphaNoneSkipLast));
        CGColorSpaceRelease (space);
        if (ctx == nullptr) { std::free (half); CGImageRelease (image); return nullptr; }
        CGContextSetBlendMode (ctx, kCGBlendModeCopy);
        CGContextDrawImage (ctx, CGRectMake (0, 0, (CGFloat) w, (CGFloat) h), image);
        CGContextRelease (ctx);
        CGImageRelease (image);

        // packed as the GPU keeps it: 11, 11 and 10 bits of float, no sign
        const auto pack = [] (float v, int mantissaBits) -> uint32_t
        {
            const auto scale = (float) (1 << mantissaBits);
            const uint32_t most = (30u << mantissaBits) | ((1u << mantissaBits) - 1u);
            if (! (v > 0.0f)) return 0;
            int e = 0;
            const auto m = std::frexp (v, &e);
            auto exponent = e + 14;
            if (exponent <= 0) return std::min ((uint32_t) (v * scale * 16384.0f + 0.5f), (1u << mantissaBits));
            auto mantissa = (int) ((m * 2.0f - 1.0f) * scale + 0.5f);
            if (mantissa >= (1 << mantissaBits)) { mantissa = 0; ++exponent; }
            if (exponent >= 31) return most;
            return ((uint32_t) exponent << mantissaBits) | (uint32_t) mantissa;
        };
        auto* packed = (uint32_t*) std::malloc (w * h * 4);
        double sum = 0.0;
        for (size_t y = 0; y < h; ++y)
            for (size_t x = 0; x < w; ++x)
            {
                const auto* from = (const __fp16*) (half + (y * w + (mirror ? w - 1 - x : x)) * 4);
                const float r = (float) from[0], g = (float) from[1], b = (float) from[2];
                sum += (double) g;
                packed[y * w + x] = pack (r, 6) | (pack (g, 6) << 11) | (pack (b, 5) << 22);
            }
        std::free (half);
        lastFloatMean = sum / (double) std::max<size_t> (1, w * h);

        auto builder = Texture::Builder();
        builder.width ((uint32_t) w).height ((uint32_t) h).levels (mips ? 0xff : 1).format (Texture::InternalFormat::R11F_G11F_B10F).sampler (Texture::Sampler::SAMPLER_2D);
        if (mips) builder.usage (Texture::Usage::DEFAULT | Texture::Usage::GEN_MIPMAPPABLE);
        auto* texture = builder.build (*engine);
        texture->setImage (*engine, 0, Texture::PixelBufferDescriptor (packed, w * h * 4, Texture::Format::RGB, Texture::Type::UINT_10F_11F_11F_REV,
                                                                       [] (void* buffer, size_t, void*) { std::free (buffer); }));
        if (mips) texture->generateMipmaps (*engine);
        textureBytes += (long long) (w * h * 4 * (mips ? 4 : 3) / 3);
        ++stats.textures;
        if (widthOut != nullptr)  *widthOut = (int) w;
        if (heightOut != nullptr) *heightOut = (int) h;
        return texture;
    }

    //==================================================================================================================
    /*  The room's own material (9.2): what a surface shows is its colour times the light baked for that spot (the
        lightmap, on the second set of texture coordinates), plus the live track spots with their shadows, plus what it
        reflects of the room. The baked light takes the place of the engine's own soft light, which is switched off
        for these surfaces so that it is not counted twice.

        It is built from its text when the room loads, with the engine's own material builder (about a second).
        A shipped app would carry it ready-made (Filament's matc at build time); L0 runs nothing from the download. */
    bool makeRoomMaterial()
    {
        static const char* code = R"(
            void material(inout MaterialInputs material) {
                vec2 uv = getUV0();
                vec3 n = texture(materialParams_normalMap, uv).xyz * 2.0 - 1.0;
                material.normal = normalize(mix(vec3(0.0, 0.0, 1.0), n, materialParams.factors.w));
                prepareMaterial(material);
                vec4 base = materialParams.baseColorFactor * texture(materialParams_baseColorMap, uv);
                vec4 orm = texture(materialParams_ormMap, uv);
                material.baseColor = vec4(base.rgb, 1.0);
                material.roughness = materialParams.factors.x * orm.g;
                material.metallic = materialParams.factors.y * orm.b;
                material.ambientOcclusion = 0.0;
                vec3 baked = texture(materialParams_lightMap, getUV1()).rgb * materialParams.factors.z;
                material.emissive = vec4(base.rgb * (1.0 - material.metallic) * baked, 0.0);
            }
        )";

        using Builder = filamat::MaterialBuilder;
        Builder::init();
        Builder builder;
        builder.name ("LiveRoom room")
               .shading (Builder::Shading::LIT)
               .require (VertexAttribute::UV0)
               .require (VertexAttribute::UV1)
               .flipUV (false)
               .parameter ("baseColorMap", Builder::SamplerType::SAMPLER_2D)
               .parameter ("ormMap", Builder::SamplerType::SAMPLER_2D)
               .parameter ("normalMap", Builder::SamplerType::SAMPLER_2D)
               .parameter ("lightMap", Builder::SamplerType::SAMPLER_2D)
               .parameter ("baseColorFactor", Builder::UniformType::FLOAT4)
               .parameter ("factors", Builder::UniformType::FLOAT4)        // roughness, metal, the baked light's scale, the normal map's weight
               .specularAmbientOcclusion (Builder::SpecularAmbientOcclusion::NONE)
               .material (code)
               .targetApi (Builder::TargetApi::METAL)
               .platform (Builder::Platform::DESKTOP)
               .optimization (Builder::Optimization::PERFORMANCE);
        const auto began = Clock::now();
        auto package = builder.build (engine->getJobSystem());
        const auto valid = package.isValid();
        if (valid) roomMaterial = Material::Builder().package (package.getData(), package.getSize()).build (*engine);
        Builder::shutdown();
        char line[96];
        std::snprintf (line, sizeof (line), "the room's material was built in %.0f ms", msSince (began));
        note (valid && roomMaterial != nullptr ? line : "the room's material could not be built: the room is drawn without its baked light");
        return roomMaterial != nullptr;
    }

    /** Gives the meshes that name a lightmap the room's own material, with the maps of the model's material. */
    void lightTheRoom (gltfio::FilamentAsset* asset, const Glb& glb)
    {
        if (roomMaterial == nullptr && ! makeRoomMaterial()) return;
        if (white == nullptr) { white = solid (255, 255, 255); flat = solid (128, 128, 255); }

        std::map<std::string, NSDictionary*> described;
        for (NSDictionary* m in glb.doc[@"materials"])
            if (NSString* name = m[@"name"]) described[str (name).c_str()] = m;

        TextureSampler tiled (TextureSampler::MinFilter::LINEAR_MIPMAP_LINEAR, TextureSampler::MagFilter::LINEAR, TextureSampler::WrapMode::REPEAT);
        tiled.setAnisotropy (8.0f);
        const TextureSampler plain (TextureSampler::MinFilter::LINEAR, TextureSampler::MagFilter::LINEAR, TextureSampler::WrapMode::CLAMP_TO_EDGE);

        std::map<unsigned long, Texture*> pictures;         // by the model's texture number: each is sent to the GPU once
        const auto picture = [&] (NSNumber* index, bool colour) -> Texture*
        {
            if (index == nil) return nullptr;
            const auto found = pictures.find (index.unsignedLongValue);
            if (found != pictures.end()) return found->second;
            if (auto* ready = compressedTexture (glb.compressedPicture (index), colour)) return pictures[index.unsignedLongValue] = ready;
            return pictures[index.unsignedLongValue] = pictureTexture (glb.picture (index), colour);
        };

        std::map<std::string, MaterialInstance*> made;
        auto& rm = engine->getRenderableManager();
        int lit = 0, left = 0;
        for (size_t i = 0; i < asset->getRenderableEntityCount(); ++i)
        {
            const auto entity = asset->getRenderableEntities()[i];
            const char* extras = asset->getExtras (entity);
            NSDictionary* said = jsonOf (extras != nullptr ? extras : "");
            NSString* lightmap = [said isKindOfClass: [NSDictionary class]] ? said[@"lightmap"] : nil;
            if (lightmap == nil) { ++left; continue; }

            auto found = lightmaps.find (str (lightmap).c_str());
            if (found == lightmaps.end())
            {
                auto* texture = floatTexture (options.folder + "/" + str (lightmap).c_str(), false, false);
                if (texture == nullptr) note (std::string ("missing or unreadable: ") + str (lightmap).c_str());
                else
                {
                    ownTextures.push_back (texture);
                    char line[160];
                    std::snprintf (line, sizeof (line), "%s: mean %.4f", str (lightmap).c_str(), lastFloatMean);
                    note (line);
                }
                found = lightmaps.emplace (str (lightmap).c_str(), texture).first;
            }
            if (found->second == nullptr) { ++left; continue; }

            const auto instance = rm.getInstance (entity);
            for (size_t prim = 0; prim < rm.getPrimitiveCount (instance); ++prim)
            {
                auto* was = rm.getMaterialInstanceAt (instance, prim);
                const std::string name = was != nullptr ? was->getName() : "";
                const auto about = described.find (name);
                if (about == described.end() || [about->second[@"alphaMode"] isEqual: @"BLEND"]) { ++left; continue; }

                auto& mine = made[name + "|" + str (lightmap).c_str()];
                if (mine == nullptr)
                {
                    NSDictionary* m = about->second;
                    NSDictionary* pbr = m[@"pbrMetallicRoughness"];
                    NSArray* factor = pbr[@"baseColorFactor"];
                    auto* base = picture (pbr[@"baseColorTexture"][@"index"], true);
                    auto* orm = picture (pbr[@"metallicRoughnessTexture"][@"index"], false);
                    auto* normal = picture (m[@"normalTexture"][@"index"], false);
                    mine = roomMaterial->createInstance (name.c_str());
                    mine->setParameter ("baseColorFactor", filament::math::float4 { (float) numberAt (factor, 0, 1.0), (float) numberAt (factor, 1, 1.0), (float) numberAt (factor, 2, 1.0), 1.0f });
                    mine->setParameter ("factors", filament::math::float4 { pbr[@"roughnessFactor"] != nil ? [pbr[@"roughnessFactor"] floatValue] : 1.0f,
                                                                            pbr[@"metallicFactor"] != nil ? [pbr[@"metallicFactor"] floatValue] : 1.0f,
                                                                            lightmapScale, normal != nullptr ? 1.0f : 0.0f });
                    mine->setParameter ("baseColorMap", base != nullptr ? base : white, tiled);
                    mine->setParameter ("ormMap", orm != nullptr ? orm : white, tiled);
                    mine->setParameter ("normalMap", normal != nullptr ? normal : flat, tiled);
                    mine->setParameter ("lightMap", found->second, plain);
                    roomInstances.push_back (mine);
                }
                rm.setMaterialInstanceAt (instance, prim, mine);
                ++lit;
            }
        }
        char line[160];
        std::snprintf (line, sizeof (line), "the room: %d meshes with baked light (%d materials, %d pictures, %d of them read compressed), %d left as modelled", lit, (int) made.size(), (int) pictures.size(), compressedPictures, left);
        note (line);
    }

    //==================================================================================================================
    /*  What is in the folder (the stage-artist's export, art/live_export.py): room.glb and the gear's .glb files,
        placements.json (where each piece of gear stands), and live.json if the engine is to be told otherwise
        (`models`: [{ "file", "at": [x,y,z], "yaw": degrees, "castsShadows" }]). */
    void models (NSDictionary* manifest)
    {
        names = new utils::NameComponentManager (utils::EntityManager::get());
        materials = gltfio::createUbershaderProvider (engine, UBERARCHIVE_DEFAULT_DATA, UBERARCHIVE_DEFAULT_SIZE);
        gltfio::AssetConfiguration assetConfig {};
        assetConfig.engine = engine;
        assetConfig.materials = materials;
        assetConfig.names = names;
        loader = gltfio::AssetLoader::create (assetConfig);

        const auto folder = options.folder + "/";
        gltfio::ResourceConfiguration resourceConfig {};
        resourceConfig.engine = engine;
       #pragma clang diagnostic push
       #pragma clang diagnostic ignored "-Wdeprecated-declarations"
        const auto beside = folder + "model.gltf";              // (the reader looks for a model's pictures beside this file; it need not exist)
        resourceConfig.gltfPath = beside.c_str();
       #pragma clang diagnostic pop
        resourceConfig.normalizeSkinningWeights = true;
        resources = new gltfio::ResourceLoader (resourceConfig);
        shapesOnly = new gltfio::ResourceLoader (resourceConfig);
        stb = gltfio::createStbProvider (engine);
        // (no reader for KTX2 pictures: the exports have none, ours are KTX 1 read by gearPictures, and making that reader
        // builds 13.5 MB of tables that then stay for good: measured with heap on 2026-12-10)
        gearPictures = std::make_unique<GearPictures> (*this);     // (ours in place of the reader's own decoder: 9.11's memory cuts)
        resources->addTextureProvider ("image/png", gearPictures.get());
        resources->addTextureProvider ("image/jpeg", gearPictures.get());

        struct Model { std::string file; double x = 0, y = 0, z = 0, yaw = 0; bool shadows = true, placed = false; };
        std::vector<Model> wanted;
        for (id entry in manifest[@"models"])
        {
            Model m;
            if ([entry isKindOfClass: [NSString class]]) m.file = str (entry);
            else if ([entry isKindOfClass: [NSDictionary class]])
            {
                m.file = str (entry[@"file"]);
                if (NSArray* at = entry[@"at"]) { m.x = numberAt (at, 0); m.y = numberAt (at, 1); m.z = numberAt (at, 2); m.placed = true; }
                if (entry[@"yaw"] != nil) { m.yaw = [entry[@"yaw"] doubleValue]; m.placed = true; }
                if (entry[@"castsShadows"] != nil) m.shadows = [entry[@"castsShadows"] boolValue];
            }
            if (! m.file.empty()) wanted.push_back (m);
        }
        if (wanted.empty())
        {
            NSDictionary* placements = jsonOf (readFile (folder + "placements.json"));
            NSArray* found = [[NSFileManager defaultManager] contentsOfDirectoryAtPath: ns (options.folder) error: nil];
            for (NSString* name in [found sortedArrayUsingSelector: @selector (compare:)])
                if ([name.pathExtension.lowercaseString isEqualToString: @"glb"])
                {
                    Model m;
                    m.file = str (name).c_str();
                    NSDictionary* where = [placements isKindOfClass: [NSDictionary class]] ? placements[name.stringByDeletingPathExtension] : nil;
                    if ([where isKindOfClass: [NSDictionary class]])
                    {
                        m.x = numberAt (where[@"position"], 0); m.y = numberAt (where[@"position"], 1); m.z = numberAt (where[@"position"], 2);
                        m.yaw = [where[@"yawDeg"] doubleValue];
                        m.placed = true;
                    }
                    wanted.push_back (m);
                }
        }

        auto& rm = engine->getRenderableManager();
        auto& tcm = engine->getTransformManager();
        for (const auto& m : wanted)
        {
            const auto bytes = readFile (folder + m.file);
            if (bytes.empty()) { note ("missing: " + m.file); continue; }
            const Glb glb (bytes, options.folder, m.file.size() > 4 ? m.file.substr (0, m.file.size() - 4) : m.file);
            auto baked = false;
            for (NSDictionary* node in glb.doc[@"nodes"])
                if ([node[@"extras"] isKindOfClass: [NSDictionary class]] && node[@"extras"][@"lightmap"] != nil) { baked = true; break; }

            std::string costly;
            if (! baked) gearPictures->expect (glb);
            // (the room's pictures are all read by lightTheRoom from the model as it is: the reader is to open none of them)
            const auto given = baked ? withSecondCoordinates (bytes, [] (unsigned long) { return true; })
                                     : withoutCostlyExtensions (bytes, costly, [this] (unsigned long n) { return gearPictures->has (n); });
            if (baked && given.empty()) note (m.file + ": has no pictures at all, so its baked light cannot be laid on it");
            if (! costly.empty()) note (m.file + ": refraction and specular extensions left out (they make the engine draw the screen twice): " + costly);
            const auto compressedBefore = gearPictures->readCompressed, decodedBefore = gearPictures->decoded;
            const auto& use = given.empty() ? bytes : given;
            auto* asset = loader->createAsset ((const uint8_t*) use.data(), (uint32_t) use.size());
            if (asset == nullptr) { note ("could not be read: " + m.file); continue; }
            if (! (baked ? shapesOnly : resources)->loadResources (asset)) note ("some of it could not be read: " + m.file);
            if (baked) lightTheRoom (asset, glb);
            gearPictures->known.clear();
            if (! baked) note (m.file + ": " + std::to_string (gearPictures->readCompressed - compressedBefore) + " pictures read compressed, "
                                      + std::to_string (gearPictures->decoded - decodedBefore) + " decoded from PNG");
            asset->releaseSourceData();

            if (m.placed)
            {
                const auto at = fromStudy (m.x, m.y, m.z);
                const auto root = tcm.getInstance (asset->getRoot());
                tcm.setTransform (root, mat4f::translation (float3 { (float) at.x, (float) at.y, (float) at.z })
                                          * mat4f::rotation ((float) (m.yaw * M_PI / 180.0), float3 { 0, 1, 0 }));
            }

            for (size_t i = 0; i < asset->getRenderableEntityCount(); ++i)
            {
                const auto r = rm.getInstance (asset->getRenderableEntities()[i]);
                rm.setCastShadows (r, m.shadows);
                rm.setReceiveShadows (r, true);
                rm.setScreenSpaceContactShadows (r, false);
            }
            scene->addEntities (asset->getRenderableEntities(), asset->getRenderableEntityCount());   // (the models' own lamps are left out: the lights come from lights.json)
            assets.push_back (asset);
            stats.renderables += (int) asset->getRenderableEntityCount();
            const auto tris = trianglesIn (bytes);
            stats.triangles += tris;
            const auto box = asset->getBoundingBox();       // (as exported, before any placing; said in the study's metres)
            if (! baked)
            {
                // the model's box in the room: its corners turned and moved as the model was (the study's x, y, z)
                Box placed { 1.0e9, 1.0e9, 1.0e9, -1.0e9, -1.0e9, -1.0e9 };
                const auto yaw = m.placed ? m.yaw * M_PI / 180.0 : 0.0;
                for (int corner = 0; corner < 8; ++corner)
                {
                    const double mx = (corner & 1) ? box.max.x : box.min.x, my = (corner & 2) ? box.max.y : box.min.y, mz = (corner & 4) ? box.max.z : box.min.z;
                    // (a turn about the model's up by yaw, then the place; the models have y up and -z into the room)
                    const auto wx = std::cos (yaw) * mx + std::sin (yaw) * mz + (m.placed ? fromStudy (m.x, m.y, m.z).x : 0.0);
                    const auto wz = -std::sin (yaw) * mx + std::cos (yaw) * mz + (m.placed ? fromStudy (m.x, m.y, m.z).z : 0.0);
                    const auto wy = my + (m.placed ? fromStudy (m.x, m.y, m.z).y : 0.0);
                    placed.x0 = std::min (placed.x0, wx); placed.x1 = std::max (placed.x1, wx);
                    placed.y0 = std::min (placed.y0, -wz); placed.y1 = std::max (placed.y1, -wz);
                    placed.z0 = std::min (placed.z0, wy); placed.z1 = std::max (placed.z1, wy);
                }
                stats.placed.push_back ({ m.file, placed });
                if (m.file.rfind ("leads", 0) != 0) gearBoxes.push_back (placed);     // (leads lie on the floor from place to place: nothing to fly round)
            }
            char line[320];
            std::snprintf (line, sizeof (line), "%s: %lld triangles, %d objects, %.1f MB%s, x %.2f..%.2f y %.2f..%.2f z %.2f..%.2f", m.file.c_str(), tris,
                           (int) asset->getRenderableEntityCount(), (double) bytes.size() / 1.0e6, m.placed ? ", placed" : "",
                           (double) box.min.x, (double) box.max.x, (double) -box.max.z, (double) -box.min.z, (double) box.min.y, (double) box.max.y);
            note (line);
        }
        if (assets.empty()) note ("nothing to draw: no .glb in " + options.folder);
    }

    //==================================================================================================================
    /*  The lights that stay live (9.2): the track spots, with shadows. Everything else is in the room's baked light.
        lights.json (the export's): { "lights": [{ "position", "direction", "colourLinear", "watts" (Blender's),
        "coneDeg", "blend", "castsShadow" }] }. Without it, the study's track fixtures at their plain watts.

        Units: the camera's exposure is 1, so a surface's value is its light in the renders' own units. A Blender spot of
        P watts gives P / (4 pi) per steradian in those units: Cycles draws a matt surface of colour c at distance d as
        c P / (4 pi^2 d^2), and the engine draws it as c / pi times the intensity over d^2. (The first version divided by
        pi twice and the spots came out pi times too dim: seen beside the Cycles home view, plan 9.11.) `spotScale` in
        live.json trims it. */
    void light (NSDictionary* manifest)
    {
        struct Spot { double3 at, dir; float3 colour { 1.0f, 0.75f, 0.5f }; double watts = 100.0, cone = 30.0, blend = 0.5; bool shadow = true; };
        std::vector<Spot> spots;
        NSDictionary* file = jsonOf (readFile (options.folder + "/lights.json"));
        if (NSArray* given = [file isKindOfClass: [NSDictionary class]] ? file[@"lights"] : nil)
        {
            for (NSDictionary* l in given)
            {
                Spot s;
                s.at = fromStudy (numberAt (l[@"position"], 0), numberAt (l[@"position"], 1), numberAt (l[@"position"], 2));
                s.dir = fromStudy (numberAt (l[@"direction"], 0), numberAt (l[@"direction"], 1), numberAt (l[@"direction"], 2, -1.0));
                if (NSArray* c = l[@"colourLinear"]) s.colour = { (float) numberAt (c, 0, 1.0), (float) numberAt (c, 1, 1.0), (float) numberAt (c, 2, 1.0) };
                if (l[@"watts"] != nil)       s.watts = [l[@"watts"] doubleValue];
                if (l[@"coneDeg"] != nil)     s.cone = [l[@"coneDeg"] doubleValue];
                if (l[@"blend"] != nil)       s.blend = [l[@"blend"] doubleValue];
                if (l[@"castsShadow"] != nil) s.shadow = [l[@"castsShadow"] boolValue];
                spots.push_back (s);
            }
        }
        else if (NSDictionary* study = jsonOf (readFile (options.studyFile)); [study isKindOfClass: [NSDictionary class]])
        {
            for (NSDictionary* track in study[@"lights"][@"tracks"])
                for (NSDictionary* f in track[@"fixtures"])
                {
                    Spot s;
                    const double3 at { numberAt (f[@"at"], 0), numberAt (f[@"at"], 1), [track[@"z"] doubleValue] - 0.12 };
                    const double3 aim { numberAt (f[@"aim"], 0), numberAt (f[@"aim"], 1), numberAt (f[@"aim"], 2) };
                    s.at = fromStudy (at.x, at.y, at.z);
                    s.dir = fromStudy (aim.x - at.x, aim.y - at.y, aim.z - at.z);
                    s.watts = [f[@"watts"] doubleValue];
                    s.colour = kelvin (track[@"kelvin"] != nil ? [track[@"kelvin"] doubleValue] : 2700.0);
                    spots.push_back (s);
                }
            if (! spots.empty()) note ("lights: the study's track fixtures at their plain watts (no lights.json)");
        }

        const auto most = manifest[@"shadowedSpots"] != nil ? [manifest[@"shadowedSpots"] intValue] : 64;
        const auto spotInnerAsBefore = (bool) [manifest[@"spotInnerAsBefore"] boolValue];
        for (const auto& s : spots)
        {
            const auto dir = normalize (s.dir);
            const auto outer = (float) (s.cone * 0.5 * M_PI / 180.0);
            // Blender's blend is not a fraction of the angle: a spot is at full strength until the cosine of the angle is
            // within blend x (1 - cos(half cone)) of the edge's, and falls from there as a smoothstep. The engine falls as
            // the square of a straight line in the cosine; the two would agree at half strength with the engine's inner
            // cone 0.707 of Blender's band inside the edge, and 0.8 sits closest to the Cycles home picture over twelve
            // patches of floor and rug (0.707, 0.8 and 0.9 tried: the pools' middles within 3%, their edges 5 to 18% over). (Until 2026-12-10 the inner cone was (1 - blend) x the half angle:
            // for a 30 degree spot with blend 0.5, 7.5 degrees where Blender is at full strength out to 10.6, so
            // everything in the outer half of a pool was up to four times too dark.)
            const auto band = (1.0 - std::cos ((double) outer)) * std::clamp (s.blend, 0.0, 1.0);
            const auto inner = spotInnerAsBefore ? outer * (float) (1.0 - std::clamp (s.blend, 0.0, 1.0))
                                                 : (float) std::acos (std::min (1.0, std::cos ((double) outer) + 0.8 * band));
            const auto shadowed = s.shadow && stats.shadowedLights < most;
            LightManager::ShadowOptions shadow;
            shadow.mapSize = (uint32_t) shadowMapFar;       // (every spot starts coarse; sharpenShadowsFor picks the ones over the view)
            shadow.shadowNearHint = 0.3f;
            shadow.shadowFarHint = 8.0f;
            if (manifest[@"shadowNormalBias"] != nil)   shadow.normalBias = [manifest[@"shadowNormalBias"] floatValue];
            if (manifest[@"shadowConstantBias"] != nil) shadow.constantBias = [manifest[@"shadowConstantBias"] floatValue];
            if (manifest[@"shadowNearHint"] != nil)     shadow.shadowNearHint = [manifest[@"shadowNearHint"] floatValue];
            if (manifest[@"shadowBulb"] != nil)         shadow.shadowBulbRadius = [manifest[@"shadowBulb"] floatValue];
            const auto e = utils::EntityManager::get().create();
            if (shadowed) shadowedSpots.push_back ({ e, s.at + dir * (dir.y < -0.05 ? -s.at.y / dir.y : 3.0), 0 });
            LightManager::Builder (LightManager::Type::SPOT)
                .position ({ (float) s.at.x, (float) s.at.y, (float) s.at.z })
                .direction ({ (float) dir.x, (float) dir.y, (float) dir.z })
                .color (s.colour)
                .intensityCandela ((float) (s.watts / (4.0 * M_PI)) * spotScale)
                .falloff (14.0f)
                .spotLightCone (inner, outer)
                .castShadows (shadowed)
                .shadowOptions (shadow)
                .build (*engine, e);
            scene->addEntity (e);
            lights.push_back (e);
            stats.shadowedLights += shadowed ? 1 : 0;
        }
        stats.lights = (int) lights.size();

        // the close-up's own lamp (Live::CloseUpLight): dark until a view asks for it, never a shadow
        const auto read = [this] (NSDictionary* d)
        {
            if (! [d isKindOfClass: [NSDictionary class]]) return;
            if (d[@"watts"] != nil)   closeUp.watts = [d[@"watts"] doubleValue];
            if (NSArray* c = d[@"colourLinear"]) { closeUp.r = (float) numberAt (c, 0, 1.0); closeUp.g = (float) numberAt (c, 1, 1.0); closeUp.b = (float) numberAt (c, 2, 1.0); }
            if (NSArray* o = d[@"offset"]) { closeUp.right = numberAt (o, 0); closeUp.up = numberAt (o, 1); closeUp.back = numberAt (o, 2); }
            if (d[@"reachM"] != nil)  closeUp.reachM = [d[@"reachM"] doubleValue];
            if (d[@"coneDeg"] != nil) closeUp.coneDeg = [d[@"coneDeg"] doubleValue];
            if (d[@"sizeM"] != nil)   closeUp.sizeM = [d[@"sizeM"] doubleValue];
        };
        read ([file isKindOfClass: [NSDictionary class]] ? file[@"closeUp"] : nil);
        read (manifest[@"closeUpLight"]);
        if (manifest[@"depthOfFieldNearest"] != nil) dofNearest = [manifest[@"depthOfFieldNearest"] doubleValue];
        for (auto& lamp : closeUpLamps)
        {
            lamp = utils::EntityManager::get().create();
            LightManager::Builder (LightManager::Type::SPOT).position ({ 0.0f, 2.0f, 0.0f }).direction ({ 0.0f, -1.0f, 0.0f }).color ({ closeUp.r, closeUp.g, closeUp.b })
                .intensityCandela (0.0f).falloff ((float) closeUp.reachM).spotLightCone (0.5f, 0.87f).castShadows (false).build (*engine, lamp);
            scene->addEntity (lamp);
        }
    }

    /** Puts the close-up's lamp beside the camera, pointed at what the view looks at, as bright as the view asks. */
    void lightTheCloseUp (const double3& eye, const double3& ahead)
    {
        auto& lm = engine->getLightManager();
        const auto much = std::clamp (pose.closeUp, 0.0, 1.0);
        const auto side = normalize (cross (ahead, double3 { 0.0, 1.0, 0.0 }));
        const auto above = cross (side, ahead);
        const auto middle = eye + side * closeUp.right + above * closeUp.up - ahead * closeUp.back;
        const auto subject = eye + ahead * std::max (0.2, path::subjectDistance (pose));
        const auto outer = (float) (std::clamp (closeUp.coneDeg, 10.0, 170.0) * 0.5 * M_PI / 180.0);
        for (size_t n = 0; n < closeUpLamps.size(); ++n)
        {
            const auto lamp = lm.getInstance (closeUpLamps[n]);
            if (! lamp.isValid()) continue;
            lm.setIntensityCandela (lamp, (float) (closeUp.watts / (4.0 * M_PI) * much / (double) closeUpLamps.size()));
            if (much <= 0.0) continue;
            const auto at = n == 4 ? middle : middle + side * ((n & 1) ? 0.5 : -0.5) * closeUp.sizeM + above * ((n & 2) ? 0.5 : -0.5) * closeUp.sizeM;
            const auto to = normalize (subject - at);
            lm.setPosition (lamp, { (float) at.x, (float) at.y, (float) at.z });
            lm.setDirection (lamp, { (float) to.x, (float) to.y, (float) to.z });
            lm.setColor (lamp, { closeUp.r, closeUp.g, closeUp.b });
            lm.setFalloff (lamp, (float) closeUp.reachM);
            lm.setSpotLightCone (lamp, outer * 0.6f, outer);
        }
    }

    //==================================================================================================================
    /*  What the gear reflects, and its soft light (9.2): one picture of the lit, empty room from its middle
        (environment.exr, equirectangular), filtered on the GPU at start. Without it a plain dim warm light.
        The export's picture has its middle looking along -x. Turned -90 degrees and not mirrored it lies as the room
        does: checked by eye on 2026-12-09 by drawing the trial export's picture as the background from the home view
        (the back wall ahead, its door to the right of the diffuser, as in the Cycles picture). The first guess, worked
        out on paper (mirrored, +90), was wrong: it swapped left and right. `environmentMirror` and `environmentYaw`
        (degrees) in live.json override, and `showEnvironment` draws the picture as the background to check again. */
    void surroundings (NSDictionary* manifest)
    {
        const auto strength = manifest[@"environmentStrength"] != nil ? [manifest[@"environmentStrength"] floatValue] : 1.0f;
        NSString* file = manifest[@"environment"] != nil ? manifest[@"environment"] : @"environment.exr";
        const auto mirror = manifest[@"environmentMirror"] != nil ? (bool) [manifest[@"environmentMirror"] boolValue] : false;
        const auto yaw = manifest[@"environmentYaw"] != nil ? [manifest[@"environmentYaw"] floatValue] : -90.0f;
        int w = 0, h = 0;
        if (auto* equirect = floatTexture (options.folder + "/" + str (file).c_str(), true, mirror, &w, &h))
        {
            IBLPrefilterContext context (*engine);
            IBLPrefilterContext::EquirectangularToCubemap toCube (context);
            IBLPrefilterContext::SpecularFilter specular (context);
            IBLPrefilterContext::IrradianceFilter diffuse (context);
            environment = toCube (equirect);
            reflections = specular (IBLPrefilterContext::SpecularFilter::Options {}, environment);
            irradiance = diffuse (IBLPrefilterContext::IrradianceFilter::Options {}, environment);
            engine->destroy (equirect);
            const auto turn = mat3f::rotation (yaw * (float) M_PI / 180.0f, float3 { 0, 1, 0 });
            indirect = IndirectLight::Builder().reflections (reflections).irradiance (irradiance).intensity (strength).rotation (turn).build (*engine);
            char line[200];
            std::snprintf (line, sizeof (line), "surroundings: %s, %d x %d, mean %.4f", str (file).c_str(), w, h, lastFloatMean);
            note (line);
            std::snprintf (line, sizeof (line), "light pictures: %d sent as stored (compressed/*.ktx), %d decoded from .exr", readyLightPictures, decodedLightPictures);
            note (line);
            if ([manifest[@"showEnvironment"] boolValue])
            {
                skybox = Skybox::Builder().environment (environment).intensity (strength).build (*engine);
                scene->setSkybox (skybox);
            }
            else if (cutCube) { engine->destroy (environment); environment = nullptr; }      // (only the two filtered from it are used again)
        }
        else
        {
            const auto dim = manifest[@"ambient"] != nil ? [manifest[@"ambient"] floatValue] : 0.06f;
            const float3 sh[1] = { float3 { 1.0f, 0.82f, 0.64f } * dim };
            indirect = IndirectLight::Builder().irradiance (1, sh).intensity (strength).build (*engine);
            note ("surroundings: no environment picture; a plain dim light instead");
        }
        scene->setIndirectLight (indirect);
    }

    //==================================================================================================================
    /*  The parts that move (9.5). controls.json (the export's): { "controls": [{ "node", "kind", "parameter",
        "move": { "type": "rotate", "axis": "x|y|z" (the model's own, z up), "fromDeg", "toDeg", "restDeg" }
                | { "type": "translate", "axis", "travelM" } }] }. A part is called by its node's name. */
    void parts (NSDictionary*)
    {
        NSDictionary* file = jsonOf (readFile (options.folder + "/controls.json"));
        if (! [file isKindOfClass: [NSDictionary class]]) return;
        auto& tcm = engine->getTransformManager();
        int lamps = 0;
        for (NSDictionary* c in file[@"controls"])
        {
            NSString* node = c[@"node"];
            NSDictionary* move = c[@"move"];
            NSString* type = move[@"type"];
            if (node == nil || type == nil) continue;
            if ([type isEqual: @"emission"]) { ++lamps; continue; }
            Control control;
            for (auto* asset : assets)
                if (const auto e = asset->getFirstEntityByName (str (node).c_str()); ! e.isNull()) { control.entity = e; break; }
            if (control.entity.isNull()) { note (std::string ("no part called ") + str (node).c_str()); continue; }
            control.rest = tcm.getTransform (tcm.getInstance (control.entity));
            NSString* axis = move[@"axis"];
            control.axis = [axis isEqual: @"x"] ? float3 { 1, 0, 0 } : [axis isEqual: @"y"] ? float3 { 0, 0, -1 } : float3 { 0, 1, 0 };   // (the model's z is up; the export's y is)
            if ([type isEqual: @"translate"])
            {
                control.slides = true;
                control.from = 0.0f;
                control.to = [move[@"travelM"] floatValue];
            }
            else
            {
                const auto rest = [move[@"restDeg"] floatValue];
                control.from = [move[@"fromDeg"] floatValue] - rest;
                control.to = [move[@"toDeg"] floatValue] - rest;
            }
            controls[str (node).c_str()] = control;
        }
        char line[120];
        std::snprintf (line, sizeof (line), "%d moving parts (%d lamps not yet lit by the engine)", (int) controls.size(), lamps);
        note (line);
    }

    void turn (const std::string& name, float value)
    {
        const auto found = controls.find (name);
        if (found == controls.end()) return;
        const auto& c = found->second;
        const auto amount = c.from + (c.to - c.from) * std::clamp (value, 0.0f, 1.0f);
        auto& tcm = engine->getTransformManager();
        tcm.setTransform (tcm.getInstance (c.entity),
                          c.rest * (c.slides ? mat4f::translation (c.axis * amount) : mat4f::rotation (amount * (float) M_PI / 180.0f, c.axis)));
    }

    //==================================================================================================================
    /** Shadow maps cost by their size (ten at 2048 are 81 MB, ten at 1024 are 20: plan 9.11), and only the shadows near
        the viewed player are seen close. The `shadowNear` spots that land nearest where a view looks get `shadowMap`
        (2048); the rest keep `shadowMapFar` (1024). Called on the render thread when a view is set or a move begins. */
    void sharpenShadowsFor (const Pose& to)
    {
        if (shadowedSpots.empty() || shadowMap == shadowMapFar) return;
        const auto eye = fromStudy (to.x, to.y, to.z);
        const auto dir = lookDirection (to);
        const auto looked = eye + dir * (dir.y < -0.05 ? std::min (8.0, -eye.y / dir.y) : 4.0);
        std::vector<size_t> order (shadowedSpots.size());
        for (size_t i = 0; i < order.size(); ++i) order[i] = i;
        const auto far = [&] (size_t i) { const auto d = shadowedSpots[i].lands - looked; return d.x * d.x + d.z * d.z; };
        std::sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return far (a) < far (b); });
        auto& lm = engine->getLightManager();
        for (size_t n = 0; n < order.size(); ++n)
        {
            auto& spot = shadowedSpots[order[n]];
            const auto size = (int) n < shadowNear ? shadowMap : shadowMapFar;
            if (spot.mapSize == size) continue;
            spot.mapSize = size;
            LightManager::ShadowOptions shadow;
            shadow.mapSize = (uint32_t) size;
            shadow.shadowNearHint = 0.3f;
            shadow.shadowFarHint = 8.0f;
            lm.setShadowOptions (lm.getInstance (spot.light), shadow);
        }
    }

    void applyTier (int wanted)
    {
        if (wanted == tier) return;
        tier = wanted;
        arriveShown = -1.0f;

        MultiSampleAntiAliasingOptions msaa;
        msaa.enabled = tier == 0 && this->msaa > 1;
        msaa.sampleCount = (uint8_t) std::max (1, this->msaa);
        sceneView->setMultiSampleAntiAliasingOptions (msaa);
        sceneView->setAntiAliasing (AntiAliasing::FXAA);
        sceneView->setDithering (Dithering::TEMPORAL);

        AmbientOcclusionOptions ao;
        ao.enabled = tier == 0 && occlusion;
        ao.radius = 0.25f;
        ao.intensity = 1.0f;
        ao.quality = QualityLevel::MEDIUM;
        sceneView->setAmbientOcclusionOptions (ao);

        BloomOptions bloom;
        bloom.enabled = tier == 0;
        bloom.strength = 0.04f;
        sceneView->setBloomOptions (bloom);

        sceneView->setShadowingEnabled (tier < 2);
        sceneView->setShadowType (softShadows && tier == 0 ? ShadowType::PCSS : ShadowType::PCF);

        DynamicResolutionOptions scale;         // (a fixed size step, not the engine's own governor: 9.3's tiers decide)
        const auto step = fullScale * (tier == 0 ? 1.0f : tier == 1 ? 0.75f : 0.5f);
        scale.enabled = step < 0.999f;
        scale.homogeneousScaling = true;
        scale.minScale = scale.maxScale = { step, step };
        scale.quality = QualityLevel::MEDIUM;
        sceneView->setDynamicResolutionOptions (scale);
    }

    /** After a move drawn at tier 1 the full tier does not arrive all at once: the size and the anti-aliasing change on the
        frame the camera stops (it reads as the picture coming to rest), and occlusion, bloom and the depth of field come
        up over the next 18 frames (0.3 s), so nothing darkens or blooms in a jump. Costs 18 full-tier frames a move. */
    void applyArrival()
    {
        if (tier != 0 || arrive == arriveShown) return;
        arriveShown = arrive;
        const auto f = arrive * arrive * (3.0f - 2.0f * arrive);

        AmbientOcclusionOptions ao;
        ao.enabled = occlusion && f > 0.01f;
        ao.radius = 0.25f;
        ao.intensity = f;
        ao.quality = QualityLevel::MEDIUM;
        sceneView->setAmbientOcclusionOptions (ao);

        BloomOptions bloom;
        bloom.enabled = f > 0.01f;
        bloom.strength = 0.04f * f;
        sceneView->setBloomOptions (bloom);
    }

    void aim()
    {
        const auto aspect = height > 0 ? (double) width / (double) height : 1.6;
        // at rest the view's lens is fitted to this window (its rig whole inside the safe area: plan 9.4); in a move the
        // two ends were fitted when it started and the lens travels between them
        if (inMove) { fitted.lensMm = pose.lensMm; fitted.shiftX = pose.shiftX; fitted.shiftY = pose.shiftY; }
        else fitted = path::fitLens (pose, pose.keep, aspect, safe);
        const auto vertical = 2.0 * std::atan ((18.0 / fitted.lensMm) / aspect) * 180.0 / M_PI;    // a 36 mm wide frame, as Blender's
        camera->setProjection (vertical, aspect, 0.05, 60.0, Camera::Fov::VERTICAL);
        camera->setShift ({ fitted.shiftX, fitted.shiftY });
        const auto eye = fromStudy (pose.x, pose.y, pose.z);
        camera->lookAt (eye, eye + lookDirection (pose), double3 { 0.0, 1.0, 0.0 });
        lightTheCloseUp (eye, lookDirection (pose));

        DepthOfFieldOptions dof;
        // Not in a close-up: the engine's depth of field is worked out at half size and softens what is in focus too. At
        // 0.54 m and f/5.6 it left no knob's pointer readable, where the same picture without it is crisp (looked at side
        // by side on 2026-12-10). A close-up is a view to work in, so it is drawn sharp.
        dof.enabled = depthOfField && tier == 0 && pose.focusDistance >= dofNearest && arrive > 0.01f;
        if (dof.enabled)
        {
            camera->setFocusDistance ((float) pose.focusDistance);
            // The aperture the blur is worked out from, with a shutter time that keeps the exposure at 1 (the engine's
            // exposure is 1 / (1.2 N^2 / t x 100 / ISO)). The first version set the aperture and then the exposure "back to
            // 1", which is f/1 to the engine: the pedal close-up came out a blur beside Cycles (plan 9.11).
            // (by the sensitivity, not the shutter: the engine holds the shutter to 60 s, and at f/22 that made the gear ten
            // times darker for the first frames of a move down to a pedal)
            const auto stop = (float) std::clamp (pose.fStop, 0.5, 32.0);
            camera->setExposure (stop, 1.0f, 120.0f * stop * stop);
            // the engine takes the frame as 24 mm high; ours is 36 mm wide as Blender's, so the blur is scaled to match
            dof.cocScale = (float) ((36.0 / (height > 0 ? (double) width / (double) height : 1.6)) / 24.0);
            dof.cocScale *= arrive * arrive * (3.0f - 2.0f * arrive);          // (the blur comes up with the rest of the full tier: applyArrival)
        }
        sceneView->setDepthOfFieldOptions (dof);
    }

    /** Before the first frame is shown: the whole room drawn once round from its middle at the two tiers a move uses,
        black, so that everything the GPU prepares on first use (each material's programs at each tier, every shadow map,
        every picture's first upload) is prepared before the first move and not in its first frames. Measured before
        this: one frame 31.5 ms late in the first move after loading, in five runs of five (plan 9.11). */
    void warmUp()
    {
        const auto began = Clock::now();
        const auto kept = pose;
        const auto keptTier = tier;
        const auto wasMoving = inMove;
        inMove = false;
        camera->setExposure (1.0e-6f);                      // (black: these frames reach the screen)
        sceneView->setViewport ({ 0, 0, (uint32_t) width, (uint32_t) height });
        auto drawn = 0;
        for (const auto t : { 1, 0 })
        {
            applyTier (t);
            arrive = 1.0f; applyArrival();
            for (int turn = 0; turn < 6; ++turn)
            {
                pose = Pose {};
                pose.x = 0.0; pose.y = roomInside.y1 > roomInside.y0 ? (roomInside.y0 + roomInside.y1) * 0.5 : 4.0; pose.z = 1.6;
                pose.heading = 60.0 * turn; pose.pitch = -25.0; pose.lensMm = 14.0;
                pose.focusDistance = t == 0 ? 3.0 : 0.0;        // (the full tier's depth of field too)
                pose.closeUp = 0.01;                            // (and the close-up's lamps)
                aim();
                // (the engine may say "skip this frame" when it is behind; a frame may be drawn all the same, and here every one counts)
                renderer->beginFrame (swapChain);
                renderer->render (sceneView);
                renderer->endFrame();
                engine->flushAndWait();
                ++drawn;
            }
        }
        engine->flushAndWait();
        camera->setExposure (1.0f);
        pose = kept; inMove = wasMoving;
        applyTier (keptTier);
        arrive = 1.0f; arriveShown = -1.0f; applyArrival();
        char line[160];
        std::snprintf (line, sizeof (line), "warmed up before the first frame: %d frames in %.0f ms", drawn, msSince (began));
        note (line);
    }

    //==================================================================================================================
    void run()
    {
        pthread_setname_np ("Live Room stage");
        pthread_set_qos_class_self_np (QOS_CLASS_USER_INITIATED, 0);    // below the interface's own drawing; far below audio

        {
            const std::lock_guard<std::mutex> guard (lock);
            width = wish.width; height = wish.height;
        }

        @autoreleasepool
        {
            if (! start())
            {
                publish();
                return;
            }
        }

        std::vector<std::string> shots;
        int settle = 0;
        int wantedTier = 0;
        bool cheapMoves = false;
        std::string stripFolder;
        int stripCount = 0, stripAfter = 0;
        double moveT = 1.0;
        bool warmed = false;
        auto nextTick = Clock::now();

        for (;;)
        {
            @autoreleasepool
            {
                {
                    std::unique_lock<std::mutex> guard (lock);
                    wake.wait (guard, [&] { return wish.quit || wish.dirty || wish.resetStats || inMove || settle > 0; });
                    if (wish.quit) break;

                    if (wish.width != width || wish.height != height) { width = wish.width; height = wish.height; }
                    if (wish.cut)       { pose = *wish.cut; inMove = false; wish.cut.reset(); sharpenShadowsFor (pose); }
                    if (wish.safe)      { safe = *wish.safe; wish.safe.reset(); }
                    if (wish.closeUpLight) { closeUp = *wish.closeUpLight; wish.closeUpLight.reset(); }
                    if (wish.keepOut)   { extraBoxes = std::move (*wish.keepOut); wish.keepOut.reset(); }
                    if (wish.move)
                    {
                        sharpenShadowsFor (wish.move->first);
                        const auto aspect = height > 0 ? (double) width / (double) height : 1.6;
                        // from where the camera is, as it is drawn (its lens as fitted), to the view with its lens fitted
                        moveFrom = pose;
                        if (! inMove) { const auto f = path::fitLens (pose, pose.keep, aspect, safe); moveFrom.lensMm = f.lensMm; moveFrom.shiftX = f.shiftX; moveFrom.shiftY = f.shiftY; }
                        moveFrom.keep.clear();
                        moveEnd = wish.move->first;
                        moveTo = moveEnd;
                        { const auto f = path::fitLens (moveEnd, moveEnd.keep, aspect, safe); moveTo.lensMm = f.lensMm; moveTo.shiftX = f.shiftX; moveTo.shiftY = f.shiftY; }
                        moveTo.keep.clear();
                        if (moveFrom.subject <= 0.0) moveFrom.subject = path::subjectDistance (moveFrom);
                        std::vector<Box> keepOut;
                        for (const auto& b : gearBoxes)  keepOut.push_back (path::grown (b, keepOutMargin));
                        for (const auto& b : extraBoxes) keepOut.push_back (path::grown (b, keepOutMargin));
                        moveRoute = path::route (moveFrom, moveTo, keepOut, roomInside);
                        moveSeconds = std::max (0.01, wish.move->second); moveStart = Clock::now(); inMove = true; wish.move.reset(); hadFrame = false; moveFrame = 0; skippedSince = false;
                        // no way round that stays out of everything (the table has one: from a pedal straight to behind the kit):
                        // a cut, never a flight through gear. The Stage is to go by way of the player's view instead (L3).
                        if (! moveRoute.clear) { pose = moveEnd; inMove = false; settle = std::max (settle, 2); }
                    }
                    for (const auto& c : wish.controls) turn (c.first, c.second);
                    wish.controls.clear();
                    for (auto& s : wish.shots) shots.push_back (std::move (s));
                    wish.shots.clear();
                    if (wish.resetStats) { frameMs.clear(); gpuMs.clear(); intervalMs.clear(); stats.slowFrames = 0; stats.gapsOver25 = 0; stats.skippedFrames = 0; stats.gaps.clear(); wish.resetStats = false; }
                    if (! wish.strip.empty()) { stripFolder = std::move (wish.strip); wish.strip.clear(); stripCount = 0; stripAfter = 0; }
                    wantedTier = wish.tier;
                    cheapMoves = wish.cheapMoves;
                    if (wish.dirty) settle = std::max (settle, 2);
                    wish.dirty = false;
                }

                if (inMove)
                {
                    const auto t = std::chrono::duration<double> (Clock::now() - moveStart).count() / moveSeconds;
                    pose = path::along (moveFrom, moveTo, moveRoute, t);
                    moveT = t;
                    if (t >= 1.0) { pose = moveEnd; inMove = false; settle = std::max (settle, 2); }
                }

                // the tier this frame is drawn at (see Wish::cheapMoves)
                if (cheapMoves && wantedTier == 0)
                {
                    if (inMove) { applyTier (1); arrive = 0.0f; }
                    else
                    {
                        applyTier (0);
                        if (arrive < 1.0f) { arrive = std::min (1.0f, arrive + 1.0f / 18.0f); settle = std::max (settle, 2); }
                    }
                }
                else { applyTier (wantedTier); arrive = 1.0f; }
                applyArrival();
                movingNow.store (inMove);

                if (width < 8 || height < 8) { settle = 0; publish(); continue; }
                if (! inMove && settle == 0 && shots.empty()) { publish(); continue; }      // (only the counters were asked about)
                if (! warmed) { if (warmUpWanted) warmUp(); warmed = true; }
                sceneView->setViewport ({ 0, 0, (uint32_t) width, (uint32_t) height });
                aim();

                const auto frameStart = Clock::now();
                if (renderer->beginFrame (swapChain))
                {
                    renderer->render (sceneView);
                    if (! stripFolder.empty() && ((inMove && moveT >= 0.9) || (! inMove && stripCount > 0)))
                    {
                        char name[96];
                        snprintf (name, sizeof (name), "/strip_%02d_tier%d_arrive%03d.png", stripCount++, tier, (int) std::lround (arrive * 100.0f));
                        shots.push_back (stripFolder + name);
                        if (! inMove && ++stripAfter >= 22) stripFolder.clear();
                        else settle = std::max (settle, 2);
                    }
                    for (const auto& file : shots)
                    {
                        struct Job { std::string file; int w, h; std::vector<uint8_t> pixels; std::atomic<int>* done; };
                        auto* job = new Job { file, width, height, std::vector<uint8_t> ((size_t) width * (size_t) height * 4), &shotsDone };
                        renderer->readPixels (0, 0, (uint32_t) width, (uint32_t) height,
                            backend::PixelBufferDescriptor (job->pixels.data(), job->pixels.size(), backend::PixelDataFormat::RGBA, backend::PixelDataType::UBYTE,
                                [] (void*, size_t, void* user)
                                {
                                    auto* j = static_cast<Job*> (user);
                                    writePng (j->file, j->pixels.data(), j->w, j->h, false);
                                    j->done->fetch_add (1);
                                    delete j;
                                }, job));
                    }
                    renderer->endFrame();
                    if (! shots.empty()) { shots.clear(); engine->flushAndWait(); }

                    const auto took = msSince (frameStart);
                    frameMs.push_back (took);
                    stats.lastFrameMs = took;
                    stats.slowFrames += took > 25.0 ? 1 : 0;
                    ++stats.frames;
                    if (inMove) ++moveFrame;
                    if (hadFrame && inMove)
                    {
                        const auto gap = msSince (lastFrameEnd);
                        intervalMs.push_back (gap);
                        if (gap > 25.0)
                        {
                            ++stats.gapsOver25;
                            if (stats.gaps.size() < 8)
                            {
                                char why[200];
                                if (skippedSince)           std::snprintf (why, sizeof (why), "the engine said to skip the frame before it (its GPU work was behind)");
                                else if (wokeLateMs > 4.0)  std::snprintf (why, sizeof (why), "the render thread woke %.1f ms late", wokeLateMs);
                                else if (took > 8.0)        std::snprintf (why, sizeof (why), "the frame took the render thread %.1f ms to hand over", took);
                                else                        std::snprintf (why, sizeof (why), "no cause seen by the render thread");
                                char line[280];
                                std::snprintf (line, sizeof (line), "%.1f ms before frame %d of a move, tier %d: %s", gap, moveFrame, tier, why);
                                stats.gaps.push_back (line);
                            }
                        }
                    }
                    skippedSince = false;
                    lastFrameEnd = Clock::now(); hadFrame = true;
                    if (! stats.ready) { engine->flushAndWait(); stats.ready = true; stats.loadMs = msSince (started); }


                    for (const auto& info : renderer->getFrameInfoHistory (8))
                        if (info.frameId > lastGpuFrame && info.gpuFrameDuration > 0)
                        {
                            gpuMs.push_back ((double) info.gpuFrameDuration * 1.0e-6);
                            lastGpuFrame = info.frameId;
                        }
                    if (frameMs.size() > 20000) { frameMs.erase (frameMs.begin(), frameMs.begin() + 10000); }
                    if (gpuMs.size() > 20000)   { gpuMs.erase (gpuMs.begin(), gpuMs.begin() + 10000); }
                    if (intervalMs.size() > 20000) { intervalMs.erase (intervalMs.begin(), intervalMs.begin() + 10000); }
                }
                else if (inMove) { ++stats.skippedFrames; skippedSince = true; }
                if (! inMove && settle > 0) --settle;
                // Ten more frames of the first still, so that the engine gives back the buffers each picture went to the GPU
                // through: it does so only after ten more frames have been drawn, and at rest none is (110 MB until the
                // first move otherwise; measured with the engine alone, plan 9.11). Counted as drawn, not as ticks, the
                // engine being free to skip a tick; given up after two seconds of ticks.
                if (cutStaging && stats.ready && stats.frames < 14 && ++loadingTicks < 120) settle = std::max (settle, 1);
                publish();

                // one frame per display refresh while something moves; nothing at all at rest
                nextTick = std::max (nextTick + std::chrono::microseconds (16667), Clock::now() - std::chrono::milliseconds (4));
                if (inMove || settle > 0) { std::this_thread::sleep_until (nextTick); wokeLateMs = std::max (0.0, msSince (nextTick)); }
                else wokeLateMs = 0.0;
            }
        }

        stop();
    }

    void stop()
    {
        engine->flushAndWait();
        for (auto e : lights) { engine->destroy (e); utils::EntityManager::get().destroy (e); }
        for (auto* asset : assets) { scene->removeEntities (asset->getEntities(), asset->getEntityCount()); loader->destroyAsset (asset); }
        for (auto* instance : roomInstances) engine->destroy (instance);
        if (roomMaterial != nullptr) engine->destroy (roomMaterial);
        for (auto* texture : ownTextures) engine->destroy (texture);
        if (materials != nullptr) materials->destroyMaterials();
        delete resources;
        delete shapesOnly;
        delete stb; delete ktx;
        delete materials;
        if (loader != nullptr) gltfio::AssetLoader::destroy (&loader);
        delete names;
        engine->destroy (indirect); engine->destroy (skybox);
        engine->destroy (reflections); engine->destroy (irradiance); if (environment != nullptr) engine->destroy (environment);
        engine->destroy (grading);
        engine->destroy (sceneView); engine->destroy (scene); engine->destroy (renderer);
        engine->destroyCameraComponent (cameraEntity);
        utils::EntityManager::get().destroy (cameraEntity);
        engine->destroy (swapChain);
        Engine::destroy (&engine);
    }
};

//======================================================================================================================
/** How warm the Mac is: 0 nominal, 1 fair (or Low Power Mode), 2 serious, 3 critical. Any thread. */
int thermalLevel()
{
    NSProcessInfo* info = [NSProcessInfo processInfo];
    int level = 0;
    switch (info.thermalState)
    {
        case NSProcessInfoThermalStateNominal:  level = 0; break;
        case NSProcessInfoThermalStateFair:     level = 1; break;
        case NSProcessInfoThermalStateSerious:  level = 2; break;
        case NSProcessInfoThermalStateCritical: level = 3; break;
    }
    if (@available (macOS 12.0, *))
        if (info.lowPowerModeEnabled) level = std::max (level, 1);
    return level;
}

/** A picture of the window a view is in, as the window server has put it together (the Metal view and whatever is
    over it included). A test's aid: a window may always be read by its own app. False if this macOS will not do it. */
bool captureWindowOf (void* nsView, const std::string& pngFile)
{
    NSView* view = (NSView*) nsView;
    if (view == nil || view.window == nil) return false;
    using Capture = CGImageRef (*) (CGRect, uint32_t, uint32_t, uint32_t);
    auto* capture = (Capture) dlsym (RTLD_DEFAULT, "CGWindowListCreateImage");
    if (capture == nullptr) return false;
    CGImageRef image = capture (CGRectNull, 1u << 3 /* this window only */, (uint32_t) view.window.windowNumber, 1u << 0 /* without its shadow */);
    if (image == nullptr) return false;
    bool ok = false;
    NSURL* url = [NSURL fileURLWithPath: ns (pngFile)];
    if (CGImageDestinationRef dest = CGImageDestinationCreateWithURL ((__bridge CFURLRef) url, (__bridge CFStringRef) UTTypePNG.identifier, 1, nullptr))
    {
        CGImageDestinationAddImage (dest, image, nullptr);
        ok = CGImageDestinationFinalize (dest);
        CFRelease (dest);
    }
    CGImageRelease (image);
    return ok;
}

/** Puts one of the window's views just above another (the overlay above the room's view). Message thread. */
void placeAbove (void* above, void* below)
{
    NSView* a = (NSView*) above;
    NSView* b = (NSView*) below;
    if (a == nil || b == nil || a.superview == nil) return;
    [a retain];
    NSView* parent = a.superview;
    [a removeFromSuperview];
    [parent addSubview: a positioned: NSWindowAbove relativeTo: (b.superview == parent ? b : nil)];
    [a release];
}

//======================================================================================================================
Live::Live (const Options& o) : impl (std::make_unique<Impl>())
{
    impl->options = o;
    impl->wish.width = o.width; impl->wish.height = o.height;
    if (! o.headless)
    {
        impl->view = [[LiveRoomMetalView alloc] initWithFrame: NSMakeRect (0, 0, 100, 100)];
        impl->layer = (CAMetalLayer*) [impl->view.layer retain];
        impl->layer.drawableSize = CGSizeMake (o.width, o.height);
        // The window keeps three pictures in turn (the layer's own default), each the room area's size: 16 MB at
        // 2880 x 1428. Two would do at one frame a refresh and save one, and LIVEROOM_STAGE_LIVE_DRAWABLES=2 asks for
        // that; it is not the default because the frame test did not show it free (plan 9.11: one late frame in eight
        // runs of the first moves with two, none in eight with three).
        if (const char* two = std::getenv ("LIVEROOM_STAGE_LIVE_DRAWABLES"); two != nullptr && two[0] == '2') impl->layer.maximumDrawableCount = 2;
        if (const char* off = std::getenv ("LIVEROOM_STAGE_LIVE_SHOTS"); off != nullptr && off[0] == '0') impl->layer.framebufferOnly = YES;
    }
    impl->thread = std::thread ([p = impl.get()] { p->run(); });
}

Live::~Live()
{
    {
        const std::lock_guard<std::mutex> guard (impl->lock);
        impl->wish.quit = true;
    }
    impl->wake.notify_all();
    if (impl->thread.joinable()) impl->thread.join();
    [impl->layer release];
    [impl->view release];
}

void* Live::nativeView() const   { return (void*) impl->view; }

void Live::setSize (int w, int h)
{
    if (w < 1 || h < 1) return;
    if (impl->layer != nil) impl->layer.drawableSize = CGSizeMake (w, h);
    { const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.width = w; impl->wish.height = h; impl->wish.dirty = true; }
    impl->wake.notify_all();
}

void Live::show (const Pose& p)
{
    { const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.cut = p; impl->wish.move.reset(); impl->wish.dirty = true; }
    impl->wake.notify_all();
}

void Live::moveTo (const Pose& p, double seconds)
{
    { const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.move = std::make_pair (p, seconds); impl->wish.dirty = true; }
    impl->movingNow.store (true);
    impl->wake.notify_all();
}

Pose Live::poseNow() const   { const std::lock_guard<std::mutex> guard (impl->lock); return impl->shown; }
bool Live::moving() const    { return impl->movingNow.load(); }

void Live::setControl (const std::string& name, float value)
{
    {
        const std::lock_guard<std::mutex> guard (impl->lock);
        auto& list = impl->wish.controls;
        const auto same = std::find_if (list.begin(), list.end(), [&] (const auto& c) { return c.first == name; });
        if (same != list.end()) same->second = value; else list.emplace_back (name, value);     // the latest wins
        impl->wish.dirty = true;
    }
    impl->wake.notify_all();
}

void Live::setTier (int tier)
{
    { const std::lock_guard<std::mutex> guard (impl->lock); if (impl->wish.tier == tier) return; impl->wish.tier = std::clamp (tier, 0, 2); impl->wish.dirty = true; }
    impl->wake.notify_all();
}

void Live::setSafeArea (double left, double top, double right, double bottom)
{
    { const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.safe = path::SafeArea { left, top, right, bottom }; impl->wish.dirty = true; }
    impl->wake.notify_one();
}

void Live::setCloseUpLight (const CloseUpLight& l)
{
    { const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.closeUpLight = l; impl->wish.dirty = true; }
    impl->wake.notify_one();
}

void Live::setKeepOut (const std::vector<Box>& boxes)
{
    const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.keepOut = boxes;
}

void Live::strip (const std::string& folder)
{
    const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.strip = folder;
}

void Live::setMovesCheaply (bool cheap)
{
    { const std::lock_guard<std::mutex> guard (impl->lock); if (impl->wish.cheapMoves == cheap) return; impl->wish.cheapMoves = cheap; }
    // (no frame is asked for: it only changes how the next move is drawn)
}

void Live::shot (const std::string& file)
{
    { const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.shots.push_back (file); impl->wish.dirty = true; }
    impl->wake.notify_all();
}

int Live::shotsWritten() const   { return impl->shotsDone.load(); }

double gpuAllocatedMB()
{
    @autoreleasepool
    {
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        return device != nil ? (double) device.currentAllocatedSize / 1048576.0 : 0.0;
    }
}

LiveStats Live::stats() const    { const std::lock_guard<std::mutex> guard (impl->lock); return impl->published; }

void Live::resetStats()
{
    { const std::lock_guard<std::mutex> guard (impl->lock); impl->wish.resetStats = true; impl->wish.dirty = true; }
    impl->wake.notify_all();
}

} // namespace stage
