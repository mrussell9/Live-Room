#pragma once

/*  THE LIVE ROOM'S CAMERA RULES (docs/stage-photoreal-plan.md 9.4): where the camera is part of the way through a move,
    which way round it goes, and how wide the lens must be to keep a view's rig whole.

    Plain arithmetic on the study's metres and degrees: no engine, no JUCE, no threads, nothing allocated but the small
    lists it is given. So it can be tested as a table (Tests/stage_live_path.py builds Tests/stage_live_path.cpp against
    this file alone), and the render thread may call it every frame.

    THE MOVE IS AN ORBIT ABOUT THE SUBJECT. A view has a subject: the point it looks at (Pose::subject metres ahead of
    it). During a move the subject goes over from the old view's to the new one's in the first third and stays there, the
    direction of looking turns from the old to the new over the whole move, the distance to the subject goes from the old to the new, and the camera is wherever that puts it:
    subject - direction x distance. Three things follow, which is why it replaced the straight line of 9.11:
      - the subject is in the middle of the picture for the whole move, so nothing is cut off on the way in and the
        camera never stares at the floor or a wall;
      - a view from the other side of something (behind the kit, down on a pedal from the player's side) is reached by
        going round it, not through it or over its top with the picture spinning;
      - the camera's path is a smooth curve by construction, with no waypoints to round off.
    Which way round, how high and how far out is chosen by `route`: the shortest path that stays out of every keep-out
    box (gear with its margin, the kit, the walls). The path flown is the path checked: both are `along`. */

#include "StageLive.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace stage::path
{

inline constexpr double pi = 3.14159265358979323846;

inline Box grown (const Box& b, double by)   { return { b.x0 - by, b.y0 - by, b.z0 - by, b.x1 + by, b.y1 + by, b.z1 + by }; }
inline bool inside (const Box& b, double x, double y, double z)   { return x > b.x0 && x < b.x1 && y > b.y0 && y < b.y1 && z > b.z0 && z < b.z1; }

inline double ease (double t)   { t = std::clamp (t, 0.0, 1.0); return t * t * (3.0 - 2.0 * t); }

/** The unit direction a heading and a pitch look along (heading 0 looks along +y, 90 along -x; pitch negative looks down). */
inline std::array<double, 3> forward (double headingDeg, double pitchDeg)
{
    const auto h = headingDeg * pi / 180.0, p = pitchDeg * pi / 180.0;
    return { -std::sin (h) * std::cos (p), std::cos (h) * std::cos (p), std::sin (p) };
}

/** How far ahead a view's subject is: what the view says, else the floor ahead of it (at most 8 m), else 3 m. */
inline double subjectDistance (const Pose& p)
{
    if (p.subject > 0.0) return p.subject;
    const auto dz = std::sin (p.pitch * pi / 180.0);
    return dz < -0.05 ? std::min (8.0, p.z / -dz) : 3.0;
}

//======================================================================================================================
/** How a move goes round: chosen once when the move starts (route), then flown (along). */
struct Route
{
    double turnDeg = 0.0;       // the whole turn of the heading, signed: the short way or the long way round
    double liftDeg = 0.0;       // looking down this much more steeply in the middle, which carries the camera up and over
    double backOff = 0.0;       // this much further from the subject in the middle, as a fraction
    bool clear = true;          // false: nothing tried stayed out of every box, and this is the least bad
    double length = 0.0;        // metres flown
    int blocked = 0;            // samples of the path inside a box (0 when clear)
    double cost = 0.0;          // what route() chose by
};

inline constexpr double subjectBy = 1.0 / 3.0;      // the part of a move in which the middle of the picture goes over to the new subject

inline double shortTurn (double fromDeg, double toDeg)
{
    auto turn = std::fmod (toDeg - fromDeg, 360.0);
    if (turn > 180.0)  turn -= 360.0;
    if (turn < -180.0) turn += 360.0;
    return turn;
}

/** The pose a fraction t (0 to 1, by the clock; eased here) of the way from a to b by a route. */
inline Pose along (const Pose& a, const Pose& b, const Route& r, double t)
{
    if (t <= 0.0) return a;
    if (t >= 1.0) return b;
    const auto e = ease (t);
    const auto mix = [e] (double from, double to) { return from + (to - from) * e; };
    const auto bulge = std::sin (pi * e);

    const auto da = subjectDistance (a), db = subjectDistance (b);
    const auto fa = forward (a.heading, a.pitch), fb = forward (b.heading, b.pitch);
    // The subject changes in the first third of the move and is then the new view's for the rest of it: the new subject
    // is in the middle of the picture from then on. (Glided over the whole move, the middle of the picture spent the
    // middle of a move down to a pedal on the bare rug between the guitar and the board, and the pedals came in from
    // the top edge at the end: looked at on 2026-12-10.)
    // And the same played backwards on the way out: the old subject is held until the last third. (Changing it at the
    // start of a move out dragged the camera through the kit it was standing behind: the table test, 2026-12-10.)
    // Between two views about as far from their subjects, the subject glides for the whole move.
    const auto in = db < da * 0.8, out = da < db * 0.8;
    const auto es = in ? ease (t / subjectBy) : out ? ease ((t - (1.0 - subjectBy)) / subjectBy) : e;
    const auto glide = [es] (double from, double to) { return from + (to - from) * es; };
    const double sx = glide (a.x + fa[0] * da, b.x + fb[0] * db), sy = glide (a.y + fa[1] * da, b.y + fb[1] * db), sz = glide (a.z + fa[2] * da, b.z + fb[2] * db);

    Pose p = b;
    p.heading = a.heading + r.turnDeg * e;
    p.pitch = std::max (-89.0, mix (a.pitch, b.pitch) - r.liftDeg * bulge);
    const auto distance = std::exp (mix (std::log (da), std::log (db))) * (1.0 + r.backOff * bulge);
    const auto f = forward (p.heading, p.pitch);
    p.x = sx - f[0] * distance;  p.y = sy - f[1] * distance;  p.z = sz - f[2] * distance;
    p.subject = distance;
    p.lensMm = std::exp (mix (std::log (a.lensMm), std::log (b.lensMm)));
    p.shiftX = mix (a.shiftX, b.shiftX);  p.shiftY = mix (a.shiftY, b.shiftY);
    p.closeUp = mix (a.closeUp, b.closeUp);

    // Focus: when either end has a depth of field, the focus stays on the subject (the middle of the picture all the way)
    // and the aperture opens or closes between f/22 and that view's own. Blending two focus distances put the focus a
    // hand's breadth from the lens half way down to a pedal (plan 9.11).
    p.focusDistance = 0.0;
    p.fStop = b.fStop;
    if (a.focusDistance > 0.0 || b.focusDistance > 0.0)
    {
        p.focusDistance = std::max (0.05, distance * (b.focusDistance > 0.0 ? b.focusDistance / db : a.focusDistance / da));
        p.fStop = mix (a.focusDistance > 0.0 && a.fStop > 0.0 ? a.fStop : 22.0, b.focusDistance > 0.0 && b.fStop > 0.0 ? b.fStop : 22.0);
    }
    return p;
}

/** Walks a route and counts where it is inside a keep-out box or outside the room. A box that holds the start may be
    left once, and one that holds the end entered once (a view is often within a box's margin of its own gear); the same
    for a start or an end outside the room's inner box (the whole-room view stands in the open end). */
inline void measure (const Pose& a, const Pose& b, Route& r, const std::vector<Box>& keepOut, const Box& room, int samples = 96)
{
    std::vector<std::array<double, 3>> at ((size_t) samples + 1);
    for (int i = 0; i <= samples; ++i)
    {
        const auto p = along (a, b, r, (double) i / (double) samples);
        at[(size_t) i] = { p.x, p.y, p.z };
    }
    r.length = 0.0;
    for (int i = 1; i <= samples; ++i)
        r.length += std::sqrt (std::pow (at[(size_t) i][0] - at[(size_t) i - 1][0], 2) + std::pow (at[(size_t) i][1] - at[(size_t) i - 1][1], 2) + std::pow (at[(size_t) i][2] - at[(size_t) i - 1][2], 2));

    const auto count = [&] (const std::function<bool (const std::array<double, 3>&)>& bad)
    {
        int first = 0, last = samples;
        while (first <= samples && bad (at[(size_t) first])) ++first;           // (leaving what the start is in)
        while (last > first && bad (at[(size_t) last])) --last;                 // (entering what the end is in)
        int n = 0;
        for (int i = first; i <= last; ++i) n += bad (at[(size_t) i]) ? 1 : 0;
        return n;
    };
    r.blocked = 0;
    for (const auto& box : keepOut) r.blocked += count ([&box] (const std::array<double, 3>& p) { return inside (box, p[0], p[1], p[2]); });
    if (room.x1 > room.x0) r.blocked += count ([&room] (const std::array<double, 3>& p) { return ! inside (room, p[0], p[1], p[2]); });
    r.clear = r.blocked == 0;
}

/** The way round for a move: the cheapest of the short way and the long way, level or lifted, close or backed off,
    that stays out of every box. If none does, the one that is inside for the shortest stretch (clear = false: the
    caller may cut instead of moving). `keepOut` are boxes already grown by their margin; `room` is the space the
    camera may be in (walls and ceiling moved in by the margin), or an empty box for no walls. */
inline Route route (const Pose& a, const Pose& b, const std::vector<Box>& keepOut, const Box& room)
{
    const auto turn = shortTurn (a.heading, b.heading);
    Route best;
    auto have = false;
    for (const auto way : { turn, turn > 0.0 ? turn - 360.0 : turn + 360.0 })
        for (const auto lift : { 0.0, 10.0, 20.0, 30.0, 40.0 })
            for (const auto back : { 0.0, 0.25, 0.5 })
            {
                if (std::abs (way) > 270.0) continue;                           // (more than three quarters of a turn is never the answer)
                Route r;
                r.turnDeg = way; r.liftDeg = lift; r.backOff = back;
                measure (a, b, r, keepOut, room);
                // what a way costs: its metres, more for each degree of lift and each part of backing off (a level, close
                // path is the plain one), and a metre for each half turn of the picture
                r.cost = r.length * (1.0 + lift / 100.0 + back * 0.5) + std::abs (way) / 180.0;
                const auto better = ! have || (r.clear != best.clear ? r.clear : r.clear ? r.cost < best.cost - 1.0e-9
                                                                                          : (r.blocked != best.blocked ? r.blocked < best.blocked : r.cost < best.cost - 1.0e-9));
                if (better) { best = r; have = true; }
            }
    return best;
}

//======================================================================================================================
/** The part of the room area that the interface never covers, as fractions of its width and height taken off each side. */
struct SafeArea { double left = 0.0, top = 0.0, right = 0.0, bottom = 0.0; };

struct Fit
{
    double lensMm = 18.0;           // on the 36 mm wide frame: the view's own, or wider
    double shiftX = 0.0, shiftY = 0.0;  // where the middle of the picture goes, in the screen's -1..1: the middle of the safe area
    bool whole = true;              // false: even the widest lens does not hold everything (or something is behind the camera)
};

/** The lens for a view at a window's shape: the view's own if everything in `keep` is then inside the safe area, else
    as much wider as it takes, down to `widestMm`. The camera does not move and the picture is never cut: the point
    looked at is put in the middle of the safe area (a lens shift) and the field of view opens round it. */
inline Fit fitLens (const Pose& p, const std::vector<Box>& keep, double aspect, const SafeArea& safe, double widestMm = 14.0)
{
    Fit fit;
    fit.lensMm = p.lensMm;
    fit.shiftX = safe.left - safe.right;
    fit.shiftY = safe.bottom - safe.top;
    const auto halfWide = std::max (0.05, 1.0 - safe.left - safe.right), halfHigh = std::max (0.05, 1.0 - safe.top - safe.bottom);

    const auto f = forward (p.heading, p.pitch);
    const auto h = p.heading * pi / 180.0;
    const std::array<double, 3> right { std::cos (h), std::sin (h), 0.0 };
    const std::array<double, 3> up { right[1] * f[2] - right[2] * f[1], right[2] * f[0] - right[0] * f[2], right[0] * f[1] - right[1] * f[0] };

    auto needed = 0.0;              // the tangent of half the horizontal field of view that holds everything
    for (const auto& box : keep)
        for (int corner = 0; corner < 8; ++corner)
        {
            const double x = ((corner & 1) ? box.x1 : box.x0) - p.x, y = ((corner & 2) ? box.y1 : box.y0) - p.y, z = ((corner & 4) ? box.z1 : box.z0) - p.z;
            const auto depth = x * f[0] + y * f[1] + z * f[2];
            if (depth < 0.05) { fit.whole = false; continue; }
            const auto across = (x * right[0] + y * right[1] + z * right[2]) / depth, upward = (x * up[0] + y * up[1] + z * up[2]) / depth;
            needed = std::max ({ needed, std::abs (across) / halfWide, std::abs (upward) * aspect / halfHigh });
        }
    if (needed > 18.0 / p.lensMm) fit.lensMm = 18.0 / needed;
    if (fit.lensMm < widestMm) { fit.lensMm = widestMm; fit.whole = false; }
    return fit;
}

}
