#pragma once

#include <JuceHeader.h>
#include "StageLive.h"

/*  WHERE THINGS ARE IN THE PICTURE (docs/stage-photoreal-plan.md 9.4 and 9.7; Design/03-stage.md R3, R6).

    The arithmetic between the room and the screen: a point of the room to a point of the room area (for tags, labels,
    outlines of what can be clicked), a point of the room area to a ray into the room (for pointing), the safe area, and
    the lens that keeps a player's entire rig inside it. Everything here is pure: no engine, no Engine, no frame drawn,
    no thread. Message thread. Tested by table (`--test-stage-scene`, Tests/stage_scene.py).

    Room coordinates are the study's: metres, x across, y into the room from the open end, z up. The room area's are
    points from its top left, y down, as JUCE's.

    The engine draws with a lens and a shift of its own making. The overlay is only right if they are these: the same
    formula on both sides, or one of them told by the other (what the Stage needs from StageLive, asked of the architect). */
namespace stage::scene
{

struct Vec
{
    double x = 0.0, y = 0.0, z = 0.0;

    Vec operator+ (Vec o) const       { return { x + o.x, y + o.y, z + o.z }; }
    Vec operator- (Vec o) const       { return { x - o.x, y - o.y, z - o.z }; }
    Vec operator* (double k) const    { return { x * k, y * k, z * k }; }
    double dot (Vec o) const          { return x * o.x + y * o.y + z * o.z; }
    double length() const             { return std::sqrt (dot (*this)); }
};

struct Ray { Vec from, along; };              // along: one metre long

/** An upright box in the room, its sides along the walls. */
struct Bounds
{
    Vec lo, hi;

    Vec corner (int i) const          { return { (i & 1) != 0 ? hi.x : lo.x, (i & 2) != 0 ? hi.y : lo.y, (i & 4) != 0 ? hi.z : lo.z }; }
    static Bounds around (const std::vector<Vec>&);
};

/** What the interface covers of the room area at its edges, in points: the same at every size and at all three levels (R3). */
struct Insets
{
    double top = 44.0, bottom = 36.0, side = 16.0;

    Rectangle<double> safe (double w, double h) const    { return { side, top, jmax (0.0, w - 2.0 * side), jmax (0.0, h - top - bottom) }; }
};

/** A camera looking at a room area of a given size: all that is needed to go between the two. */
struct Eye
{
    Pose pose;                                // its lens is the one in use (fit may have widened the view's own)
    double w = 1440.0, h = 682.0;             // the room area, in points
    double shiftX = 0.0, shiftY = 0.0;        // where the point looked at is put, in -1..1 from the middle (right and up)

    Vec forward() const;
    Vec right() const;                        // always level: the horizon never tilts
    Vec up() const;

    struct Spot { Point<double> at; double depth = 0.0; };          // depth: metres along the way it looks
    std::optional<Spot> project (Vec) const;  // none: beside or behind the camera (nearer than 5 cm in front of it)
    Ray through (Point<double>) const;
    double pointsPerMetre (Vec) const;        // how large a metre facing the camera is there; 0 behind it

    /** The box on the screen that holds these points; none if one of them is behind the camera. */
    std::optional<Rectangle<double>> bounds (const std::vector<Vec>&) const;
};

struct Fitted
{
    Eye eye;
    bool whole = true;                        // false: something to keep is behind the camera, or does not fit at the widest lens
};

/** The view at this size of room area: the point looked at in the middle of the safe area, and the view's own lens, or as
    much wider as it takes to have every box of `keep` inside the safe area (never wider than widestMm). The camera
    stays where it is and nothing is cropped. */
Fitted fit (const Pose&, const std::vector<Bounds>& keep, double w, double h, Insets = {}, double widestMm = 14.0);

}
