#include "StageArt.h"

/*  A pedal body tinted in its paint (docs/room-pedals-plan.md section 6, as the stage-artist's trial of 2026-12-15 set
    it: art/floor_pedals_post.py, body_rgba in its "app" mode). Shared by every platform: plain C++ over pixel rows, no
    image library, no system call. Run on the art's own thread (stage::Art), from plain values handed to it. */
namespace stage
{
namespace
{
constexpr double lumR = 0.2126, lumG = 0.7152, lumB = 0.0722;

double decodeSRGB (double c)   { return c <= 0.04045 ? c / 12.92 : std::pow ((c + 0.055) / 1.055, 2.4); }

double encodeSRGB (double x)
{
    x = jlimit (0.0, 1.0, x);
    return x <= 0.0031308 ? x * 12.92 : 1.055 * std::pow (x, 1.0 / 2.4) - 0.055;
}

/** The room's view: the display value (0 to 1) for linear light x, from the catalogue's table (finer steps in the darks). */
double viewed (const Catalogue::Tint& t, double x)
{
    const auto n = (int) t.curve.size();

    if (x <= 0.0)
        return t.curve.front();

    const auto at = std::sqrt (x / (double) t.curveMax) * (double) (n - 1);
    const auto i = (int) std::floor (at);

    if (i >= n - 1)
        return t.curve.back();

    const auto f = at - (double) i;
    return (double) t.curve[(size_t) i] * (1.0 - f) + (double) t.curve[(size_t) i + 1] * f;
}

/** art/stage_grade.py on display values: the neutral grade's white balance, faded towards the highlights, the
    luminance kept. In and out: display values 0 to 1 (sRGB encoded). */
void graded (const Catalogue::Tint& t, double d[3])
{
    double lin[3];

    for (int c = 0; c < 3; ++c)
        lin[c] = decodeSRGB (d[c]);

    const auto before = lin[0] * lumR + lin[1] * lumG + lin[2] * lumB;
    const auto shown = d[0] * lumR + d[1] * lumG + d[2] * lumB;
    const auto span = (double) t.fadeTo - (double) t.fadeFrom;
    auto w = span != 0.0 ? jlimit (0.0, 1.0, ((double) t.fadeTo - shown) / span) : 1.0;
    w = (double) t.high + (1.0 - (double) t.high) * w;

    for (int c = 0; c < 3; ++c)
        lin[c] *= std::pow ((double) t.gain[(size_t) c], w);

    const auto after = lin[0] * lumR + lin[1] * lumG + lin[2] * lumB;
    const auto k = before / jmax (after, 1.0e-9);

    for (int c = 0; c < 3; ++c)
        d[c] = encodeSRGB (lin[c] * k);
}
}

void tintPedal (const Catalogue::Tint& t, const Catalogue::Layer& layer, Colour paint, float paintSheen,
                const uint8* paintLayer, const uint8* parts, uint8* out, int pixels)
{
    if (! t.ok())
    {
        std::memcpy (out, parts, (size_t) pixels * 4);   // (Catalogue::read never lets this happen: the rooms draw no pedals without a tint)
        return;
    }

    double decoded[256];

    for (int i = 0; i < 256; ++i)
        decoded[i] = decodeSRGB (i / 255.0);

    // the paint, lifted so that the dark paints are not lost on the rug, never past white
    const double colour[3] = { jmin (1.0, (double) t.lift * decodeSRGB (paint.getFloatRed())),
                               jmin (1.0, (double) t.lift * decodeSRGB (paint.getFloatGreen())),
                               jmin (1.0, (double) t.lift * decodeSRGB (paint.getFloatBlue())) };
    const auto sheen = (double) paintSheen;

    for (int i = 0; i < pixels; ++i, paintLayer += 4, parts += 4, out += 4)
    {
        const auto cover = paintLayer[3] / 255.0;
        const auto partAlpha = parts[3] / 255.0;
        const auto under = cover * (1.0 - partAlpha);   // how much of the paint is seen through the parts

        if (under <= 0.0)
        {
            std::memcpy (out, parts, 4);
            continue;
        }

        const auto light = decoded[paintLayer[0]] * (double) t.headroom;
        const auto shine = decoded[paintLayer[1]] * (double) t.headroom;
        double d[3];

        for (int c = 0; c < 3; ++c)
        {
            const auto value = colour[c] * light * (double) layer.lightColour[(size_t) c] + sheen * shine * (double) layer.sheenColour[(size_t) c];
            d[c] = viewed (t, value);
        }

        if (t.graded)
            graded (t, d);

        // the parts over the paint, premultiplied: parts + paint x cover x (1 - the parts' alpha); B, G, R, A
        out[0] = (uint8) jlimit (0, 255, roundToInt (parts[0] + 255.0 * d[2] * under));
        out[1] = (uint8) jlimit (0, 255, roundToInt (parts[1] + 255.0 * d[1] * under));
        out[2] = (uint8) jlimit (0, 255, roundToInt (parts[2] + 255.0 * d[0] * under));
        out[3] = (uint8) jlimit (0, 255, roundToInt (255.0 * (partAlpha + under)));
    }
}
}
