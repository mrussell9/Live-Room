/*  The live room's camera rules as a table (Source/StageLivePath.h; docs/stage-photoreal-plan.md 9.4).
    No engine, no app: built and run by Tests/stage_live_path.py.

    What it holds the rules to:
      - a move starts at the first view and ends exactly at the second;
      - going in to a closer view, from a third of the way the new view's subject is in the middle of the picture, and
        stays there; a move is the same path as the move the other way;
      - the way round stays out of every keep-out box and inside the room, on the path that is flown (every sample);
      - with nothing in the way the camera takes the short way, level;
      - a view's rig is whole inside the safe area at every shape of window: the lens widens, never narrows past the
        view's own, and says so when even the widest does not hold it. */

#include "StageLivePath.h"

#include <cstdio>
#include <string>

using namespace stage;
using namespace stage::path;

static int failures = 0;
static void check (const std::string& what, bool ok, const std::string& detail = {})
{
    std::printf ("%s%s%s%s\n", ok ? "ok    " : "FAIL  ", what.c_str(), detail.empty() ? "" : "   ", detail.c_str());
    if (! ok) ++failures;
}
static std::string num (double v)   { char b[32]; std::snprintf (b, sizeof (b), "%.3f", v); return b; }

static Pose view (double x, double y, double z, double tx, double ty, double tz, double lens)
{
    Pose p;
    p.x = x; p.y = y; p.z = z;
    const double dx = tx - x, dy = ty - y, dz = tz - z;
    p.heading = std::atan2 (-dx, dy) * 180.0 / pi;
    p.pitch = std::atan2 (dz, std::sqrt (dx * dx + dy * dy)) * 180.0 / pi;
    p.subject = std::sqrt (dx * dx + dy * dy + dz * dz);
    p.lensMm = lens;
    return p;
}

/** Where a point falls in the picture (-1..1 each way, the lens shift included), or false if it is behind the camera. */
static bool project (const Pose& p, const Fit& fit, double aspect, double x, double y, double z, double& sx, double& sy)
{
    const auto f = forward (p.heading, p.pitch);
    const auto h = p.heading * pi / 180.0;
    const std::array<double, 3> right { std::cos (h), std::sin (h), 0.0 };
    const std::array<double, 3> up { right[1] * f[2] - right[2] * f[1], right[2] * f[0] - right[0] * f[2], right[0] * f[1] - right[1] * f[0] };
    const double rx = x - p.x, ry = y - p.y, rz = z - p.z;
    const auto depth = rx * f[0] + ry * f[1] + rz * f[2];
    if (depth < 0.05) return false;
    const auto half = 18.0 / fit.lensMm;
    sx = (rx * right[0] + ry * right[1] + rz * right[2]) / depth / half + fit.shiftX;
    sy = (rx * up[0] + ry * up[1] + rz * up[2]) / depth / (half / aspect) + fit.shiftY;
    return true;
}

int main()
{
    // the room of art/stage/study.json (8 x 8.5 x 4 m), its inner box as the engine makes it, and the views of the export
    const Box room { -3.7, 0.3, 0.15, 3.7, 8.2, 2.9 };
    const auto home = view (0.0, 0.45, 1.5, 0.0, 4.4202, 1.0125, 18.0);
    const auto guitar1 = view (-1.25, 1.95, 1.5, -3.6815, 4.9527, 0.4647, 24.0);
    const auto pedal = view (-2.1613, 3.4367, 0.5615, -2.0222, 3.3602, 0.042, 50.0);
    auto drums = Pose {};       // the study's p_drums: behind the kit, looking over it into the room
    drums.x = 0.55; drums.y = 7.55; drums.z = 1.75; drums.heading = 172.0; drums.pitch = -27.0; drums.lensMm = 24.0; drums.subject = 1.9;

    const Box kit { -1.1, 5.1, 0.0, 1.1, 6.9, 1.8 };                                    // the stand-in: the riser with a kit and its stands
    const std::vector<Box> gear { { -2.913, 3.153, 0.0, -2.304, 3.759, 1.176 },         // the Strat on its stand
                                  { -2.398, 2.825, 0.0, -1.756, 3.659, 0.131 },         // the board
                                  { -3.634, 3.841, 0.0, -3.067, 4.485, 0.565 },         // the combo
                                  { -0.992, 2.608, 0.0, -0.408, 3.192, 1.651 } };       // the mic stand
    std::vector<Box> keepOut;
    for (const auto& b : gear) keepOut.push_back (grown (b, 0.3));
    keepOut.push_back (grown (kit, 0.3));

    struct Move { const char* name; Pose a, b; };
    const std::vector<Move> moves { { "whole room -> guitar 1", home, guitar1 }, { "guitar 1 -> whole room", guitar1, home },
                                    { "guitar 1 -> pedal", guitar1, pedal },     { "pedal -> guitar 1", pedal, guitar1 },
                                    { "whole room -> behind the kit", home, drums }, { "behind the kit -> whole room", drums, home },
                                    { "guitar 1 -> behind the kit", guitar1, drums }, { "behind the kit -> guitar 1", drums, guitar1 },
                                    { "guitar 1 -> a view across the room", guitar1, view (1.25, 1.95, 1.5, 3.6815, 4.9527, 0.4647, 24.0) } };
    for (const auto& m : moves)
    {
        const auto r = route (m.a, m.b, keepOut, room);
        const auto name = std::string (m.name);
        const auto said = "turn " + num (r.turnDeg) + ", lift " + num (r.liftDeg) + ", back off " + num (r.backOff) + ", " + num (r.length) + " m";
        check (name + ": a way round that is clear of the gear, the kit and the walls", r.clear, said + (r.clear ? "" : ", " + std::to_string (r.blocked) + " samples inside"));

        const auto start = along (m.a, m.b, r, 0.0), end = along (m.a, m.b, r, 1.0);
        check (name + ": starts at the first view and ends at the second",
               start.x == m.a.x && start.heading == m.a.heading && end.x == m.b.x && end.y == m.b.y && end.z == m.b.z && end.heading == m.b.heading && end.pitch == m.b.pitch && end.lensMm == m.b.lensMm);

        // every sample of the path flown, checked here again without the route's own bookkeeping
        auto inside_ = 0, outside = 0;
        auto worst = 0.0, jump = 0.0;
        const auto fb = forward (m.b.heading, m.b.pitch);
        const double bx = m.b.x + fb[0] * m.b.subject, by = m.b.y + fb[1] * m.b.subject, bz = m.b.z + fb[2] * m.b.subject;
        Pose before = m.a;
        for (int i = 1; i < 400; ++i)
        {
            const auto t = i / 400.0;
            const auto p = along (m.a, m.b, r, t);
            auto in = false;
            for (const auto& box : keepOut)
                if (inside (box, p.x, p.y, p.z) && ! inside (box, m.a.x, m.a.y, m.a.z) && ! inside (box, m.b.x, m.b.y, m.b.z)) in = true;
            inside_ += in ? 1 : 0;
            if (! inside (room, p.x, p.y, p.z) && inside (room, m.a.x, m.a.y, m.a.z) && inside (room, m.b.x, m.b.y, m.b.z)) ++outside;
            if (t >= subjectBy + 0.01 && m.b.subject < m.a.subject * 0.8)
            {
                const auto f = forward (p.heading, p.pitch);
                worst = std::max ({ worst, std::abs (p.x + f[0] * p.subject - bx), std::abs (p.y + f[1] * p.subject - by), std::abs (p.z + f[2] * p.subject - bz) });
            }
            jump = std::max (jump, std::sqrt (std::pow (p.x - before.x, 2) + std::pow (p.y - before.y, 2) + std::pow (p.z - before.z, 2)));
            before = p;
        }
        check (name + ": no sample of the path is inside a box it did not start or end in", inside_ == 0, std::to_string (inside_) + " of 399");
        check (name + ": no sample of the path is outside the room", outside == 0, std::to_string (outside) + " of 399");
        if (m.b.subject < m.a.subject * 0.8)
            check (name + ": going in, from a third of the way the new subject is in the middle of the picture", worst < 1.0e-6, "furthest off " + num (worst) + " m");
        {
            // a move is the move the other way played backwards
            const auto back = route (m.b, m.a, keepOut, room);
            auto apart = 0.0;
            for (int i = 0; i <= 50; ++i)
            {
                const auto p = along (m.a, m.b, r, i / 50.0), q = along (m.b, m.a, back, 1.0 - i / 50.0);
                apart = std::max ({ apart, std::abs (p.x - q.x), std::abs (p.y - q.y), std::abs (p.z - q.z) });
            }
            check (name + ": the way back is the same path", apart < 1.0e-6, "furthest apart " + num (apart) + " m");
        }
        check (name + ": the path has no jump", jump < r.length * 0.012 + 0.01, "longest step " + num (jump) + " m of " + num (r.length));
    }

    // nothing in the way: the short way round, level, no backing off
    {
        const auto r = route (home, guitar1, {}, Box {});
        check ("with nothing in the way the camera takes the short way, level", r.clear && std::abs (r.turnDeg - shortTurn (home.heading, guitar1.heading)) < 1.0e-9 && r.liftDeg == 0.0 && r.backOff == 0.0,
               "turn " + num (r.turnDeg) + ", lift " + num (r.liftDeg));
    }
    // the kit in the way makes a difference: without the box the path to behind the kit passes where the box is
    {
        const auto close = view (0.0, 4.3, 1.4, 0.0, 6.0, 0.9, 24.0);         // (a view from just in front of the riser)
        const auto free = route (close, drums, {}, room);
        Route same = free;
        measure (close, drums, same, { grown (kit, 0.3) }, room);
        const auto round = route (close, drums, { grown (kit, 0.3) }, room);
        check ("to behind the kit, the path chosen with no kit would pass through it, and the one chosen with it does not", ! same.clear && round.clear,
               "without: " + std::to_string (same.blocked) + " samples inside; with: lift " + num (round.liftDeg) + ", back off " + num (round.backOff));
    }
    // a wall in the way: a view pair that cannot go round one side
    {
        const auto left = view (-3.2, 4.0, 1.5, -1.0, 4.0, 1.0, 24.0), right = view (-1.0, 6.5, 1.5, -1.0, 4.0, 1.0, 24.0);
        const auto r = route (left, right, {}, room);
        check ("a move beside a wall stays inside the room", r.clear, "turn " + num (r.turnDeg) + ", lift " + num (r.liftDeg) + ", back off " + num (r.backOff));
    }
    // The rule's known limit: from a close-up straight to a view on the far side of something else there is no way
    // round in one turn. The rule says so, and the engine then cuts (StageLive.mm); the Stage is to go by way of the
    // player's own view (plan 9.4).
    {
        const auto r = route (pedal, drums, keepOut, room);
        check ("from a pedal straight to behind the kit there is no clear way in one turn, and the rule says so", ! r.clear && r.blocked > 0, std::to_string (r.blocked) + " samples inside");
        const auto first = route (pedal, guitar1, keepOut, room), second = route (guitar1, drums, keepOut, room);
        check ("by way of the player's view there is", first.clear && second.clear, num (first.length) + " m and " + num (second.length) + " m");
    }
    // boxed in on every side: said, not hidden
    {
        const std::vector<Box> wall { { -4.0, 3.0, 0.0, 4.0, 3.4, 4.0 } };          // a wall across the whole room between the two views
        const auto r = route (home, drums, wall, room);
        check ("a move with no clear way says so", ! r.clear && r.blocked > 0, std::to_string (r.blocked) + " samples inside");
    }

    //==================================================================================================================
    // the lens that keeps a rig whole
    const std::vector<Box> rig { gear[0], gear[1], gear[2] };
    auto rigView = view (-0.9, 1.6, 1.6, -2.7, 3.7, 0.35, 24.0);       // a view aimed at the middle of the rig (the export's present guitar 1 view is not: see below)
    struct Shape { const char* name; double aspect; SafeArea safe; };
    const std::vector<Shape> shapes { { "16:10", 1.6, {} }, { "16:10 with margins", 1.6, { 0.04, 0.08, 0.04, 0.06 } }, { "4:3 with margins", 4.0 / 3.0, { 0.04, 0.08, 0.04, 0.06 } },
                                      { "16:9 with margins", 16.0 / 9.0, { 0.04, 0.08, 0.04, 0.06 } }, { "21:9 with margins", 21.0 / 9.0, { 0.04, 0.08, 0.04, 0.06 } },
                                      { "16:10, Player settings open (a third covered)", 1.6, { 0.04, 0.08, 0.34, 0.06 } }, { "1:1 with margins", 1.0, { 0.04, 0.08, 0.04, 0.06 } } };
    for (const auto& s : shapes)
    {
        const auto fit = fitLens (rigView, rig, s.aspect, s.safe);
        auto in = true;
        auto furthest = 0.0;
        for (const auto& box : rig)
            for (int corner = 0; corner < 8; ++corner)
            {
                double sx = 0, sy = 0;
                if (! project (rigView, fit, s.aspect, (corner & 1) ? box.x1 : box.x0, (corner & 2) ? box.y1 : box.y0, (corner & 4) ? box.z1 : box.z0, sx, sy)) { in = false; continue; }
                const auto l = -1.0 + 2.0 * s.safe.left, rr = 1.0 - 2.0 * s.safe.right, b = -1.0 + 2.0 * s.safe.bottom, t = 1.0 - 2.0 * s.safe.top;
                if (sx < l - 1.0e-9 || sx > rr + 1.0e-9 || sy < b - 1.0e-9 || sy > t + 1.0e-9) in = false;
                furthest = std::max ({ furthest, sx - rr, l - sx, sy - t, b - sy });
            }
        check (std::string ("the rig is whole inside the safe area at ") + s.name, in && fit.whole, "lens " + num (fit.lensMm) + " mm (the view's own " + num (rigView.lensMm) + "), nearest edge " + num (-furthest));
        check (std::string ("the lens is never narrower than the view's own at ") + s.name, fit.lensMm <= rigView.lensMm + 1.0e-9);
    }
    {
        auto far = rigView; far.lensMm = 16.0;
        const auto fit = fitLens (far, rig, 1.6, {});
        check ("a view that already holds its rig keeps its own lens", fit.lensMm == 16.0 && fit.whole, num (fit.lensMm));
        const auto none = fitLens (rigView, {}, 1.6, { 0.04, 0.08, 0.04, 0.06 });
        check ("a view with nothing to keep keeps its own lens", none.lensMm == rigView.lensMm && none.whole);
    }
    {
        const auto fit = fitLens (guitar1, rig, 1.6, {});
        check ("the export's present guitar 1 view cannot hold its rig even at the widest lens, and says so (the stage-artist's new camera is to)", ! fit.whole && fit.lensMm == 14.0, "lens " + num (fit.lensMm));
    }

    std::printf (failures == 0 ? "\nall passed\n" : "\n%d FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
