/*  The live room's look test, without the app (docs/stage-photoreal-plan.md 9.2 and 9.11).

    Draws the exported room with the same engine code the app uses (Source/StageLive.mm), with no window, no JUCE and no
    audio, from one of the study's views, and writes what the engine drew as a PNG, to be put beside the Cycles picture
    of the same view. Also times a move between two views.

    Build (from the repo; Filament in third_party/filament, see plan 9.1):
      F=third_party/filament/v1.81.1/filament
      clang++ -std=c++20 -O2 -fno-rtti -I Source -I $F/include Tests/stage_live_shot.mm Source/StageLive.mm -o "$TMPDIR/liveroom-tests/stage_live_shot" \
          -L $F/lib/arm64 $(cat Tests/stage_live_libs.txt) \
          -framework Foundation -framework AppKit -framework Metal -framework QuartzCore -framework CoreVideo -framework IOKit \
          -framework CoreGraphics -framework ImageIO -framework UniformTypeIdentifiers -framework OpenGL -framework IOSurface
    Run:
      stage_live_shot <folder> <study.json> <view> <width> <height> <out.png> [<second view> <seconds> <tier>]  */

#import <Metal/Metal.h>
#include <mach/mach.h>
#include <unistd.h>
#include "StageLive.h"
#import <Foundation/Foundation.h>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <thread>

static bool poseOf (NSDictionary* study, const char* name, stage::Pose& p)
{
    NSDictionary* v = study[@"views"][[NSString stringWithUTF8String: name]];
    if (NSDictionary* c = study[@"cameras"][[NSString stringWithUTF8String: name]]; [c isKindOfClass: [NSDictionary class]])   // the export's cameras.json
    {
        NSArray* at = c[@"position"]; NSArray* to = c[@"target"];
        p.x = [at[0] doubleValue]; p.y = [at[1] doubleValue]; p.z = [at[2] doubleValue];
        const double dx = [to[0] doubleValue] - p.x, dy = [to[1] doubleValue] - p.y, dz = [to[2] doubleValue] - p.z;
        p.heading = std::atan2 (-dx, dy) * 180.0 / M_PI;
        p.pitch = std::atan2 (dz, std::sqrt (dx * dx + dy * dy)) * 180.0 / M_PI;
        p.lensMm = [c[@"lensMm"] doubleValue];
        NSNumber* stop = [c[@"fStop"] isKindOfClass: [NSNumber class]] ? c[@"fStop"] : nil;     // (the export writes null for "everything sharp")
        p.focusDistance = stop.doubleValue > 0.0 ? [c[@"focusDistance"] doubleValue] : 0.0;
        p.fStop = stop != nil ? stop.doubleValue : 4.0;
        return true;
    }
    if (! [v isKindOfClass: [NSDictionary class]]) return false;
    NSArray* pos = v[@"pos"];
    p.x = [pos[0] doubleValue]; p.y = [pos[1] doubleValue]; p.z = [pos[2] doubleValue];
    p.heading = [v[@"heading"] doubleValue]; p.pitch = [v[@"pitch"] doubleValue]; p.lensMm = [v[@"lens"] doubleValue];
    if (NSArray* f = v[@"focus"])
    {
        const double dx = [f[0] doubleValue] - p.x, dy = [f[1] doubleValue] - p.y, dz = [f[2] doubleValue] - p.z;
        p.focusDistance = std::sqrt (dx * dx + dy * dy + dz * dz);
        p.fStop = v[@"fstop"] != nil ? [v[@"fstop"] doubleValue] : 4.0;
    }
    return true;
}

int main (int argc, char** argv)
{
    @autoreleasepool
    {
        if (argc < 7) { std::printf ("stage_live_shot <folder> <study.json> <view> <width> <height> <out.png> [<second view> <seconds> <tier>]\n"); return 2; }
        NSMutableDictionary* study = [[NSJSONSerialization JSONObjectWithData: [NSData dataWithContentsOfFile: [NSString stringWithUTF8String: argv[2]]] options: 0 error: nil] mutableCopy];
        if (NSData* cams = [NSData dataWithContentsOfFile: [[NSString stringWithUTF8String: argv[1]] stringByAppendingPathComponent: @"cameras.json"]])
            study[@"cameras"] = [NSJSONSerialization JSONObjectWithData: cams options: 0 error: nil];
        stage::Pose first, second;
        if (! poseOf (study, argv[3], first)) { std::printf ("no view called %s\n", argv[3]); return 2; }

        stage::Live::Options o;
        o.folder = argv[1]; o.studyFile = argv[2]; o.width = std::atoi (argv[4]); o.height = std::atoi (argv[5]); o.headless = true;
        stage::Live live (o);
        if (argc > 9) live.setTier (std::atoi (argv[9]));
        live.show (first);
        const auto wait = [&] (auto done, double seconds)
        {
            for (int i = 0; i < (int) (seconds * 100.0) && ! done(); ++i) std::this_thread::sleep_for (std::chrono::milliseconds (10));
            return done();
        };
        if (! wait ([&] { const auto s = live.stats(); return s.ready || ! s.error.empty(); }, 120.0) || ! live.stats().error.empty())
        {
            std::printf ("did not start: %s\n", live.stats().error.c_str());
            return 1;
        }
        live.shot (argv[6]);
        const bool wrote = wait ([&] { return live.shotsWritten() >= 1; }, 20.0);

        auto s = live.stats();
        std::printf ("{\"wrote\": %s, \"loadMs\": %.0f, \"triangles\": %lld, \"objects\": %d, \"lights\": %d, \"shadowed\": %d, \"width\": %d, \"height\": %d, \"tier\": %d",
                     wrote ? "true" : "false", s.loadMs, s.triangles, s.renderables, s.lights, s.shadowedLights, s.width, s.height, s.tier);

        if (argc > 8 && poseOf (study, argv[7], second))
        {
            const double seconds = std::atof (argv[8]);
            std::this_thread::sleep_for (std::chrono::milliseconds (300));
            const auto restBefore = live.stats().frames;
            std::this_thread::sleep_for (std::chrono::milliseconds (2000));
            const auto restAfter = live.stats().frames;
            live.resetStats();
            for (int leg = 0; leg < 6; ++leg)
            {
                live.moveTo (leg % 2 == 0 ? second : first, seconds);
                std::this_thread::sleep_for (std::chrono::milliseconds (50));
                wait ([&] { return ! live.moving(); }, seconds + 5.0);
                std::this_thread::sleep_for (std::chrono::milliseconds (200));
            }
            s = live.stats();
            std::printf (", \"framesAtRestIn2s\": %lld, \"moveFrames\": %lld, \"frameMs\": {\"median\": %.2f, \"p95\": %.2f, \"worst\": %.2f}, "
                         "\"gpuMs\": {\"median\": %.2f, \"p95\": %.2f, \"worst\": %.2f}, \"intervalMs\": {\"median\": %.2f, \"worst\": %.2f}, \"slowFrames\": %d, \"renderThreadCpuS\": %.2f",
                         restAfter - restBefore, s.framesSinceReset, s.medianFrameMs, s.p95FrameMs, s.worstFrameMs, s.medianGpuMs, s.p95GpuMs, s.worstGpuMs,
                         s.medianIntervalMs, s.worstIntervalMs, s.slowFrames, s.renderThreadCpuSeconds);
        }
        // memory, as Activity Monitor counts it (dirty and compressed pages), now and at its highest; and, for a closer look
        // with vmmap or footprint from outside, the process stays up for STAGE_LIVE_HOLD seconds with its number printed
        {
            task_vm_info_data_t info; mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
            if (task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count) == KERN_SUCCESS)
                std::printf (", \"footprintMB\": %.1f, \"peakFootprintMB\": %.1f", (double) info.phys_footprint / 1048576.0, (double) info.ledger_phys_footprint_peak / 1048576.0);
            // what this process holds on the GPU, by Metal's own count (textures, render targets, buffers)
            if (id<MTLDevice> device = MTLCreateSystemDefaultDevice())
                std::printf (", \"gpuAllocatedMB\": %.1f", (double) device.currentAllocatedSize / 1048576.0);
            if (const char* hold = std::getenv ("STAGE_LIVE_HOLD"))
            {
                std::fprintf (stderr, "holding %d\n", (int) getpid()); std::fflush (stderr);
                wait ([] { return false; }, std::atof (hold));
            }
        }
        std::printf (", \"notes\": [");
        for (size_t i = 0; i < s.notes.size(); ++i) std::printf ("%s\"%s\"", i ? ", " : "", s.notes[i].c_str());
        std::printf ("]}\n");
        return wrote ? 0 : 1;
    }
}
