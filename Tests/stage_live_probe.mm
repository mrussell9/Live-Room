/*  A MEASUREMENT PROBE for docs/stage-photoreal-plan.md section 9 (the live room). Not a test of the app and not
    part of it: no JUCE, no audio, no window, no network. It draws a STAND-IN room (boxes, tori and cylinders at the
    study's places: art/stage/study.json) with SceneKit, off screen, into an IOSurface, moves the camera from the
    whole-room view to guitar 1's view and back, and prints what a frame costs on this Mac:

      - the GPU's time per frame and the wall time from asking to having the picture;
      - the CPU cost of handing that picture to CoreGraphics (what a paint() that draws it as an image pays);
      - this process's footprint.

    What it cannot say: how the approved room looks in a real-time engine (the room is a stand-in), what Filament
    costs (it is not on this Mac), or whether the band's audio is disturbed (nothing here plays audio).

    Build and run (uses only frameworks that come with macOS):

      clang++ -std=c++20 -fobjc-arc -O2 Tests/stage_live_probe.mm -o "$TMPDIR/liveroom-tests/stage_live_probe" \
          -framework Foundation -framework SceneKit -framework Metal -framework IOSurface \
          -framework CoreGraphics -framework ImageIO -framework QuartzCore -framework AppKit
      "$TMPDIR/liveroom-tests/stage_live_probe" <width px> <height px> <triangles> <shadowed lights> <msaa 1|4> <frames> [png]
*/
#import <Foundation/Foundation.h>
#import <AppKit/AppKit.h>
#import <SceneKit/SceneKit.h>
#import <Metal/Metal.h>
#import <IOSurface/IOSurface.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#import <QuartzCore/QuartzCore.h>
#import <mach/mach.h>
#import <sys/resource.h>
#include <vector>
#include <algorithm>
#include <cmath>

static double footprintMB()
{
    task_vm_info_data_t info;
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count);
    return (double) info.phys_footprint / 1048576.0;
}

static double cpuSeconds()
{
    rusage u;
    getrusage (RUSAGE_SELF, &u);
    return (double) u.ru_utime.tv_sec + u.ru_utime.tv_usec * 1e-6 + (double) u.ru_stime.tv_sec + u.ru_stime.tv_usec * 1e-6;
}

static double now()   { return CACurrentMediaTime(); }

struct Stats { double median = 0, p95 = 0, worst = 0; };
static Stats statsOf (std::vector<double> v)
{
    Stats s;
    if (v.empty()) return s;
    std::sort (v.begin(), v.end());
    s.median = v[v.size() / 2];
    s.p95 = v[std::min (v.size() - 1, (size_t) (v.size() * 0.95))];
    s.worst = v.back();
    return s;
}

// A grainy picture to texture with, so that sampling and mip maps are paid for as they would be.
static CGImageRef grain (int size, float r, float g, float b, unsigned seed)
{
    auto* data = [NSMutableData dataWithLength: (NSUInteger) (size * size * 4)];
    auto* p = (uint8_t*) data.mutableBytes;
    unsigned s = seed * 2654435761u + 1;

    for (int y = 0; y < size; ++y)
        for (int x = 0; x < size; ++x)
        {
            s = s * 1664525u + 1013904223u;
            const float streak = 0.75f + 0.25f * std::sin ((float) y * 0.37f + (float) ((s >> 24) & 7));
            const float n = (0.8f + 0.2f * (float) ((s >> 16) & 255) / 255.0f) * streak;
            p[0] = (uint8_t) std::min (255.0f, r * n * 255.0f);
            p[1] = (uint8_t) std::min (255.0f, g * n * 255.0f);
            p[2] = (uint8_t) std::min (255.0f, b * n * 255.0f);
            p[3] = 255;
            p += 4;
        }

    auto space = CGColorSpaceCreateWithName (kCGColorSpaceSRGB);
    auto provider = CGDataProviderCreateWithCFData ((__bridge CFDataRef) data);
    auto image = CGImageCreate ((size_t) size, (size_t) size, 8, 32, (size_t) size * 4, space,
                                (CGBitmapInfo) kCGBitmapByteOrderDefault | (CGBitmapInfo) kCGImageAlphaNoneSkipLast, provider, nullptr, true, kCGRenderingIntentDefault);
    CGDataProviderRelease (provider);
    CGColorSpaceRelease (space);
    return image;
}

static SCNMaterial* pbr (float r, float g, float b, float rough, float metal, unsigned seed, int texture = 1024)
{
    auto* m = [SCNMaterial material];
    m.lightingModelName = SCNLightingModelPhysicallyBased;
    auto image = grain (texture, r, g, b, seed);
    m.diffuse.contents = (__bridge id) image;
    m.diffuse.mipFilter = SCNFilterModeLinear;
    m.diffuse.maxAnisotropy = 8;
    CGImageRelease (image);
    m.roughness.contents = @(rough);
    m.metalness.contents = @(metal);
    return m;
}

// The study's coordinates (x across, y into the room, z up) to SceneKit's (x, y up, -z into the room).
static SCNVector3 at (double x, double y, double z)   { return SCNVector3Make ((CGFloat) x, (CGFloat) z, (CGFloat) -y); }

static long trianglesOf (SCNNode* node)
{
    long n = 0;
    for (SCNGeometryElement* e in node.geometry.geometryElements)
        n += e.primitiveCount;
    for (SCNNode* child in node.childNodes)
        n += trianglesOf (child);
    return n;
}

struct View { double x, y, z, heading, pitch, lens; };

static void aim (SCNNode* cam, const View& a, const View& b, double t)
{
    const double e = t * t * (3.0 - 2.0 * t);
    auto mix = [e] (double p, double q) { return p + (q - p) * e; };
    cam.position = at (mix (a.x, b.x), mix (a.y, b.y), mix (a.z, b.z));
    cam.eulerAngles = SCNVector3Make ((CGFloat) (mix (a.pitch, b.pitch) * M_PI / 180.0), (CGFloat) (mix (a.heading, b.heading) * M_PI / 180.0), 0);
    cam.camera.fieldOfView = (CGFloat) (2.0 * std::atan (18.0 / mix (a.lens, b.lens)) * 180.0 / M_PI);
}

int main (int argc, const char** argv)
{
    @autoreleasepool
    {
        const int W = argc > 1 ? atoi (argv[1]) : 2120, H = argc > 2 ? atoi (argv[2]) : 1200;
        const long wantedTriangles = argc > 3 ? atol (argv[3]) : 1000000;
        const int shadowed = argc > 4 ? atoi (argv[4]) : 4;
        const int msaa = argc > 5 ? atoi (argv[5]) : 4;
        const int frames = argc > 6 ? atoi (argv[6]) : 240;
        NSString* png = argc > 7 ? [NSString stringWithUTF8String: argv[7]] : nil;

        const double startFootprint = footprintMB();
        id<MTLDevice> device = MTLCreateSystemDefaultDevice();
        if (device == nil) { printf ("no Metal device\n"); return 1; }

        auto* scene = [SCNScene scene];
        auto* root = scene.rootNode;

        // --- the room: 8.0 x 8.5 x 4.0 m, a riser, three rugs
        auto plane = [&] (double w, double h, SCNMaterial* m, SCNVector3 p, SCNVector3 euler)
        {
            auto* g = [SCNPlane planeWithWidth: (CGFloat) w height: (CGFloat) h];
            g.materials = @[m];
            auto* n = [SCNNode nodeWithGeometry: g];
            n.position = p;
            n.eulerAngles = euler;
            [root addChildNode: n];
        };
        auto* oak = pbr (0.45f, 0.27f, 0.13f, 0.45f, 0, 1, 2048);
        oak.diffuse.wrapS = oak.diffuse.wrapT = SCNWrapModeRepeat;
        oak.diffuse.contentsTransform = SCNMatrix4MakeScale (4, 4, 1);
        auto* wall = pbr (0.50f, 0.34f, 0.18f, 0.6f, 0, 2, 2048);
        auto* ceiling = pbr (0.13f, 0.08f, 0.04f, 0.7f, 0, 3);
        plane (8.0, 8.5, oak, at (0, 4.25, 0), SCNVector3Make (-M_PI_2, 0, 0));
        plane (8.0, 8.5, ceiling, at (0, 4.25, 4.0), SCNVector3Make (M_PI_2, 0, 0));
        plane (8.0, 4.0, wall, at (0, 8.5, 2.0), SCNVector3Make (0, 0, 0));
        plane (8.0, 4.0, wall, at (0, 0, 2.0), SCNVector3Make (0, M_PI, 0));
        plane (8.5, 4.0, wall, at (-4.0, 4.25, 2.0), SCNVector3Make (0, M_PI_2, 0));
        plane (8.5, 4.0, wall, at (4.0, 4.25, 2.0), SCNVector3Make (0, -M_PI_2, 0));

        auto box = [&] (double w, double h, double d, SCNMaterial* m, SCNVector3 p)
        {
            auto* g = [SCNBox boxWithWidth: (CGFloat) w height: (CGFloat) h length: (CGFloat) d chamferRadius: 0.004];
            g.materials = @[m];
            auto* n = [SCNNode nodeWithGeometry: g];
            n.position = p;
            [root addChildNode: n];
            return n;
        };
        box (2.44, 0.20, 2.00, pbr (0.30f, 0.18f, 0.09f, 0.5f, 0, 4), at (0, 6.0, 0.10));
        box (2.30, 0.012, 2.50, pbr (0.16f, 0.20f, 0.26f, 0.95f, 0, 5), at (-2.70, 3.40, 0.006));
        box (2.30, 0.012, 2.50, pbr (0.16f, 0.20f, 0.26f, 0.95f, 0, 6), at (2.70, 3.70, 0.006));

        // the slatted walls: many thin boxes, the thing most likely to shimmer and to cost draw calls
        auto* slat = pbr (0.58f, 0.39f, 0.20f, 0.55f, 0, 7, 256);
        for (int side = -1; side <= 1; side += 2)
            for (double y = 0.3; y < 8.2; y += 0.06)
                box (0.018, 1.7, 0.045, slat, at (side * 3.98, y, 1.85));

        // --- stand-ins for the gear at the study's places: tori (round, many triangles) with a box amp each
        const double places[8][2] = { { 0.0, 6.0 }, { -2.25, 5.7 }, { -2.6, 3.45 }, { -0.7, 2.9 }, { 2.5, 3.7 }, { 2.0, 5.9 }, { -1.6, 4.6 }, { 1.4, 2.9 } };
        const int perPlace = 6;
        const long each = std::max (2000L, wantedTriangles / (8 * perPlace));
        const int ring = (int) std::sqrt ((double) each), pipe = std::max (8, (int) (each / (2 * std::max (1, ring))));
        unsigned seed = 20;

        for (int p = 0; p < 8; ++p)
        {
            for (int k = 0; k < perPlace; ++k)
            {
                auto* g = [SCNTorus torusWithRingRadius: 0.16 + 0.03 * k pipeRadius: 0.035];
                g.ringSegmentCount = ring;
                g.pipeSegmentCount = pipe;
                g.materials = @[pbr (0.2f + 0.1f * (float) (k % 3), 0.15f + 0.1f * (float) (p % 4), 0.12f, k % 2 ? 0.25f : 0.6f, k == 0 ? 1.0f : 0.0f, ++seed, 512)];
                auto* n = [SCNNode nodeWithGeometry: g];
                n.position = at (places[p][0] + 0.12 * (k % 3), places[p][1] + 0.1 * (k / 3), 0.35 + 0.22 * k);
                n.eulerAngles = SCNVector3Make ((CGFloat) (0.5 * k), (CGFloat) (0.3 * p), (CGFloat) 0.2);
                [root addChildNode: n];
            }
            box (0.62, 0.55, 0.28, pbr (0.75f, 0.72f, 0.62f, 0.7f, 0, ++seed, 512), at (places[p][0] - 0.7 * (places[p][0] < 0 ? 1 : -1), places[p][1] + 0.7, 0.275));

            // a pedalboard: a deck, seven pedals, four knobs each
            const double bx = places[p][0] + 0.3, by = places[p][1] - 0.55;
            box (0.70, 0.03, 0.16, pbr (0.02f, 0.02f, 0.02f, 0.4f, 0, ++seed, 256), at (bx, by, 0.015));
            for (int q = 0; q < 7; ++q)
            {
                box (0.066, 0.035, 0.122, pbr (0.3f + 0.08f * q, 0.6f - 0.05f * q, 0.55f, 0.35f, 0.6f, ++seed, 256), at (bx - 0.28 + 0.094 * q, by, 0.048));
                for (int knob = 0; knob < 4; ++knob)
                {
                    auto* c = [SCNCylinder cylinderWithRadius: 0.0085 height: 0.012];
                    c.radialSegmentCount = 32;
                    c.materials = @[pbr (0.03f, 0.03f, 0.03f, 0.4f, 0, 9, 64)];
                    auto* n = [SCNNode nodeWithGeometry: c];
                    n.position = at (bx - 0.28 + 0.094 * q + (knob % 2 ? 0.015 : -0.015), by + (knob / 2 ? 0.04 : 0.015), 0.072);
                    [root addChildNode: n];
                }
            }
        }

        // --- light: the study's eight track fixtures as spots (the first few cast shadows), and a dim environment
        const double fixtures[8][6] = { { -1.5, 5.8, 3.55, -2.6, 6.05, 0.5 }, { -1.5, 4.1, 3.55, -3.0, 3.75, 0.5 }, { -1.5, 2.8, 3.55, -0.75, 2.8, 0.9 },
                                        { -1.5, 6.4, 3.55, -0.3, 6.0, 0.6 }, { 1.5, 5.9, 3.55, 2.0, 5.9, 0.7 }, { 1.5, 4.1, 3.55, 2.9, 4.05, 0.5 },
                                        { 1.5, 6.4, 3.55, 0.3, 6.0, 0.6 }, { 1.5, 2.6, 3.55, 0.0, 4.4, 0.0 } };
        for (int i = 0; i < 8; ++i)
        {
            auto* light = [SCNLight light];
            light.type = SCNLightTypeSpot;
            light.intensity = 2600;
            light.temperature = 2700;
            light.spotInnerAngle = 25;
            light.spotOuterAngle = 60;
            light.attenuationEndDistance = 9;
            light.castsShadow = i < shadowed;
            light.shadowMapSize = CGSizeMake (2048, 2048);
            light.shadowSampleCount = 16;
            light.shadowRadius = 4;
            light.zNear = 0.2;
            light.zFar = 9;
            auto* n = [SCNNode node];
            n.light = light;
            n.position = at (fixtures[i][0], fixtures[i][1], fixtures[i][2]);
            [root addChildNode: n];
            [n lookAt: at (fixtures[i][3], fixtures[i][4], fixtures[i][5])];
        }
        {
            auto image = grain (256, 0.30f, 0.22f, 0.15f, 99);
            scene.lightingEnvironment.contents = (__bridge id) image;
            scene.lightingEnvironment.intensity = 0.6;
            scene.background.contents = [NSColor blackColor];
            CGImageRelease (image);
        }

        auto* cam = [SCNNode node];
        cam.camera = [SCNCamera camera];
        cam.camera.projectionDirection = SCNCameraProjectionDirectionHorizontal;
        cam.camera.zNear = 0.05;
        cam.camera.zFar = 40;
        cam.camera.wantsHDR = YES;
        cam.camera.wantsExposureAdaptation = NO;
        cam.camera.exposureOffset = -1.5;
        cam.camera.screenSpaceAmbientOcclusionIntensity = 1.0;
        cam.camera.screenSpaceAmbientOcclusionRadius = 0.25;
        [root addChildNode: cam];

        const View home { 0.0, 0.45, 1.50, 0, -7, 18 }, guitar1 { -1.25, 1.95, 1.50, 39, -15, 24 };
        [SCNTransaction flush];
        const long triangles = trianglesOf (root);

        // --- the target: an IOSurface the GPU draws into and the CPU can read with no copy
        NSDictionary* props = @{ (id) kIOSurfaceWidth: @(W), (id) kIOSurfaceHeight: @(H), (id) kIOSurfaceBytesPerElement: @4,
                                 (id) kIOSurfacePixelFormat: @((uint32_t) 'BGRA') };
        IOSurfaceRef surface = IOSurfaceCreate ((__bridge CFDictionaryRef) props);
        auto* td = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat: MTLPixelFormatBGRA8Unorm_sRGB width: (NSUInteger) W height: (NSUInteger) H mipmapped: NO];
        td.usage = MTLTextureUsageRenderTarget | MTLTextureUsageShaderRead;
        td.storageMode = MTLStorageModeShared;
        id<MTLTexture> target = [device newTextureWithDescriptor: td iosurface: surface plane: 0];

        id<MTLTexture> multi = nil;
        if (msaa > 1)
        {
            auto* md = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat: MTLPixelFormatBGRA8Unorm_sRGB width: (NSUInteger) W height: (NSUInteger) H mipmapped: NO];
            md.textureType = MTLTextureType2DMultisample;
            md.sampleCount = (NSUInteger) msaa;
            md.usage = MTLTextureUsageRenderTarget;
            md.storageMode = MTLStorageModeMemoryless;
            multi = [device newTextureWithDescriptor: md];
        }

        auto* renderer = [SCNRenderer rendererWithDevice: device options: nil];
        renderer.scene = scene;
        renderer.pointOfView = cam;
        id<MTLCommandQueue> queue = [device newCommandQueue];

        auto space = CGColorSpaceCreateWithName (kCGColorSpaceSRGB), p3 = CGColorSpaceCreateWithName (kCGColorSpaceDisplayP3);
        auto same = CGBitmapContextCreate (nullptr, (size_t) W, (size_t) H, 8, (size_t) W * 4, space, (uint32_t) kCGBitmapByteOrder32Little | (uint32_t) kCGImageAlphaPremultipliedFirst);
        auto other = CGBitmapContextCreate (nullptr, (size_t) W, (size_t) H, 8, (size_t) W * 4, p3, (uint32_t) kCGBitmapByteOrder32Little | (uint32_t) kCGImageAlphaPremultipliedFirst);

        auto surfaceImage = [&]
        {
            auto provider = CGDataProviderCreateWithData (nullptr, IOSurfaceGetBaseAddress (surface), IOSurfaceGetBytesPerRow (surface) * (size_t) H, nullptr);
            auto image = CGImageCreate ((size_t) W, (size_t) H, 8, 32, IOSurfaceGetBytesPerRow (surface), space,
                                        (CGBitmapInfo) kCGBitmapByteOrder32Little | (CGBitmapInfo) kCGImageAlphaNoneSkipFirst, provider, nullptr, false, kCGRenderingIntentDefault);
            CGDataProviderRelease (provider);
            return image;
        };

        const double loadedFootprint = footprintMB();
        std::vector<double> gpu, asked, blitSame, blitOther;
        double first = 0, cpu0 = 0, t0all = 0;
        const int perMove = 36;   // 0.6 s at 60 frames a second

        for (int f = 0; f < frames; ++f)
        {
            @autoreleasepool
            {
                if (f == 10) { cpu0 = cpuSeconds(); t0all = now(); }
                const int leg = f / perMove;
                const double t = (double) (f % perMove) / (perMove - 1);
                aim (cam, leg % 2 ? guitar1 : home, leg % 2 ? home : guitar1, t);
                [SCNTransaction flush];   // no run loop here: without this the renderer keeps drawing the camera where it first was

                auto* pass = [MTLRenderPassDescriptor renderPassDescriptor];
                pass.colorAttachments[0].loadAction = MTLLoadActionClear;
                pass.colorAttachments[0].clearColor = MTLClearColorMake (0, 0, 0, 1);
                if (multi != nil)
                {
                    pass.colorAttachments[0].texture = multi;
                    pass.colorAttachments[0].resolveTexture = target;
                    pass.colorAttachments[0].storeAction = MTLStoreActionMultisampleResolve;
                }
                else
                {
                    pass.colorAttachments[0].texture = target;
                    pass.colorAttachments[0].storeAction = MTLStoreActionStore;
                }

                const double t0 = now();
                id<MTLCommandBuffer> cb = [queue commandBuffer];
                [renderer renderAtTime: (CFTimeInterval) f / 60.0 viewport: CGRectMake (0, 0, W, H) commandBuffer: cb passDescriptor: pass];
                [cb commit];
                [cb waitUntilCompleted];
                const double t1 = now();

                IOSurfaceLock (surface, kIOSurfaceLockReadOnly, nullptr);
                auto image = surfaceImage();
                const double b0 = now();
                CGContextDrawImage (same, CGRectMake (0, 0, W, H), image);
                const double b1 = now();
                CGContextDrawImage (other, CGRectMake (0, 0, W, H), image);
                const double b2 = now();
                CGImageRelease (image);
                IOSurfaceUnlock (surface, kIOSurfaceLockReadOnly, nullptr);

                if (f == 0) first = (t1 - t0) * 1000.0;
                if (f >= 10)
                {
                    gpu.push_back ((cb.GPUEndTime - cb.GPUStartTime) * 1000.0);
                    asked.push_back ((t1 - t0) * 1000.0);
                    blitSame.push_back ((b1 - b0) * 1000.0);
                    blitOther.push_back ((b2 - b1) * 1000.0);
                }
            }
        }

        const double cpuPerFrame = (cpuSeconds() - cpu0) * 1000.0 / std::max (1, frames - 10);
        const double elapsed = now() - t0all;
        const auto g = statsOf (gpu), w = statsOf (asked), s = statsOf (blitSame), o = statsOf (blitOther);

        printf ("size %dx%d  triangles %ld  shadowed lights %d of 8  msaa %d  frames %d\n", W, H, triangles, shadowed, msaa, frames);
        printf ("first frame %.1f ms (shaders and textures made)\n", first);
        printf ("gpu ms      median %.2f  p95 %.2f  worst %.2f\n", g.median, g.p95, g.worst);
        printf ("ask-to-picture ms  median %.2f  p95 %.2f  worst %.2f\n", w.median, w.p95, w.worst);
        printf ("CoreGraphics draw of the picture, same colour space ms  median %.2f  p95 %.2f  worst %.2f\n", s.median, s.p95, s.worst);
        printf ("CoreGraphics draw of the picture, sRGB into Display P3 ms  median %.2f  p95 %.2f  worst %.2f\n", o.median, o.p95, o.worst);
        printf ("cpu ms per frame, all threads of this process, the two draws included: %.2f  (frames per second run flat out: %.0f)\n", cpuPerFrame, (frames - 10) / elapsed);
        printf ("footprint MB: start %.0f, scene built %.0f, after the frames %.0f\n", startFootprint, loadedFootprint, footprintMB());

        if (png != nil)
        {
            IOSurfaceLock (surface, kIOSurfaceLockReadOnly, nullptr);
            auto image = surfaceImage();
            auto dest = CGImageDestinationCreateWithURL ((__bridge CFURLRef) [NSURL fileURLWithPath: png], CFSTR ("public.png"), 1, nullptr);
            CGImageDestinationAddImage (dest, image, nullptr);
            CGImageDestinationFinalize (dest);
            CFRelease (dest);
            CGImageRelease (image);
            IOSurfaceUnlock (surface, kIOSurfaceLockReadOnly, nullptr);
        }

        CGContextRelease (same);
        CGContextRelease (other);
        CGColorSpaceRelease (space);
        CGColorSpaceRelease (p3);
        CFRelease (surface);
    }
    return 0;
}
