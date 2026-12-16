#include "StagePixels.h"
#include "../StageArtCommon.h"

#if defined (_M_X64) || defined (__x86_64__)
 #include <immintrin.h>
 #define LIVEROOM_PIXELS_SSE2 1   // (every x64 processor has SSE2: no check at run time)
#endif

/*  See StagePixels.h. Every loop here runs on the art's thread (Source/win/StageArtWin.cpp), low priority, or in the
    test aid; none on the audio thread, none on the message thread while a window is up.
*/
namespace stage::pixels
{
namespace
{
double lanczos3 (double x)
{
    x = std::abs (x);

    if (x < 1.0e-9)
        return 1.0;

    if (x >= 3.0)
        return 0.0;

    const auto px = MathConstants<double>::pi * x;
    return 3.0 * std::sin (px) * std::sin (px / 3.0) / (px * px);
}

/*  A sum rounded to a byte's value as std::lround would round it (half away from nought), for what the clamp after it
    keeps: equal for every sum at or above nought, and nought or below for every sum below it. In double, so that a
    float just under a half does not round up; without lround's call, which was a tenth of a picture's time. */
inline int rounded (float v)   { return (int) ((double) v + 0.5); }
}

/*  Each output pixel o is the source sampled at its centre, (o + 0.5 - at) / k - 0.5 in source pixels (k: output
    pixels per source pixel), through a Lanczos 3 window that is 3 / min (k, 1) source pixels wide each way: widened by
    the reduction, so a reduction of 3 averages over every source pixel and nothing shimmers. Source pixels past the
    edge are the edge's (so a flat picture stays flat to its edge), and the whole is then multiplied by how much of the
    output pixel the rectangle `at` covers (so an edge between pixels is soft, as CoreGraphics draws it). */
Axis Axis::make (int outputLength, double at, double length, int sourceLength)
{
    Axis a;
    a.first.assign ((size_t) jmax (0, outputLength), 0);
    a.count.assign ((size_t) jmax (0, outputLength), 0);
    a.offset.assign ((size_t) jmax (0, outputLength), 0);

    if (outputLength <= 0 || sourceLength <= 0 || length <= 0.0)
        return a;

    const auto k = length / (double) sourceLength;
    const auto f = jmin (k, 1.0);
    const auto radius = 3.0 / f;
    a.lowest = sourceLength;
    std::vector<double> w;

    for (int o = 0; o < outputLength; ++o)
    {
        const auto cover = jlimit (0.0, 1.0, jmin ((double) o + 1.0, at + length) - jmax ((double) o, at));

        if (cover <= 0.0)
            continue;

        const auto centre = ((double) o + 0.5 - at) / k - 0.5;
        const auto from = (int) std::ceil (centre - radius), to = (int) std::floor (centre + radius);
        const auto lo = jlimit (0, sourceLength - 1, from), hi = jlimit (0, sourceLength - 1, to);
        w.assign ((size_t) (hi - lo + 1), 0.0);
        auto total = 0.0;

        for (int i = from; i <= to; ++i)
        {
            const auto v = lanczos3 (((double) i - centre) * f);
            total += v;
            w[(size_t) (jlimit (lo, hi, i) - lo)] += v;
        }

        if (std::abs (total) < 1.0e-12)
            continue;

        // (the weights that are nought at either end are left out: at one to one on whole pixels that leaves one)
        int b = 0, e = (int) w.size() - 1;

        while (b < e && std::abs (w[(size_t) b]) < 1.0e-7)   ++b;
        while (e > b && std::abs (w[(size_t) e]) < 1.0e-7)   --e;

        a.first[(size_t) o] = lo + b;
        a.count[(size_t) o] = e - b + 1;
        a.offset[(size_t) o] = (int) a.weights.size();

        for (int i = b; i <= e; ++i)
            a.weights.push_back ((float) (w[(size_t) i] / total * cover));

        a.widest = jmax (a.widest, e - b + 1);
        a.lowest = jmin (a.lowest, lo + b);
        a.highest = jmax (a.highest, lo + e);
    }

    if (a.highest < 0)
        a.lowest = 0;

    return a;
}

namespace
{
template <int CH>
bool scaleWith (Rows& source, const Axis& ax, const Axis& ay, uint8* out, int outW, int outH)
{
    const auto rowBytes = (size_t) outW * CH;
    std::fill (out, out + rowBytes * (size_t) outH, (uint8) 0);

    if (ax.highest < 0 || ay.highest < 0)
        return true;

    // the output columns any source reaches
    int x0 = outW, x1 = 0;

    for (int x = 0; x < outW; ++x)
        if (ax.count[(size_t) x] > 0)
        {
            x0 = jmin (x0, x);
            x1 = x + 1;
        }

    if (! source.begin (ax.lowest, ax.highest + 1, ay.lowest, ay.highest + 1))
        return false;

    // the rows scaled across, as many as one output row needs at most, reused round and round
    const auto ringRows = jmax (1, ay.widest);
    const auto span = (size_t) (x1 - x0) * CH;
    std::vector<float> ring ((size_t) ringRows * span, 0.0f);
    std::vector<float> sum (span);
    auto next = ay.lowest;

    for (int y = 0; y < outH; ++y)
    {
        const auto n = ay.count[(size_t) y];

        if (n == 0)
            continue;

        const auto top = ay.first[(size_t) y], last = top + n - 1;

        for (; next <= last; ++next)
        {
            const auto* src = source.row (next);

            if (src == nullptr)
                return false;

            auto* to = ring.data() + (size_t) (next % ringRows) * span;

            for (int x = x0; x < x1; ++x, to += CH)
            {
                const auto c = ax.count[(size_t) x];
                const auto* wt = ax.weights.data() + ax.offset[(size_t) x];
                const auto* s = src + (size_t) (ax.first[(size_t) x] - ax.lowest) * CH;

               #if LIVEROOM_PIXELS_SSE2
                if constexpr (CH == 4)
                {
                    // the four channels side by side: the same products added in the same order as the loop below,
                    // so the same floats to the last bit. Fused where the program is built for FMA (/arch:AVX2,
                    // CMakeLists.txt), because there the compiler fuses the loop below and the vertical pass too
                    const auto zero = _mm_setzero_si128();
                    auto acc = _mm_setzero_ps();

                    for (int t = 0; t < c; ++t, s += 4)
                    {
                        int four;
                        memcpy (&four, s, 4);
                        const auto px = _mm_unpacklo_epi16 (_mm_unpacklo_epi8 (_mm_cvtsi32_si128 (four), zero), zero);
                       #if defined (__FMA__)
                        acc = _mm_fmadd_ps (_mm_set1_ps (wt[t]), _mm_cvtepi32_ps (px), acc);
                       #else
                        acc = _mm_add_ps (acc, _mm_mul_ps (_mm_set1_ps (wt[t]), _mm_cvtepi32_ps (px)));
                       #endif
                    }

                    _mm_storeu_ps (to, acc);
                    continue;
                }
               #endif

                float acc[CH] = {};

                for (int t = 0; t < c; ++t, s += CH)
                    for (int ch = 0; ch < CH; ++ch)
                        acc[ch] += wt[t] * (float) s[ch];

                for (int ch = 0; ch < CH; ++ch)
                    to[ch] = acc[ch];
            }
        }

        std::fill (sum.begin(), sum.end(), 0.0f);
        const auto* wt = ay.weights.data() + ay.offset[(size_t) y];

        for (int t = 0; t < n; ++t)
        {
            const auto* from = ring.data() + (size_t) ((top + t) % ringRows) * span;
            const auto wv = wt[t];

            for (size_t i = 0; i < span; ++i)
                sum[i] += wv * from[i];
        }

        auto* to = out + (size_t) y * rowBytes + (size_t) x0 * CH;

        for (size_t i = 0; i < span; i += CH)
        {
            if constexpr (CH == 1)
            {
                to[i] = (uint8) jlimit (0, 255, rounded (sum[i]));
            }
            else
            {
                const auto a = jlimit (0, 255, rounded (sum[i + 3]));   // (premultiplied: no colour above its alpha)

                for (int ch = 0; ch < 3; ++ch)
                    to[i + (size_t) ch] = (uint8) jlimit (0, a, rounded (sum[i + (size_t) ch]));

                to[i + 3] = (uint8) a;
            }
        }
    }

    return true;
}
}

bool scale (Rows& source, int sourceW, int sourceH, int channels, uint8* out, int outW, int outH, Rectangle<double> at)
{
    if (outW <= 0 || outH <= 0)
        return true;

    const auto ax = Axis::make (outW, at.getX(), at.getWidth(), sourceW);
    const auto ay = Axis::make (outH, at.getY(), at.getHeight(), sourceH);
    return channels == 1 ? scaleWith<1> (source, ax, ay, out, outW, outH)
                         : scaleWith<4> (source, ax, ay, out, outW, outH);
}

void shadowOver (uint8* d, const uint8* s, int n)
{
    for (int i = 0; i < n; ++i, d += 4)
    {
        const int k = 255 - s[i];

        if (k == 255)
            continue;

        d[0] = (uint8) times (d[0], k);
        d[1] = (uint8) times (d[1], k);
        d[2] = (uint8) times (d[2], k);
        d[3] = (uint8) (s[i] + times (d[3], k));
    }
}

void over (uint8* d, const uint8* s, int n)
{
    for (int i = 0; i < n; ++i, d += 4, s += 4)
    {
        const int a = s[3];

        if (a == 0)
            continue;

        if (a == 255)
        {
            memcpy (d, s, 4);
            continue;
        }

        const auto k = 255 - a;

        for (int ch = 0; ch < 4; ++ch)
            d[ch] = (uint8) (s[ch] + times (d[ch], k));
    }
}

void fadedOver (uint8* d, const uint8* s, int n, double darkness)
{
    // the Mac's colour for it, (0.04, 0.04, 0.05) as B, G, R: StageArt.cpp, build
    const double colour[3] = { 0.05 * 255.0, 0.04 * 255.0, 0.04 * 255.0 };

    for (int i = 0; i < n; ++i, d += 4, s += 4)
    {
        const int a = s[3];

        if (a == 0)
            continue;

        uint8 dark[4];

        for (int ch = 0; ch < 3; ++ch)
            dark[ch] = (uint8) jlimit (0, a, (int) std::lround ((double) s[ch] * (1.0 - darkness) + colour[ch] * (double) a / 255.0 * darkness));

        dark[3] = (uint8) a;
        over (d, dark, 1);
    }
}

/*  The same answer as the shared stage::ring (Source/StageArtCommon.cpp), byte for byte, in a few passes in place of
    one look at every point of the pen for every pixel outside: a pixel outside is on the ring when, on some row dy
    away, an inside pixel lies within the pen's half-width on that row, and each row's nearest inside pixel to the left
    or right is found once for all the rows that ask. */
std::vector<uint8> ring (const std::vector<uint8>& a, int w, int h, int r, int threshold)
{
    std::vector<uint8> out ((size_t) jmax (0, w * h), 0);

    if (w <= 0 || h <= 0)
        return out;

    // the pen's half-width on each row from -r to r (a round pen: dx x dx + dy x dy <= r x r + r), -1 where it has none
    std::vector<int> half ((size_t) (2 * r + 1), -1);

    for (int dy = -r; dy <= r; ++dy)
        for (int dx = r; dx >= 0; --dx)
            if (dx * dx + dy * dy <= r * r + r)
            {
                half[(size_t) (dy + r)] = dx;
                break;
            }

    // each pixel's distance along its row to the nearest inside pixel, at most r + 1
    const auto far = jmin (255, r + 1);
    std::vector<uint8> near ((size_t) (w * h));

    for (int y = 0; y < h; ++y)
    {
        const auto* in = a.data() + (size_t) y * (size_t) w;
        auto* d = near.data() + (size_t) y * (size_t) w;
        auto last = far;

        for (int x = 0; x < w; ++x)
        {
            last = in[x] > threshold ? 0 : jmin (far, last + 1);
            d[x] = (uint8) last;
        }

        last = far;

        for (int x = w - 1; x >= 0; --x)
        {
            last = d[x] == 0 ? 0 : jmin (far, last + 1);
            d[x] = (uint8) jmin ((int) d[x], last);
        }
    }

    for (int y = 0; y < h; ++y)
    {
        const auto* mine = near.data() + (size_t) y * (size_t) w;
        auto* o = out.data() + (size_t) y * (size_t) w;

        for (int dy = -r; dy <= r; ++dy)
        {
            const auto ny = y + dy, reach = half[(size_t) (dy + r)];

            if (ny < 0 || ny >= h || reach < 0)
                continue;

            const auto* other = near.data() + (size_t) ny * (size_t) w;

            for (int x = 0; x < w; ++x)
                if (other[x] <= reach && mine[x] != 0)
                    o[x] = 255;
        }
    }

    return out;
}

void channelOf (const uint8* bgra, uint8* out, int n, int channel)
{
    for (int i = 0; i < n; ++i)
        out[i] = bgra[(size_t) i * 4 + (size_t) channel];
}

//==============================================================================
String runTests (const File& report)
{
    Array<var> checks;
    auto failed = 0;

    const auto check = [&] (const String& what, bool ok, var figures = {})
    {
        auto* o = new DynamicObject();
        o->setProperty ("check", what);
        o->setProperty ("ok", ok);

        if (! figures.isVoid())
            o->setProperty ("figures", figures);

        checks.add (var (o));
        failed += ok ? 0 : 1;
    };

    Random random (12345);

    // 1. a picture scaled to its own size, on whole pixels, comes back byte for byte (four channels and one)
    for (const int ch : { 4, 1 })
    {
        const int w = 37, h = 23;
        std::vector<uint8> src ((size_t) (w * h * ch)), dst (src.size());

        for (size_t i = 0; i < src.size(); i += (size_t) ch)
        {
            const auto a = (uint8) random.nextInt (256);
            src[i + (size_t) (ch - 1)] = a;

            for (int c = 0; c < ch - 1; ++c)
                src[i + (size_t) c] = (uint8) random.nextInt (a + 1);
        }

        scale (src.data(), w, h, ch, dst.data(), w, h, { 0.0, 0.0, (double) w, (double) h });
        check (String (ch) + " channel(s): the same size comes back byte for byte", src == dst);
    }

    // 2. a flat colour stays flat, edge to edge, at every reduction from 1 to 5 (and a little enlargement)
    for (const double r : { 1.0, 1.25, 1.5, 2.0, 2.5, 3.0, 4.0, 5.0, 0.8 })
    {
        const int w = 300, h = 200;
        const uint8 colour[4] = { 40, 120, 200, 255 };
        std::vector<uint8> src ((size_t) (w * h * 4));

        for (size_t i = 0; i < src.size(); i += 4)
            memcpy (src.data() + i, colour, 4);

        const auto ow = (int) std::floor (w / r), oh = (int) std::floor (h / r);
        std::vector<uint8> dst ((size_t) (ow * oh * 4));
        scale (src.data(), w, h, 4, dst.data(), ow, oh, { 0.0, 0.0, (double) ow, (double) oh });
        auto worst = 0;

        for (size_t i = 0; i < dst.size(); ++i)
            worst = jmax (worst, std::abs ((int) dst[i] - (int) colour[i % 4]));

        check ("a flat colour stays flat at a reduction of " + String (r), worst == 0, worst);
    }

    // 3. a one-pixel line stays where it is (no half-pixel shift) at reductions 1 to 5: its centre of weight lands at
    //    the line's centre in output pixels, (50 + 0.5) / r, and the line keeps its whole weight. (On a grey ground, so
    //    that Lanczos' small dips beside the line are not cut off at black and counted as weight.)
    for (const double r : { 1.0, 1.5, 2.0, 3.0, 4.0, 5.0 })
    {
        const int w = 101, h = 8, ground = 64;
        std::vector<uint8> src ((size_t) (w * h), (uint8) ground);

        for (int y = 0; y < h; ++y)
            src[(size_t) (y * w + 50)] = 255;

        const auto ow = (int) std::ceil (w / r);
        std::vector<uint8> dst ((size_t) (ow * h));
        scale (src.data(), w, h, 1, dst.data(), ow, h, { 0.0, 0.0, w / r, (double) h });
        double mass = 0.0, moment = 0.0;

        for (int x = 0; x < ow - 1; ++x)   // (the last column is only partly covered: the ground fades there)
        {
            const auto v = (double) dst[(size_t) (4 * ow + x)] - ground;
            mass += v;
            moment += v * ((double) x + 0.5);
        }

        const auto centre = mass > 0.0 ? moment / mass : 0.0, wanted = 50.5 / r, weight = mass / (255.0 - ground) * r;
        auto* f = new DynamicObject();
        f->setProperty ("centre", centre);
        f->setProperty ("wanted", wanted);
        f->setProperty ("weight", weight);
        check ("a one-pixel line stays centred at a reduction of " + String (r),
               std::abs (centre - wanted) < 0.05 && std::abs (weight - 1.0) < 0.05, var (f));
    }

    // 4. the three blends on known values (premultiplied B, G, R, A; (x x y + 127) / 255)
    {
        uint8 d[4] = { 100, 150, 200, 255 };
        const uint8 s[1] = { 128 };
        shadowOver (d, s, 1);
        check ("shadow 128 over (100, 150, 200, 255) is (50, 75, 100, 255)", d[0] == 50 && d[1] == 75 && d[2] == 100 && d[3] == 255,
               Array<var> { d[0], d[1], d[2], d[3] });
    }
    {
        uint8 d[4] = { 200, 200, 200, 255 };
        const uint8 s[4] = { 10, 20, 30, 128 };
        over (d, s, 1);
        check ("(10, 20, 30, 128) over (200, 200, 200, 255) is (110, 120, 130, 255)", d[0] == 110 && d[1] == 120 && d[2] == 130 && d[3] == 255,
               Array<var> { d[0], d[1], d[2], d[3] });
    }
    {
        uint8 d[4] = { 0, 0, 0, 255 };
        const uint8 s[4] = { 255, 255, 255, 255 };
        fadedOver (d, s, 1, 0.6);   // white faded: 255 x 0.4 + (0.05 or 0.04) x 255 x 0.6
        check ("white faded by 0.6 is (110, 108, 108, 255)", d[0] == 110 && d[1] == 108 && d[2] == 108 && d[3] == 255,
               Array<var> { d[0], d[1], d[2], d[3] });
    }
    {
        uint8 d[4] = { 7, 8, 9, 255 };
        const uint8 s[4] = { 0, 0, 0, 0 };
        over (d, s, 1);
        check ("nothing over a pixel leaves it", d[0] == 7 && d[1] == 8 && d[2] == 9 && d[3] == 255);
    }

    // 5. the ring gives what the shared stage::ring gives, byte for byte: blobs, lines, single points and pixels at
    //    the edges, at every pen from 1 to 6
    for (int r = 1; r <= 6; ++r)
    {
        const int w = 97, h = 61;
        std::vector<uint8> a ((size_t) (w * h), 0);

        for (int blob = 0; blob < 7; ++blob)
        {
            const auto cx = random.nextInt (w), cy = random.nextInt (h), rad = 1 + random.nextInt (12);

            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x)
                    if ((x - cx) * (x - cx) + (y - cy) * (y - cy) <= rad * rad)
                        a[(size_t) (y * w + x)] = (uint8) (90 + random.nextInt (166));
        }

        for (int dot = 0; dot < 40; ++dot)
            a[(size_t) random.nextInt (w * h)] = (uint8) random.nextInt (256);

        for (int x = 0; x < w; ++x)
            a[(size_t) x] = (uint8) (x % 3 == 0 ? 255 : 0);   // (the top edge)

        for (int y = 0; y < h; ++y)
            a[(size_t) (y * w + w - 1)] = (uint8) (y % 5 == 0 ? 200 : 0);   // (the right edge)

        const auto shared = stage::ring (a, w, h, r, 100), mine = ring (a, w, h, r, 100);
        auto differ = 0;

        for (size_t i = 0; i < shared.size(); ++i)
            differ += shared[i] != mine[i] ? 1 : 0;

        check ("the ring with a pen of " + String (r) + " is the shared ring's, byte for byte", differ == 0, differ);
    }

    // 6. the scaler's sums rounded as lround rounds them, over every reduction of a random picture (four channels):
    //    the same bytes as a plain loop of lround
    {
        const int w = 211, h = 97;
        std::vector<uint8> src ((size_t) (w * h * 4));

        for (size_t i = 0; i < src.size(); i += 4)
        {
            const auto al = (uint8) random.nextInt (256);
            src[i + 3] = al;

            for (int c = 0; c < 3; ++c)
                src[i + (size_t) c] = (uint8) random.nextInt (al + 1);
        }

        auto worst = 0;

        for (const double r : { 1.37, 1.75, 2.6 })
        {
            const auto ow = (int) std::ceil (w / r), oh = (int) std::ceil (h / r);
            const juce::Rectangle<double> at (0.3, 0.2, w / r, h / r);
            std::vector<uint8> dst ((size_t) (ow * oh * 4));
            scale (src.data(), w, h, 4, dst.data(), ow, oh, at);

            // the plain loop: each sum in double from the same float weights, in the same order
            const auto ax = Axis::make (ow, at.getX(), at.getWidth(), w), ay = Axis::make (oh, at.getY(), at.getHeight(), h);

            for (int y = 0; y < oh; ++y)
                for (int x = 0; x < ow; ++x)
                {
                    if (ax.count[(size_t) x] == 0 || ay.count[(size_t) y] == 0)
                        continue;

                    float acc[4] = {};

                    for (int ty = 0; ty < ay.count[(size_t) y]; ++ty)
                    {
                        float row[4] = {};
                        const auto sy = ay.first[(size_t) y] + ty;

                        for (int tx = 0; tx < ax.count[(size_t) x]; ++tx)
                            for (int c = 0; c < 4; ++c)
                                row[c] += ax.weights[(size_t) (ax.offset[(size_t) x] + tx)] * (float) src[((size_t) sy * (size_t) w + (size_t) (ax.first[(size_t) x] + tx)) * 4 + (size_t) c];

                        for (int c = 0; c < 4; ++c)
                            acc[c] += ay.weights[(size_t) (ay.offset[(size_t) y] + ty)] * row[c];
                    }

                    const auto al = jlimit (0, 255, (int) std::lround (acc[3]));

                    for (int c = 0; c < 4; ++c)
                    {
                        const auto want = c == 3 ? al : jlimit (0, al, (int) std::lround (acc[c]));
                        worst = jmax (worst, std::abs (want - (int) dst[((size_t) y * (size_t) ow + (size_t) x) * 4 + (size_t) c]));
                    }
                }
        }

        check ("the scaler's bytes are a plain loop's with lround, at reductions 1.37, 1.75 and 2.6", worst == 0, worst);
    }

    auto* root = new DynamicObject();
    root->setProperty ("checks", checks);
    root->setProperty ("failed", failed);

    if (! report.replaceWithText (JSON::toString (var (root))))
        return "could not write " + report.getFullPathName();

    return failed == 0 ? String() : String (failed) + " checks failed";
}
}
