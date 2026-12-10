#pragma once

/*  THE LIVE ROOM (docs/stage-photoreal-plan.md section 9; phase L0, the prototype).

    The Stage's room drawn live in 3D: the stage-artist's exported room and gear, a camera that moves between set views,
    a knob that turns. This header is the whole of what the rest of the app may know about it: no engine type appears
    here, and only StageLive.mm includes the engine's headers (Filament, third_party/filament, Apache-2.0), so the
    engine can be changed without touching the Stage.

    Built only when CMake's LIVEROOM_STAGE_LIVE is ON (off by default: the installed app does not contain it), and
    shown only in a test copy started with LIVEROOM_STAGE_LIVE=<folder> (StageLiveView.cpp).

    Threads (docs/realtime-rules.md 3.3):
      - every function here is called on the message thread and returns at once: it leaves the latest wish under a
        short lock and wakes the render thread. Nothing here waits for a frame, a file or the GPU;
      - one render thread owns the engine. It sleeps until something changed, so a room at rest draws no frames;
      - the audio thread never comes near any of this, and nothing here takes a lock the audio thread takes.

    Coordinates are the study's (art/stage/study.json): metres, x across the room, y into it from the open end, z up.
    The exported models are glTF (y up); the conversion happens inside. */

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace stage
{

/** A box in the study's metres. */
struct Box { double x0 = 0, y0 = 0, z0 = 0, x1 = 0, y1 = 0, z1 = 0; };

/** Where the camera is and how it looks, as the study's `views` give it. */
struct Pose
{
    double x = 0.0, y = 0.45, z = 1.5;      // metres
    double heading = 0.0;                   // degrees about z: 0 looks into the room (+y), 90 looks left (-x)
    double pitch = -7.0;                    // degrees, negative looks down
    double lensMm = 18.0;                   // on a 36 mm wide frame, as Blender's camera
    double focusDistance = 0.0;             // metres; 0: everything sharp
    double fStop = 4.0;
    double closeUp = 0.0;                   // 0..1: how much of the close-up's own light this view has (a pedal's view: 1)
    double subject = 0.0;                   // metres from the camera to what the view looks at (a move turns about it); 0: not given
    std::vector<Box> keep;                  // what must be whole inside the safe area at any shape of window (plan 9.4: the rig)
    double shiftX = 0.0, shiftY = 0.0;      // the engine's own: where the middle of the picture is put (the middle of the safe area)
};

/** What the engine has been doing: read by the tests and by the tier rules. All times in milliseconds. */
struct LiveStats
{
    bool ready = false;                     // the room has loaded and a first frame has been drawn
    std::string error;                      // why not, if it could not ("" while fine)
    long long frames = 0;                   // frames drawn since the start
    long long framesSinceReset = 0;
    double lastFrameMs = 0.0, worstFrameMs = 0.0, medianFrameMs = 0.0, p95FrameMs = 0.0;   // on the render thread, ask to handed over
    double medianGpuMs = 0.0, p95GpuMs = 0.0, worstGpuMs = 0.0;                            // on the GPU (0 if the engine does not say)
    double medianIntervalMs = 0.0, worstIntervalMs = 0.0;                                  // between frames, while moving
    int slowFrames = 0;                     // frames that took the render thread over 25 ms to hand to the engine, since the reset (not gaps: see below)
    // Gaps: the time from one frame of a move to the next. A gap can be long with no slow frame: the render thread
    // hands a frame over in under a millisecond, and the frame is late when the engine says "skip this one" (its GPU
    // work is behind) or when the thread itself wakes late.
    int gapsOver25 = 0;                     // gaps over 25 ms since the reset (worstIntervalMs is the longest)
    int skippedFrames = 0;                  // ticks of a move on which the engine said to skip the frame, since the reset
    std::vector<std::string> gaps;          // the first eight gaps over 25 ms, each with what came before it
    bool readable = true;                   // the frames can be read back (shot): a test's need
    double renderThreadCpuSeconds = 0.0;    // the render thread's own CPU time since the start
    double loadMs = 0.0;                    // start to first frame
    long long triangles = 0;
    int renderables = 0, materials = 0, textures = 0, lights = 0, shadowedLights = 0;
    int width = 0, height = 0;              // pixels drawn into
    int tier = 0;
    bool moving = false;
    double lensMm = 0.0;                    // the lens the last frame was drawn with (the view's own, or wider to keep its rig whole)
    bool rigWhole = true;                   // false: the view's `keep` does not fit even at the widest lens
    // the last move's way round (StageLivePath.h): the whole turn, the lift, the backing off, the metres flown, and whether it was clear
    double routeTurnDeg = 0.0, routeLiftDeg = 0.0, routeBackOff = 0.0, routeMetres = 0.0;
    bool routeClear = true;
    int routeBlocked = 0;
    std::vector<std::pair<std::string, Box>> placed;   // each model's box in the room, as placed (the room itself left out)
    std::vector<std::string> notes;         // what was loaded and what was missing, in words
};

class Live
{
public:
    struct Options
    {
        std::string folder;                 // the exported room: live.json and the .glb files it names (or every .glb)
        std::string studyFile;              // art/stage/study.json: the track lights, if live.json does not carry them
        int width = 1440, height = 864;     // pixels, until setSize says otherwise
        bool headless = false;              // no view: frames are drawn only for shot() (the look test)
    };

    explicit Live (const Options&);
    ~Live();                                // stops the render thread and waits for it (message thread; under a second)

    /** The NSView the room is drawn in (an NSView*, layer-backed by a CAMetalLayer). Null when headless. */
    void* nativeView() const;

    void setSize (int widthPx, int heightPx);       // the view's size in pixels
    void show (const Pose&);                        // a cut
    void moveTo (const Pose&, double seconds);      // the render thread runs the clock; a new call takes over from where the camera is
    Pose poseNow() const;
    bool moving() const;

    /** Turns or slides a named part (a knob, a switch): `value` 0..1 as the plugin gives it. The names and how far
        each turns come from the export (live.json `controls`); an unknown name is ignored. */
    void setControl (const std::string& name, float value01);

    /** 0: everything. 1: cheaper (a take is being recorded, or the Mac is warm). 2: cheapest (the audio is late, or hot). */
    void setTier (int);
    /** With players' sound running: a move is drawn at tier 1 whatever the tier set, and the full tier only for the still
        the move ends on, its extras fading in over 0.3 s (plan 9.3; measured in 9.11: the full tier while moving made
        some audio blocks half as long again). */
    void setMovesCheaply (bool);
    /** Tests: every frame from the last tenth of the next move to 22 frames after it, as strip_<n>_tier<t>_arrive<percent>.png. */
    void strip (const std::string& folder);

    /** The close-up's own light (plan 9.5): a soft, near-white lamp that travels with the camera and comes up as the
        camera goes down to a pedal (Pose::closeUp), so that a silver plate reads as silver while the room stays warm
        round it. All of it is data, so that it can be settled on the real board: watts as Blender's, a linear colour,
        where the lamp is from the camera (metres to its right, above it, behind it), how far it reaches and how broad it is. */
    struct CloseUpLight
    {
        double watts = 10.0; float r = 1.0f, g = 0.97f, b = 0.93f;
        double right = 0.0, up = 0.31, back = -0.09;    // (the default is where a plate lying flat mirrors the lamp to the camera of the first pedal view)
        double reachM = 2.5, coneDeg = 100.0;
        double sizeM = 0.4;                             // the lamp is five, at the middle and the corners of a square this wide: a soft box, so that a metal plate has something broad to reflect
    };
    void setCloseUpLight (const CloseUpLight&);

    /** The part of the room area the interface never covers, as fractions taken off each side (plan 9.4). A view's
        `keep` is held inside it: the lens widens, the picture is never cut. */
    void setSafeArea (double left, double top, double right, double bottom);
    /** Boxes the camera must not pass through, beside the placed gear and the walls, which the engine knows itself
        (the kit on its riser until the export carries it). As modelled: the engine adds the 30 cm. */
    void setKeepOut (const std::vector<Box>&);

    /** Writes the next finished frame as a PNG (for the tests: what the engine drew, exactly). */
    void shot (const std::string& pngFile);
    int shotsWritten() const;

    LiveStats stats() const;
    void resetStats();

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};

/** What this process holds on the GPU by Metal's own count, in MB (textures, render targets, buffers; the whole app's, not
    only the room's). A test's figure. Any thread. */
double gpuAllocatedMB();

/** How warm the Mac is: 0 nominal, 1 fair (or Low Power Mode), 2 serious, 3 critical. Any thread. */
int thermalLevel();

/** Puts one of the window's views (an NSView*) just above another: the overlay above the room's view. Message thread. */
void placeAbove (void* nsViewAbove, void* nsViewBelow);

/** A picture of the window a view is in, as the window server has put it together (the Metal view and whatever is over
    it included). A test's aid. False if this macOS will not do it. */
bool captureWindowOf (void* nsView, const std::string& pngFile);

} // namespace stage
