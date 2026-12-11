// A model of what the Stage's two rooms do to memory when they take turns, with nothing of Live Room or JUCE in it:
// CoreGraphics, the two real plates and a picture per room. It is how the growth of 2026-12-11 was found
// (docs/stage-photoreal-plan.md 10.3) and why a finished picture is kept in mapped memory (MappedPixels in
// Source/StageArt.cpp). Not a test of the app: Tests/stage_rooms.py is that. It makes no sound and opens no window.
//
//   clang++ -std=c++17 -O1 Tests/stage_picture_memory_model.mm -framework Foundation -framework CoreGraphics -framework ImageIO -o /tmp/model
//   /tmp/model <the repo's folder> <visits> [flags]
//
// Each visit to a room: the plate drawn by ImageIO and CoreGraphics into a mapped base, a new picture (the base copied
// in, something drawn on it), the picture before let go, the base unmapped (the room rests). Flags:
//   (none)  the picture from malloc, as JUCE's own image has it          m  the picture mapped by us
//   n       no picture at all (the plate draw alone)                     2  the sizes of a 1440 x 900 Retina window, not 5K
//   P       each picture painted as JUCE paints its own image: a copy of the pixels for CoreGraphics, through malloc
//   p       each picture painted through a CGImage over its own bytes    t  each room on a thread of its own
//   j       a second bitmap context on each picture, as JUCE keeps       s  a pause between visits
//
// Measured on macOS 26 (Darwin 25.6), an M-series MacBook Air, thirty visits to each room, footprint over the start:
//   5K sizes (3840 x 1858 and 3099 x 1500):  malloc +454 MB (level from about the twentieth visit; all of it still there after both
//   close)   n +4 MB   m +49 MB (the two pictures; +4 after both close)   P +530 MB   mp +97 MB (the pictures and the
//   50 MB window it paints into)
//   2880 sizes:  malloc +50 MB   m +35 MB
// Threads and the second context change nothing. What vmmap and leaks showed in the app itself: the blocks left behind
// are in the allocator's zone for memory the system may empty (CoreGraphics' buffers for drawing an image, referred to
// from its image cache), but in address ranges first made for a picture from malloc, where they cannot be emptied.
#import <Foundation/Foundation.h>
#import <CoreGraphics/CoreGraphics.h>
#import <ImageIO/ImageIO.h>
#include <mach/mach.h>
#include <sys/mman.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <thread>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <string>

static double footprintMB()
{
    task_vm_info_data_t info; mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count);
    return (double) info.phys_footprint / 1048576.0;
}

static CGImageRef openImage (const char* path)
{
    CFURLRef url = CFURLCreateFromFileSystemRepresentation (nullptr, (const UInt8*) path, (CFIndex) strlen (path), false);
    CGImageSourceRef source = CGImageSourceCreateWithURL (url, nullptr);
    CFRelease (url);
    const void* keys[] = { kCGImageSourceShouldCache };
    const void* values[] = { kCFBooleanFalse };
    CFDictionaryRef options = CFDictionaryCreate (nullptr, keys, values, 1, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    CGImageRef image = CGImageSourceCreateImageAtIndex (source, 0, options);
    CFRelease (options); CFRelease (source);
    CGColorSpaceRef space = CGColorSpaceCreateWithName (kCGColorSpaceSRGB);
    if (CGImageRef same = CGImageCreateCopyWithColorSpace (image, space)) { CGImageRelease (image); image = same; }
    CFRelease (space);
    return image;
}

struct Room
{
    const char* plate; int W, H; double x, y, w, h;
    void* picture = nullptr; CGContextRef juce = nullptr;   // the frame's
    bool J = false, C = true; int kind = 0;   // the picture: 0 malloc, 1 mapped, 2 none
    size_t pictureSize = 0;

    void visit()
    {
        CGColorSpaceRef space = CGColorSpaceCreateWithName (kCGColorSpaceSRGB);
        const CGBitmapInfo flags = (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little;
        const size_t baseSize = (size_t) W * (size_t) H * 4;
        void* base = mmap (nullptr, baseSize, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
        {
            CGContextRef context = CGBitmapContextCreate (base, (size_t) W, (size_t) H, 8, (size_t) W * 4, space, flags);
            CGImageRef image = openImage (plate);
            CGContextSetRGBFillColor (context, 0.1, 0.1, 0.1, 1.0);
            CGContextFillRect (context, CGRectMake (0, 0, W, H));
            CGContextSetInterpolationQuality (context, kCGInterpolationHigh);
            CGContextDrawImage (context, CGRectMake (x, H - (y + h), w, h), image);
            CGImageRelease (image);
            CGContextRelease (context);
        }
        const size_t freshSize = (size_t) W * 4 * (size_t) (H + 1);
        if (kind == 2) { munmap (base, baseSize); CFRelease (space); return; }
        void* fresh = kind == 1 ? mmap (nullptr, freshSize, PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0) : malloc (freshSize);
        CGContextRef freshJuce = J ? CGBitmapContextCreate (fresh, (size_t) W, (size_t) H, 8, (size_t) W * 4, space, flags) : nullptr;
        if (C) memcpy (fresh, base, baseSize);
        {
            CGContextRef into = CGBitmapContextCreate (fresh, (size_t) W, (size_t) H, 8, (size_t) W * 4, space, flags);
            CGContextSetRGBFillColor (into, 0, 0, 0, 0.3);
            CGContextFillRect (into, CGRectMake (100, 100, 300, 300));
            CGContextRelease (into);
        }
        if (juce != nullptr) CGContextRelease (juce);
        drop();
        picture = fresh; juce = freshJuce; pictureSize = freshSize;
        munmap (base, baseSize);   // (the room rests before the other is asked: the frame's picture stays)
        CFRelease (space);
    }
    CGImageRef shown = nullptr; int paint = 0;   // 0 no painting, 1 JUCE's way (a CFData copy of the pixels), 2 over the bytes themselves
    static CGContextRef backing() { static CGContextRef c = nullptr; if (c == nullptr) { CGColorSpaceRef sp = CGColorSpaceCreateWithName (kCGColorSpaceSRGB); c = CGBitmapContextCreate (nullptr, 5120, 2880, 8, 5120 * 4, sp, (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little); CFRelease (sp); } return c; }
    void painted()
    {
        if (paint == 0 || picture == nullptr) return;
        if (shown == nullptr)
        {
            CGColorSpaceRef sp = CGColorSpaceCreateWithName (kCGColorSpaceSRGB);
            CGDataProviderRef provider;
            if (paint == 1) { CFDataRef d = CFDataCreate (nullptr, (const UInt8*) picture, (CFIndex) pictureSize); provider = CGDataProviderCreateWithCFData (d); CFRelease (d); }
            else            provider = CGDataProviderCreateWithData (nullptr, picture, (size_t) W * 4 * (size_t) H, nullptr);
            shown = CGImageCreate ((size_t) W, (size_t) H, 8, 32, (size_t) W * 4, sp, (CGBitmapInfo) kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little, provider, nullptr, true, kCGRenderingIntentDefault);
            CGDataProviderRelease (provider); CFRelease (sp);
        }
        for (int i = 0; i < 3; ++i) { CGContextSetInterpolationQuality (backing(), kCGInterpolationMedium); CGContextDrawImage (backing(), CGRectMake (0, 201 + i * 0.5, 5120, 2478), shown); }
    }
    void drop() { if (shown != nullptr) { CGImageRelease (shown); shown = nullptr; } if (picture == nullptr) return; if (kind == 1) munmap (picture, pictureSize); else free (picture); picture = nullptr; }
    void close() { if (juce != nullptr) CGContextRelease (juce); drop(); juce = nullptr; }
};

// a thread that lives as long as its room and runs what it is handed (as an Art's thread does)
struct Worker
{
    std::thread t; std::mutex m; std::condition_variable cv; std::function<void()> job; bool done = true, quit = false;
    Worker() : t ([this] { for (;;) { std::function<void()> j; { std::unique_lock<std::mutex> l (m); cv.wait (l, [this] { return job || quit; }); if (quit) return; j = std::move (job); job = nullptr; } j(); { std::lock_guard<std::mutex> l (m); done = true; } cv.notify_all(); } }) {}
    void run (std::function<void()> j) { { std::lock_guard<std::mutex> l (m); job = std::move (j); done = false; } cv.notify_all(); std::unique_lock<std::mutex> l (m); cv.wait (l, [this] { return done; }); }
    ~Worker() { { std::lock_guard<std::mutex> l (m); quit = true; } cv.notify_all(); t.join(); }
};

int main (int argc, char** argv)
{
    if (argc < 3) { printf ("model <the repo's folder> <visits> [flags]\n"); return 1; }
    const std::string repo = argv[1];
    const int visits = atoi (argv[2]);
    const char* flags = argc > 3 ? argv[3] : "";
    const bool T = strchr (flags, 't'), J = strchr (flags, 'j'), S = strchr (flags, 's'), small = strchr (flags, '2');
    const std::string livePlateFile = repo + "/Assets/stage/catalogue/plate.png", live75File = repo + "/Assets/stage/catalogue/plate@75.png",
                      eqPlateFile = repo + "/Assets/stage/equipment/plate.png";
    const char* livePlate = livePlateFile.c_str();
    const char* live75 = live75File.c_str();
    const char* eqPlate = eqPlateFile.c_str();
    Room live { livePlate, 3840, 1858, -1080, -909.885, 6000, 3600 };
    Room eq   { eqPlate, 3099, 1500, 109.47, -150, 2879.97, 1799.98 };
    if (small) { live = Room { live75, 2880, 1398, -810, -684.9, 4500, 2700 }; eq = Room { eqPlate, 2880, 1398, 96.0, -139.8, 2688.0, 1680.0 }; }
    live.J = eq.J = J;
    live.kind = eq.kind = strchr (flags, 'm') ? 1 : strchr (flags, 'n') ? 2 : 0;
    live.C = eq.C = ! strchr (flags, 'x');
    live.paint = eq.paint = strchr (flags, 'P') ? 1 : strchr (flags, 'p') ? 2 : 0;
    const double start = footprintMB();
    printf ("flags '%s': %s, %s\n", flags, T ? "each room on its own thread" : "one thread", J ? "a second context on each picture" : "no second context"); printf ("   painting: %s\n", live.paint == 1 ? "as JUCE does for its own image (a copy of the pixels for CoreGraphics)" : live.paint == 2 ? "a CGImage over the bytes themselves" : "none"); printf ("   the picture: %s\n", live.kind == 1 ? "mapped by us" : live.kind == 2 ? "none (the plate draw alone)" : "from malloc");
    {
        Worker a, b;
        auto on = [&] (Worker& w, Room& r) { if (T) w.run ([&r] { r.visit(); }); else r.visit(); r.painted(); if (S) usleep (300000); };
        on (a, live);
        for (int i = 1; i <= visits; ++i)
        {
            on (b, eq); on (a, live);
            if (i <= 2 || i % 5 == 0) printf ("   after %2d visits to each: %+7.1f MB\n", i, footprintMB() - start);
        }
        live.close(); eq.close();
    }
    usleep (1000000);
    printf ("   both closed, a second later: %+7.1f MB\n", footprintMB() - start);
    return 0;
}
