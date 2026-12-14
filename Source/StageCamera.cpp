#include "StageCamera.h"

namespace stage::scene
{
static constexpr double nearest = 0.05, film = 18.0;     // metres; half the frame's 36 mm

Bounds Bounds::around (const std::vector<Vec>& points)
{
    if (points.empty())
        return {};

    Bounds b { points.front(), points.front() };

    for (auto& p : points)
    {
        b.lo = { jmin (b.lo.x, p.x), jmin (b.lo.y, p.y), jmin (b.lo.z, p.z) };
        b.hi = { jmax (b.hi.x, p.x), jmax (b.hi.y, p.y), jmax (b.hi.z, p.z) };
    }

    return b;
}

Vec Eye::forward() const
{
    const auto a = degreesToRadians (pose.heading), p = degreesToRadians (pose.pitch);
    return { -std::sin (a) * std::cos (p), std::cos (a) * std::cos (p), std::sin (p) };
}

Vec Eye::right() const
{
    const auto a = degreesToRadians (pose.heading);
    return { std::cos (a), std::sin (a), 0.0 };
}

Vec Eye::up() const
{
    const auto r = right(), f = forward();
    return { r.y * f.z - r.z * f.y, r.z * f.x - r.x * f.z, r.x * f.y - r.y * f.x };
}

std::optional<Eye::Spot> Eye::project (Vec p) const
{
    const auto d = p - Vec { pose.x, pose.y, pose.z };
    const auto depth = d.dot (forward());

    if (depth < nearest || w <= 0.0 || h <= 0.0)
        return {};

    // (the lens covers the width whatever the shape: a point is as many points wide as high)
    const auto scale = w * 0.5 * pose.lensMm / (film * depth);
    return Spot { { w * 0.5 * (1.0 + shiftX) + d.dot (right()) * scale, h * 0.5 * (1.0 - shiftY) - d.dot (up()) * scale }, depth };
}

Ray Eye::through (Point<double> at) const
{
    const auto scale = film / (pose.lensMm * jmax (1.0, w) * 0.5);
    const auto v = forward() + right() * ((at.x - w * 0.5 * (1.0 + shiftX)) * scale) + up() * ((h * 0.5 * (1.0 - shiftY) - at.y) * scale);
    return { { pose.x, pose.y, pose.z }, v * (1.0 / v.length()) };
}

double Eye::pointsPerMetre (Vec p) const
{
    const auto s = project (p);
    return s.has_value() ? w * 0.5 * pose.lensMm / (film * s->depth) : 0.0;
}

std::optional<Rectangle<double>> Eye::bounds (const std::vector<Vec>& points) const
{
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    auto any = false;

    for (auto& p : points)
    {
        const auto s = project (p);

        if (! s.has_value())
            return {};

        x0 = any ? jmin (x0, s->at.x) : s->at.x;   x1 = any ? jmax (x1, s->at.x) : s->at.x;
        y0 = any ? jmin (y0, s->at.y) : s->at.y;   y1 = any ? jmax (y1, s->at.y) : s->at.y;
        any = true;
    }

    return any ? std::optional<Rectangle<double>> ({ x0, y0, x1 - x0, y1 - y0 }) : std::nullopt;
}

Fitted fit (const Pose& view, const std::vector<Bounds>& keep, double w, double h, Insets insets, double widestMm)
{
    Fitted out;
    auto& eye = out.eye;
    eye.pose = view;
    eye.w = w;
    eye.h = h;

    if (w <= 0.0 || h <= 0.0)
        return out;

    const auto safe = insets.safe (w, h);
    eye.shiftX = safe.getCentreX() / (w * 0.5) - 1.0;
    eye.shiftY = 1.0 - safe.getCentreY() / (h * 0.5);

    // how far each corner is from the middle of the safe area, as a share of the way to its edge, per unit of lens
    const auto halfW = jmax (1.0, safe.getWidth() * 0.5), halfH = jmax (1.0, safe.getHeight() * 0.5);
    const auto f = eye.forward(), r = eye.right(), u = eye.up();
    auto most = 0.0;

    for (auto& box : keep)
        for (int i = 0; i < 8; ++i)
        {
            const auto d = box.corner (i) - Vec { view.x, view.y, view.z };
            const auto depth = d.dot (f);

            if (depth < nearest)
            {
                out.whole = false;
                continue;
            }

            const auto scale = w * 0.5 / (film * depth);           // points per metre for a lens of 1 mm
            most = jmax (most, std::abs (d.dot (r)) * scale / halfW, std::abs (d.dot (u)) * scale / halfH);
        }

    if (most * view.lensMm > 1.0)
        eye.pose.lensMm = 1.0 / most;

    if (eye.pose.lensMm < widestMm)
    {
        eye.pose.lensMm = jmin (view.lensMm, widestMm);             // (a view made wider than that on purpose stays as it is)
        out.whole = out.whole && eye.pose.lensMm * most <= 1.0 + 1.0e-9;
    }

    return out;
}

}
