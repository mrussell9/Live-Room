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
        p.subject = std::sqrt (dx * dx + dy * dy + dz * dz);
        p.closeUp = c[@"closeUp"] != nil ? [c[@"closeUp"] doubleValue] : (std::strncmp (name, "pedal", 5) == 0 ? 1.0 : 0.0);
        for (NSArray* b in c[@"keep"])
            if ([b isKindOfClass: [NSArray class]] && b.count == 6)
                p.keep.push_back ({ [b[0] doubleValue], [b[1] doubleValue], [b[2] doubleValue], [b[3] doubleValue], [b[4] doubleValue], [b[5] doubleValue] });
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
        // STAGE_LIVE_POSE="x y z  tx ty tz  lensMm closeUp": a camera given outright (where it stands, what it looks at), in
        // place of a named view: for a pedal's close-up worked out from boards.json (Tests/stage_live_boards.py)
        if (const char* given = std::getenv ("STAGE_LIVE_POSE"))
        {
            double v[8] = { 0, 0, 1.5, 0, 4, 1, 18, 0 };
            std::sscanf (given, "%lf %lf %lf %lf %lf %lf %lf %lf", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6], &v[7]);
            const double dx = v[3] - v[0], dy = v[4] - v[1], dz = v[5] - v[2];
            first.x = v[0]; first.y = v[1]; first.z = v[2];
            first.heading = std::atan2 (-dx, dy) * 180.0 / M_PI;
            first.pitch = std::atan2 (dz, std::sqrt (dx * dx + dy * dy)) * 180.0 / M_PI;
            first.lensMm = v[6]; first.closeUp = v[7];
            first.subject = std::sqrt (dx * dx + dy * dy + dz * dz);
            first.focusDistance = 0.0;
        }
        else
        if (! poseOf (study, argv[3], first)) { std::printf ("no view called %s\n", argv[3]); return 2; }

        stage::Live::Options o;
        o.folder = argv[1]; o.studyFile = argv[2]; o.width = std::atoi (argv[4]); o.height = std::atoi (argv[5]); o.headless = true;
        stage::Live live (o);
        if (argc > 9) live.setTier (std::atoi (argv[9]));

        // Aids for settling the camera rules and the close-up's light by eye, all as numbers separated by spaces:
        //   STAGE_LIVE_CLOSELIGHT  watts r g b [right up back [reach [cone [size]]]]
        //   STAGE_LIVE_SAFE        left top right bottom (fractions of the picture the interface covers)
        //   STAGE_LIVE_KEEP        boxes (six numbers each) the first view must hold whole;  STAGE_LIVE_KEEP2: the second view's
        //   STAGE_LIVE_KEEPOUT     boxes the camera must not fly through (the kit's stand-in)
        //   STAGE_LIVE_ALONG       "<n> <file prefix>": n pictures along a slow move from the first view to the second
        const auto numbers = [] (const char* name)
        {
            std::vector<double> v;
            if (const char* text = std::getenv (name))
                for (NSString* word in [[NSString stringWithUTF8String: text] componentsSeparatedByCharactersInSet: [NSCharacterSet whitespaceCharacterSet]])
                    if (word.length > 0) v.push_back (word.doubleValue);
            return v;
        };
        const auto boxes = [&numbers] (const char* name)
        {
            std::vector<stage::Box> b;
            const auto v = numbers (name);
            for (size_t i = 0; i + 5 < v.size(); i += 6) b.push_back ({ v[i], v[i + 1], v[i + 2], v[i + 3], v[i + 4], v[i + 5] });
            return b;
        };
        if (const auto v = numbers ("STAGE_LIVE_CLOSELIGHT"); ! v.empty())
        {
            stage::Live::CloseUpLight l;
            l.watts = v[0];
            if (v.size() > 3) { l.r = (float) v[1]; l.g = (float) v[2]; l.b = (float) v[3]; }
            if (v.size() > 6) { l.right = v[4]; l.up = v[5]; l.back = v[6]; }
            if (v.size() > 7) l.reachM = v[7];
            if (v.size() > 8) l.coneDeg = v[8];
            if (v.size() > 9) l.sizeM = v[9];
            live.setCloseUpLight (l);
        }
        if (const auto v = numbers ("STAGE_LIVE_SAFE"); v.size() == 4) live.setSafeArea (v[0], v[1], v[2], v[3]);
        if (const auto b = boxes ("STAGE_LIVE_KEEP"); ! b.empty()) first.keep = b;
        if (const auto b = boxes ("STAGE_LIVE_KEEPOUT"); ! b.empty()) live.setKeepOut (b);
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
        // STAGE_LIVE_AFTERLOAD=1: what the memory does in the seconds after loading, first with no frame drawn, then with a
        // few (is it time or frames that gives the loading buffers back?)
        if (std::getenv ("STAGE_LIVE_AFTERLOAD") != nullptr)
        {
            id<MTLDevice> device = MTLCreateSystemDefaultDevice();
            const auto began = std::chrono::steady_clock::now();
            const auto say = [&] (const char* what)
            {
                task_vm_info_data_t info; mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
                task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count);
                std::printf ("%5.1f s  %-22s footprint %.0f MB, GPU %.0f MB, frames %lld\n", std::chrono::duration<double> (std::chrono::steady_clock::now() - began).count(), what,
                             (double) info.phys_footprint / 1048576.0, (double) device.currentAllocatedSize / 1048576.0, live.stats().frames);
            };
            say ("loaded");
            for (int i = 0; i < 6; ++i) { std::this_thread::sleep_for (std::chrono::milliseconds (500)); say ("at rest"); }
            for (int i = 0; i < 8; ++i) { live.show (first); std::this_thread::sleep_for (std::chrono::milliseconds (250)); say ("after a cut (2 frames)"); }
            for (int i = 0; i < 4; ++i) { std::this_thread::sleep_for (std::chrono::milliseconds (500)); say ("at rest"); }
            return 0;
        }

        // STAGE_LIVE_SESSION="<folder> <seconds at rest>": what a session's memory settles at (plan 9.6). No picture is
        // taken (a picture's read-back buffer is the test's own). Ten moves through STAGE_LIVE_SESSION_VIEWS (names
        // separated by spaces) as the Stage makes them with a player in the band (moves at tier 1, the still at the
        // full tier), two of them with tier 1 held and two with tier 2, then the rest. At each stage the footprint, the
        // GPU's own count and `vmmap --summary` of this process into <folder>/<stage>.txt (Tests/stage_live_memory.py reads them).
        if (const char* session = std::getenv ("STAGE_LIVE_SESSION"))
        {
            NSArray* words = [[NSString stringWithUTF8String: session] componentsSeparatedByString: @" "];
            NSString* folder = words.firstObject;
            const double restSeconds = words.count > 1 ? [words[1] doubleValue] : 120.0;
            [[NSFileManager defaultManager] createDirectoryAtPath: folder withIntermediateDirectories: YES attributes: nil error: nil];
            id<MTLDevice> device = MTLCreateSystemDefaultDevice();
            const auto stage = [&] (const char* name)
            {
                task_vm_info_data_t info; mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
                task_info (mach_task_self(), TASK_VM_INFO, (task_info_t) &info, &count);
                std::printf ("stage %s: footprint %.1f MB, highest so far %.1f MB, GPU by Metal's count %.1f MB\n", name,
                             (double) info.phys_footprint / 1048576.0, (double) info.ledger_phys_footprint_peak / 1048576.0, (double) device.currentAllocatedSize / 1048576.0);
                std::fflush (stdout);
                std::system ([[NSString stringWithFormat: @"vmmap --summary %d > '%@/%s.txt' 2>/dev/null", (int) getpid(), folder, name] UTF8String]);
            };
            std::vector<std::string> views;
            const char* named = std::getenv ("STAGE_LIVE_SESSION_VIEWS");
            for (NSString* word in [[NSString stringWithUTF8String: named != nullptr ? named : "guitar1 pedal_od1 guitar1 home p_drums home p_guitar1 p_bass p_vocals home"] componentsSeparatedByString: @" "])
                if (word.length > 0) views.push_back (word.UTF8String);
            live.setMovesCheaply (std::getenv ("STAGE_LIVE_SESSION_FULLMOVES") == nullptr);
            std::this_thread::sleep_for (std::chrono::milliseconds (1000));
            stage ("1_loaded");
            const int tiers[10] = { 0, 0, 0, 0, 1, 1, 2, 2, 0, 0 };
            int cuts = 0;
            for (int i = 0; i < 10; ++i)
            {
                stage::Pose to;
                const auto& name = views[(size_t) i % views.size()];
                if (! poseOf (study, name.c_str(), to)) { std::printf ("no view called %s\n", name.c_str()); return 2; }
                live.setTier (tiers[i]);
                live.moveTo (to, 1.2);
                std::this_thread::sleep_for (std::chrono::milliseconds (60));
                wait ([&] { return ! live.moving(); }, 8.0);
                cuts += live.stats().routeClear ? 0 : 1;
                std::this_thread::sleep_for (std::chrono::milliseconds (800));      // (the still and its extras arriving)
                if (i == 3) stage ("2_after_four_moves");
            }
            std::this_thread::sleep_for (std::chrono::milliseconds (1000));
            stage ("3_after_ten_moves");
            const auto framesBefore = live.stats().frames;
            wait ([] { return false; }, restSeconds);
            stage ("4_after_the_rest");
            const auto t = live.stats();
            std::printf ("session: %d of 10 moves were cuts; %lld frames drawn in the rest; %lld frames in all; %d x %d; load %.0f ms\n",
                         cuts, t.frames - framesBefore, t.frames, t.width, t.height, t.loadMs);
            for (const auto& n : t.notes) if (n.find ("target") != std::string::npos || n.find ("warmed") != std::string::npos) std::printf ("note: %s\n", n.c_str());
            if (const char* hold = std::getenv ("STAGE_LIVE_HOLD"))     // (for heap or malloc_history from outside)
            {
                std::fprintf (stderr, "holding %d\n", (int) getpid()); std::fflush (stderr);
                wait ([] { return false; }, std::atof (hold));
            }
            return 0;
        }

        live.shot (argv[6]);
        const bool wrote = wait ([&] { return live.shotsWritten() >= 1; }, 20.0);

        auto s = live.stats();
        std::printf ("{\"wrote\": %s, \"loadMs\": %.0f, \"triangles\": %lld, \"objects\": %d, \"lights\": %d, \"shadowed\": %d, \"width\": %d, \"height\": %d, \"tier\": %d",
                     wrote ? "true" : "false", s.loadMs, s.triangles, s.renderables, s.lights, s.shadowedLights, s.width, s.height, s.tier);

        std::printf (", \"lensMm\": %.2f, \"rigWhole\": %s", s.lensMm, s.rigWhole ? "true" : "false");
        std::printf (", \"placed\": {");
        for (size_t i = 0; i < s.placed.size(); ++i)
            std::printf ("%s\"%s\": [%.3f, %.3f, %.3f, %.3f, %.3f, %.3f]", i ? ", " : "", s.placed[i].first.c_str(), s.placed[i].second.x0, s.placed[i].second.y0, s.placed[i].second.z0,
                         s.placed[i].second.x1, s.placed[i].second.y1, s.placed[i].second.z1);
        std::printf ("}");

        if (const auto v = numbers ("STAGE_LIVE_ALONG"); argc > 7 && ! v.empty() && poseOf (study, argv[7], second))
        {
            // pictures along the move, taken while it runs slowly (the engine writes the frame it has just drawn)
            if (const auto b = boxes ("STAGE_LIVE_KEEP2"); ! b.empty()) second.keep = b;
            if (const auto d = numbers ("STAGE_LIVE_SUBJECT2"); ! d.empty()) second.subject = d[0];     // (metres to what the second view looks at, for a study view that does not say)
            NSArray* words = [[NSString stringWithUTF8String: std::getenv ("STAGE_LIVE_ALONG")] componentsSeparatedByString: @" "];
            const int n = std::max (2, (int) v[0]);
            const double seconds = 2.0 * n;
            live.moveTo (second, seconds);
            const auto began = std::chrono::steady_clock::now();
            std::printf (", \"along\": [");
            for (int i = 1; i <= n; ++i)
            {
                // (the last is taken after the move has ended: the view at rest)
                std::this_thread::sleep_until (began + std::chrono::duration_cast<std::chrono::steady_clock::duration> (std::chrono::duration<double> (seconds * i / n + (i == n ? 0.6 : 0.0))));
                const auto before = live.shotsWritten();
                live.shot ([[NSString stringWithFormat: @"%@_%d.png", words.lastObject, i] UTF8String]);
                wait ([&] { return live.shotsWritten() > before; }, 20.0);
                const auto p = live.poseNow();
                std::printf ("%s[%.2f, %.2f, %.2f, %.0f, %.0f]", i > 1 ? ", " : "", p.x, p.y, p.z, p.heading, p.pitch);
            }
            const auto r = live.stats();
            std::printf ("], \"route\": {\"turnDeg\": %.0f, \"liftDeg\": %.0f, \"backOff\": %.2f, \"metres\": %.2f, \"clear\": %s, \"blocked\": %d}",
                         r.routeTurnDeg, r.routeLiftDeg, r.routeBackOff, r.routeMetres, r.routeClear ? "true" : "false", r.routeBlocked);
        }
        else if (argc > 8 && poseOf (study, argv[7], second))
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
