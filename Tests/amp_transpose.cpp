// Tests/amp_transpose.py builds and runs this: Neural Amp Modeler's Transpose (amp::Transposer, Source/AmpTranspose.h,
// docs/nam-plan.md 5c) alone. A program of its own: no Live Room, no JUCE, no audio device, no sound. It makes its own
// signals (sines; plucked strings, chords and a muted riff by Karplus-Strong, the very ones the design check made
// (`git show ce8bf06:docs/transpose-design-check.py`; what it printed is DESIGN_CHECK in amp_transpose.py), random numbers and all), runs them through the transposer and prints what it measured, one JSON row a line.
// What the figures must be is in amp_transpose.py.
//
//   amp_transpose measure               every measurement of 5c.9.1
//   amp_transpose listen <folder>       .wav files for the owner's ears (48 kHz, 24 bit, mono). Nothing is played
//   amp_transpose take <folder> <name> <file.f32>     the same from a dry take (raw 32-bit floats, mono, 48 kHz),
//                                                     which amp_transpose.py makes from a .wav it was given by name
//
// The whole program runs with denormals flushed to zero, as the amp's block does (juce::ScopedNoDenormals).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstring>
#if ! defined (_WIN32)
#include <pthread.h>
#endif
#include <string>
#include <utility>
#include <vector>

#include "AmpTranspose.h"

#if defined (__SSE__)
 #include <xmmintrin.h>
#endif

#if defined (_WIN32)
// WINDOWS (docs/windows-port-plan.md 6.3, step W5): heap calls are counted through the program's imports of the heap's three
// calls (Source/win/HeapCount.h gives the names the lines below use, malloc_logger and pthread_self, and what they stand for).
#include "win/HeapCount.h"
#else
typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
extern malloc_logger_t* malloc_logger;
#endif

namespace
{
const double FS = 48000.0;
const double twoPi = 6.283185307179586476925;
using Sig = std::vector<float>;
using amp::Transposer;

std::atomic<pthread_t> countingThread { nullptr };
std::atomic<long> heapCalls { 0 };

void countHeap (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (countingThread.load (std::memory_order_relaxed) == pthread_self())
        heapCalls.fetch_add (1, std::memory_order_relaxed);
}

void flushDenormals (bool on)
{
   #if defined (__aarch64__)
    uint64_t v;
    __asm__ volatile ("mrs %0, fpcr" : "=r" (v));
    v = on ? (v | (1ull << 24)) : (v & ~(1ull << 24));
    __asm__ volatile ("msr fpcr, %0" : : "r" (v));
   #elif defined (__SSE__)
    _mm_setcsr (on ? (_mm_getcsr() | 0x8040u) : (_mm_getcsr() & ~0x8040u));
   #endif
}

//==============================================================================
// Python's random.Random (seed).uniform, so that the plucked strings are the design check's own, number for number
struct PyRandom
{
    uint32_t mt[624];
    int at = 624;

    explicit PyRandom (uint32_t seed)
    {
        mt[0] = 19650218u;
        for (int i = 1; i < 624; ++i) mt[i] = 1812433253u * (mt[i - 1] ^ (mt[i - 1] >> 30)) + (uint32_t) i;

        int i = 1;
        for (int k = 624; k > 0; --k)
        {
            mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1664525u)) + seed;
            if (++i >= 624) { mt[0] = mt[623]; i = 1; }
        }
        for (int k = 623; k > 0; --k)
        {
            mt[i] = (mt[i] ^ ((mt[i - 1] ^ (mt[i - 1] >> 30)) * 1566083941u)) - (uint32_t) i;
            if (++i >= 624) { mt[0] = mt[623]; i = 1; }
        }
        mt[0] = 0x80000000u;
    }

    uint32_t next()
    {
        if (at >= 624)
        {
            for (int k = 0; k < 624; ++k)
            {
                const uint32_t y = (mt[k] & 0x80000000u) | (mt[(k + 1) % 624] & 0x7fffffffu);
                mt[k] = mt[(k + 397) % 624] ^ (y >> 1) ^ ((y & 1u) ? 0x9908b0dfu : 0u);
            }
            at = 0;
        }
        uint32_t y = mt[at++];
        y ^= y >> 11; y ^= (y << 7) & 0x9d2c5680u; y ^= (y << 15) & 0xefc60000u; y ^= y >> 18;
        return y;
    }

    double uniform (double a, double b)
    {
        const double x = (double) (next() >> 5), y = (double) (next() >> 6);
        return a + (b - a) * ((x * 67108864.0 + y) / 9007199254740992.0);
    }
};

struct Lcg
{
    uint32_t s;
    explicit Lcg (uint32_t seed) : s (seed) {}
    uint32_t next()                 { s = s * 1664525u + 1013904223u; return s >> 8; }
    int below (int n)               { return (int) (next() % (uint32_t) n); }
    float unit()                    { return (float) next() / 8388608.0f - 1.0f; }      // -1..1
};

//==============================================================================
// the signals, as the design check made them (git show ce8bf06:docs/transpose-design-check.py)
std::vector<double> string (double f, int n, uint32_t seed, double keep)
{
    PyRandom rnd (seed);
    const int n0 = (int) (FS / f);
    std::vector<double> buf ((size_t) n0 + 1), out ((size_t) n);
    for (auto& v : buf) v = rnd.uniform (-1.0, 1.0);

    for (int k = 0, i = 0; k < n; ++k)
    {
        const double a = buf[(size_t) i], b = buf[(size_t) ((i + 1) % (n0 + 1))];
        out[(size_t) k] = a;
        buf[(size_t) i] = keep * 0.5 * (a + b);
        i = (i + 1) % (n0 + 1);
    }
    return out;
}

Sig sine (double f, double secs, double level = 0.5)
{
    Sig x ((size_t) (secs * FS));
    for (size_t n = 0; n < x.size(); ++n) x[n] = (float) (level * std::sin (twoPi * f * (double) n / FS));
    return x;
}

Sig pluck (double f, double secs, uint32_t seed = 1)
{
    const auto s = string (f, (int) (secs * FS), seed, 0.996);
    Sig x (s.size());
    for (size_t n = 0; n < x.size(); ++n) x[n] = (float) (0.6 * s[n]);
    return x;
}

Sig chord (const std::vector<double>& fs, double secs)
{
    std::vector<double> sum ((size_t) (secs * FS), 0.0);
    for (size_t k = 0; k < fs.size(); ++k)
    {
        const auto s = string (fs[k], (int) sum.size(), (uint32_t) k + 1, 0.996);
        for (size_t n = 0; n < sum.size(); ++n) sum[n] += 0.6 * s[n];
    }
    Sig x (sum.size());
    for (size_t n = 0; n < x.size(); ++n) x[n] = (float) (sum[n] / (double) fs.size());
    return x;
}

const int riffStep = 6000, riffHits = 10;       // eight palm-muted hits a second

Sig riff (const std::vector<double>& fs)
{
    std::vector<double> x ((size_t) (riffStep * riffHits + 2400), 0.0);
    for (int h = 0; h < riffHits; ++h)
        for (size_t k = 0; k < fs.size(); ++k)
        {
            const auto s = string (fs[k], riffStep, (uint32_t) (7 * h + (int) k), 0.97);
            for (int j = 0; j < riffStep; ++j) x[(size_t) (h * riffStep + j)] += 0.5 * s[(size_t) j] / (double) fs.size();
        }
    return Sig (x.begin(), x.end());
}

const std::vector<double> chordE5 { 82.41, 123.47, 164.81 }, chordA5 { 110.0, 164.81, 220.0 }, chordD5 { 146.83, 220.0, 293.66 };

//==============================================================================
struct Splice { long at; float jump, match; bool forced, quiet; };

struct Run
{
    Sig y;
    std::vector<float> delay;           // the tap's delay after each sample
    std::vector<Splice> splices;
    std::vector<long> attacks;
    Transposer::Counts counts;
    double nearest = 1.0e9;             // the nearest any tap came to the newest sample
    bool samePieces = true;             // the same bits in pieces of 1, of 64, of 32 and of every length from 1 to 64
};

Transposer shifter;     // (one, not on the stack: it holds its ring)

using Changes = std::vector<std::pair<long, int>>;     // at this sample, this many semitones

/** pieces: 1, 32, 64, or 0 for every length from 1 to 64 by a fixed seed. A change inside a piece cuts it there. */
template <typename AfterEach>
void play (const Sig& x, Sig& y, const Changes& changes, int pieces, AfterEach&& after)
{
    y = x;
    Lcg rnd (12345u);
    const long total = (long) x.size();
    size_t c = 0;

    for (long pos = 0; pos < total;)
    {
        while (c < changes.size() && changes[c].first <= pos)
            shifter.setSemitones (changes[c++].second);

        long n = pieces > 0 ? pieces : 1 + rnd.below (64);
        n = std::min (n, total - pos);
        if (c < changes.size() && changes[c].first < pos + n) n = changes[c].first - pos;
        shifter.process (y.data() + pos, (int) n);
        after (pos, n);
        pos += n;
    }
}

void begin (int semitones, double longestMs, bool attack, double rate = FS)
{
    shifter.prepare (rate);
    shifter.setLongestJumpForTest (longestMs);
    shifter.setBackAtAnAttackForTest (attack);
    shifter.setSemitones (semitones);
    shifter.clear();        // (fully on from the first sample, as the design check is)
}

/** A steady shift from the first sample, measured sample by sample; then again in other pieces, to see the same bits. */
Run run (const Sig& x, int semitones, double longestMs = Transposer::longestJumpMs, bool attack = Transposer::backAtAnAttack)
{
    Run r;
    begin (semitones, longestMs, attack);
    r.delay.resize (x.size());
    Transposer::Counts before;

    play (x, r.y, {}, 1, [&] (long pos, long)
    {
        const auto& c = shifter.counts();
        r.delay[(size_t) pos] = (float) shifter.tapDelay();
        r.nearest = std::min (r.nearest, shifter.nearestTap());
        if (c.splices != before.splices) r.splices.push_back ({ pos, c.lastJump, c.lastMatch, c.forced != before.forced, c.quiet != before.quiet });
        if (c.attacks != before.attacks) r.attacks.push_back (pos);
        before = c;
    });

    r.counts = shifter.counts();

    for (int pieces : { 64, 32, 0 })
    {
        Sig again;
        begin (semitones, longestMs, attack);
        play (x, again, {}, pieces, [] (long, long) {});
        r.samePieces = r.samePieces && std::memcmp (again.data(), r.y.data(), again.size() * sizeof (float)) == 0;
    }

    return r;
}

//==============================================================================
// measuring, as the design check measures

/** The strongest frequency near f0 in y[a, b), in cents from f0: within 30 cents, to 0.05 of a cent. */
double peakCents (const Sig& y, double f0, long a, long b)
{
    const long n = b - a;
    std::vector<double> seg ((size_t) n);
    for (long k = 0; k < n; ++k) seg[(size_t) k] = (double) y[(size_t) (a + k)] * (0.5 - 0.5 * std::cos (twoPi * (double) k / (double) (n - 1)));

    const auto power = [&] (double cents)
    {
        const double w = twoPi * f0 * std::pow (2.0, cents / 1200.0) / FS;
        const std::complex<double> turn (std::cos (w), std::sin (w));
        std::complex<double> z (1.0, 0.0), sum (0.0, 0.0);
        for (long k = 0; k < n; ++k) { sum += seg[(size_t) k] * z; z *= turn; }
        return std::norm (sum);
    };

    double best = 0.0, at = 0.0;
    for (int c = -30; c <= 30; ++c) { const double p = power (c); if (p > best) { best = p; at = c; } }
    const double middle = at; best = 0.0;
    for (int k = -20; k <= 20; ++k) { const double c = middle + 0.05 * k, p = power (c); if (p > best) { best = p; at = c; } }
    return at;
}

/** A sine in: how far below the sine everything else in y[a, b) is (the best fit of one sine at f taken out). */
double cleanDb (const Sig& y, double f, long a, long b)
{
    const double w = twoPi * f / FS;
    double cc = 0, ss = 0, cs = 0, yc = 0, ys = 0, total = 0;
    for (long k = 0; k < b - a; ++k)
    {
        const double c = std::cos (w * (double) k), s = std::sin (w * (double) k), v = y[(size_t) (a + k)];
        cc += c * c; ss += s * s; cs += c * s; yc += v * c; ys += v * s; total += v * v;
    }
    const double det = cc * ss - cs * cs, A = (yc * ss - ys * cs) / det, B = (ys * cc - yc * cs) / det;
    double rest = 0;
    for (long k = 0; k < b - a; ++k)
    {
        const double e = (double) y[(size_t) (a + k)] - A * std::cos (w * (double) k) - B * std::sin (w * (double) k);
        rest += e * e;
    }
    return 10.0 * std::log10 (total / std::max (rest, 1.0e-20));
}

struct Window
{
    double least = 0, most = 0, mean = 0, matchMean = 0, matchWorst = 1.0;
    int splices = 0, forced = 0, under09 = 0, quiet = 0;
    std::string jumps;      // the different jumps taken, in samples, rounded
};

Window window (const Run& r, long a, long b)
{
    Window w;
    w.least = 1.0e9;
    double sum = 0;
    for (long k = a; k < b; ++k) { const double d = r.delay[(size_t) k]; w.least = std::min (w.least, d); w.most = std::max (w.most, d); sum += d; }
    w.least /= 48.0; w.most /= 48.0; w.mean = sum / (double) (b - a) / 48.0;

    std::vector<int> seen;
    double matches = 0;
    for (const auto& s : r.splices)
        if (s.at >= a)      // (as the design check: from the window's start to the end of the signal)
        {
            ++w.splices; w.forced += s.forced; w.quiet += s.quiet; w.under09 += s.match < 0.9f;
            matches += s.match; w.matchWorst = std::min (w.matchWorst, (double) s.match);
            const int j = (int) std::lround (s.jump);
            if (std::find (seen.begin(), seen.end(), j) == seen.end()) seen.push_back (j);
        }
    w.matchMean = w.splices > 0 ? matches / w.splices : 1.0;
    std::sort (seen.begin(), seen.end());
    for (size_t i = 0; i < seen.size() && i < 6; ++i) w.jumps += (i ? "," : "") + std::to_string (seen[i]);
    return w;
}

void printRun (const char* test, const char* what, double f, int st, double longestMs, bool attack, const Run& r, const Window& w, const std::string& more = {})
{
    std::printf ("{\"test\":\"%s\",\"what\":\"%s\",\"f\":%.2f,\"st\":%d,\"lmax\":%.0f,\"attack\":%d,\"least\":%.3f,\"most\":%.3f,\"mean\":%.3f,"
                 "\"splices\":%d,\"forced\":%d,\"under09\":%d,\"quiet\":%d,\"matchMean\":%.4f,\"matchWorst\":%.4f,\"jumps\":[%s],"
                 "\"searches\":%ld,\"attacks\":%ld,\"pinned\":%ld,\"nearest\":%.2f,\"samePieces\":%d%s}\n",
                 test, what, f, st, longestMs, (int) attack, w.least, w.most, w.mean, w.splices, w.forced, w.under09, w.quiet, w.matchMean, w.matchWorst,
                 w.jumps.c_str(), r.counts.searches, r.counts.attacks, r.counts.pinned, r.nearest, (int) r.samePieces, more.c_str());
    std::fflush (stdout);
}

std::string num (const char* name, double v, const char* format = "%.3f")
{
    char text[64];
    std::snprintf (text, sizeof (text), format, v);
    return std::string (",\"") + name + "\":" + text;
}

const int shifts[] = { -12, -5, -2, -1, 2, 7, 12 };

//==============================================================================
void measurePitch()
{
    for (const bool attack : { false, true })       // (the design check's figures are without step 8; the amp has it)
    {
        for (const double f : { 82.41, 110.0, 329.63, 987.77 })
            for (const int st : shifts)
            {
                const auto x = sine (f, 1.2);
                const auto r = run (x, st, Transposer::longestJumpMs, attack);
                const double ratio = std::pow (2.0, st / 12.0);
                const long a = (long) (0.5 * FS), b = (long) (1.1 * FS);
                const double cents = peakCents (r.y, f * ratio, a, b);
                printRun ("sine", "sine", f, st, Transposer::longestJumpMs, attack, r, window (r, a, b),
                          num ("cents", cents) + num ("clean", cleanDb (r.y, f * ratio * std::pow (2.0, cents / 1200.0), a, b), "%.1f"));
            }

        for (const double f : { 82.41, 110.0, 146.83, 329.63 })
            for (const int st : shifts)
            {
                const auto x = pluck (f, 1.2);
                const auto r = run (x, st, Transposer::longestJumpMs, attack);
                const long a = (long) (0.3 * FS), b = (long) (0.9 * FS);
                const double cents = peakCents (r.y, f * std::pow (2.0, st / 12.0), a, b) - peakCents (x, f, a, b);
                printRun ("pluck", "pluck", f, st, Transposer::longestJumpMs, attack, r, window (r, a, b), num ("cents", cents));
            }
    }
}

/** The seven shifts above are the plan's; the control will offer all 24. A sine at each. */
void measureEveryShift()
{
    for (int st = -12; st <= 12; ++st)
    {
        if (st == 0) continue;
        const double f = 110.0, ratio = std::pow (2.0, st / 12.0);
        const auto r = run (sine (f, 1.2), st);
        const long a = (long) (0.5 * FS), b = (long) (1.1 * FS);
        const double cents = peakCents (r.y, f * ratio, a, b);
        printRun ("every", "sine", f, st, Transposer::longestJumpMs, true, r, window (r, a, b),
                  num ("cents", cents) + num ("clean", cleanDb (r.y, f * ratio * std::pow (2.0, cents / 1200.0), a, b), "%.1f"));
    }
}

void measureChords()
{
    const std::pair<const char*, const std::vector<double>*> chords[] = { { "E5", &chordE5 }, { "A5", &chordA5 }, { "D5", &chordD5 } };

    for (const bool attack : { false, true })
        for (const auto& c : chords)
            for (const double longest : { 13.0, 25.0 })
                for (const int st : { -5, -2, -1 })
                {
                    const auto x = chord (*c.second, 1.2);
                    const auto r = run (x, st, longest, attack);
                    printRun ("chord", c.first, c.second->front(), st, longest, attack, r, window (r, (long) (0.3 * FS), (long) (0.9 * FS)));
                }
}

/** Noise has no repeat: the longest the tap can ever be behind. And silence: the quiet rule keeps it near. */
void measureFarthest()
{
    Sig noise ((size_t) (2.0 * FS)), silence ((size_t) (1.0 * FS), 0.0f);
    Lcg rnd (99u);
    for (auto& v : noise) v = 0.5f * rnd.unit();

    for (const int st : shifts)
    {
        const auto r = run (noise, st);
        printRun ("farthest", "noise", 0, st, Transposer::longestJumpMs, true, r, window (r, 0, (long) noise.size()));
        const auto q = run (silence, st);
        printRun ("farthest", "silence", 0, st, Transposer::longestJumpMs, true, q, window (q, 0, (long) silence.size()));
    }
}

/** The riff: how late each attack comes out, timed as the design check times it. */
void measureRiff()
{
    const std::pair<const char*, std::vector<double>> riffs[] = { { "E2 single", { 82.41 } }, { "E5 chord", chordE5 }, { "A5 chord", chordA5 }, { "D5 chord", chordD5 } };

    for (const auto& which : riffs)
    {
        const auto x = riff (which.second);

        for (const int st : { -2, -5, 2 })
            for (const bool attack : { false, true })
            {
                const auto r = run (x, st, Transposer::longestJumpMs, attack);
                std::string late = ",\"late\":[";
                double worst = 0;

                for (int h = 1; h < riffHits; ++h)
                {
                    const long t0 = (long) h * riffStep;
                    float peak = 0, before = 0;
                    for (long j = t0; j < t0 + 480; ++j) peak = std::max (peak, std::fabs (x[(size_t) j]));
                    for (long j = t0 - 240; j < t0; ++j) before = std::max (before, std::fabs (r.y[(size_t) j]));
                    const float over = std::max (0.5f * peak, 2.0f * before);
                    long out = -1, in = t0;
                    for (long j = t0; j < t0 + 2400 && out < 0; ++j) if (std::fabs (r.y[(size_t) j]) > over) out = j;
                    while (std::fabs (x[(size_t) in]) <= 0.5f * peak) ++in;
                    char text[32];
                    if (out < 0) std::snprintf (text, sizeof (text), "%snull", h > 1 ? "," : "");
                    else       { std::snprintf (text, sizeof (text), "%s%.2f", h > 1 ? "," : "", (double) (out - in) / 48.0); worst = std::max (worst, (double) (out - in) / 48.0); }
                    late += text;
                }

                printRun ("riff", which.first, which.second.front(), st, Transposer::longestJumpMs, attack, r, window (r, 0, (long) x.size()), late + "]" + num ("worstLate", worst, "%.2f"));
            }
    }
}

//==============================================================================
/** 0 is untouched: the same bits, and not active. */
void measureZero()
{
    Sig x ((size_t) (2.0 * FS));
    Lcg rnd (7u);
    for (size_t n = 0; n < x.size(); ++n) x[n] = 0.4f * rnd.unit() + 0.3f * (float) std::sin (twoPi * 110.0 * (double) n / FS);
    x[100] = -0.0f; x[101] = 1.0e-41f; x[102] = -1.0e-39f; x[103] = 1.0f; x[104] = -1.0f;     // (not touched means not touched)

    bool everActive = false;
    Sig y;
    shifter.prepare (FS);
    play (x, y, {}, 64, [&] (long, long) { everActive = everActive || shifter.active(); });
    const bool same = std::memcmp (x.data(), y.data(), x.size() * sizeof (float)) == 0;
    std::printf ("{\"test\":\"zero\",\"what\":\"at 0 from the first piece\",\"sameBits\":%d,\"everActive\":%d}\n", (int) same, (int) everActive);

    for (const int pieces : { 64, 32, 0 })
        for (const int st : { -5, 7 })
        {
            // -5 (or +7) for half a second, then 0: how long it stays active, and from when the samples are untouched
            const long off = 24000;
            long inactiveAt = -1, touchedLast = -1;
            shifter.prepare (FS);
            play (x, y, { { 0, st }, { off, 0 } }, pieces, [&] (long pos, long n) { if (inactiveAt < 0 && pos >= off && ! shifter.active()) inactiveAt = pos + n; });
            for (long n = off; n < (long) x.size(); ++n)
                if (std::memcmp (&x[(size_t) n], &y[(size_t) n], sizeof (float)) != 0) touchedLast = n;
            bool changed = false;
            for (long n = 4800; n < off && ! changed; ++n) changed = x[(size_t) n] != y[(size_t) n];
            std::printf ("{\"test\":\"zero\",\"what\":\"%d then 0\",\"pieces\":%d,\"lastTouched\":%ld,\"inactiveBy\":%ld,\"activeAtEnd\":%d,\"shiftedBefore\":%d}\n",
                         st, pieces, touchedLast - off, inactiveAt - off, (int) shifter.active(), (int) changed);
        }
    std::fflush (stdout);
}

/** Bad and awkward input: finite, no denormal, no larger than 1.5 times the input's largest. 10 s each. */
void measureNumbers()
{
    const long total = (long) (10.0 * FS);
    Lcg rnd (3u);
    std::vector<std::pair<const char*, Sig>> inputs;
    flushDenormals (false);     // (or the sine at 1e-39 would be made as silence)
    inputs.push_back ({ "silence", Sig ((size_t) total, 0.0f) });
    inputs.push_back ({ "a steady offset", Sig ((size_t) total, 0.5f) });
    inputs.push_back ({ "full-scale square", Sig ((size_t) total) });
    for (long n = 0; n < total; ++n) inputs.back().second[(size_t) n] = (n / 218) % 2 == 0 ? 1.0f : -1.0f;
    inputs.push_back ({ "full-scale noise", Sig ((size_t) total) });
    for (auto& v : inputs.back().second) v = rnd.unit();
    inputs.push_back ({ "a sine at 1e-39", Sig ((size_t) total) });
    for (long n = 0; n < total; ++n) inputs.back().second[(size_t) n] = (float) (1.0e-39 * std::sin (twoPi * 110.0 * (double) n / FS));
    inputs.push_back ({ "noise then silence, each half a second", Sig ((size_t) total) });
    for (long n = 0; n < total; ++n) inputs.back().second[(size_t) n] = (n / 24000) % 2 == 0 ? rnd.unit() : 0.0f;
    flushDenormals (true);

    for (const auto& in : inputs)
        for (const int st : { -12, -2, 12 })
            for (const bool flushed : { true, false })
            {
                if (! flushed && std::strcmp (in.first, "a sine at 1e-39") != 0) continue;     // (told, not ruled: the amp always flushes)
                long notFinite = 0, denormal = 0;
                float largest = 0, largestIn = 0;
                Sig y;
                begin (st, Transposer::longestJumpMs, true);
                flushDenormals (flushed);
                play (in.second, y, {}, 64, [] (long, long) {});
                flushDenormals (false);
                for (const float v : in.second) largestIn = std::max (largestIn, std::fabs (v));
                for (const float v : y)
                {
                    notFinite += ! std::isfinite (v);
                    denormal += std::fpclassify (v) == FP_SUBNORMAL;
                    largest = std::max (largest, std::fabs (v));
                }
                const auto& c = shifter.counts();
                std::printf ("{\"test\":\"numbers\",\"what\":\"%s\",\"st\":%d,\"flushed\":%d,\"notFinite\":%ld,\"denormal\":%ld,\"largest\":%.6g,\"largestIn\":%.6g,"
                             "\"splices\":%ld,\"forced\":%ld,\"quiet\":%ld,\"searches\":%ld,\"pinned\":%ld}\n",
                             in.first, st, (int) flushed, notFinite, denormal, (double) largest, (double) largestIn, c.splices, c.forced, c.quiet, c.searches, c.pinned);
                flushDenormals (true);
            }
    std::fflush (stdout);
}

//==============================================================================
Sig line (double secs, const std::vector<double>& notes, double every, uint32_t seed)
{
    // one note after another, each cut off by the next (5 ms), the way one string is played
    Sig x ((size_t) (secs * FS), 0.0f);
    const long step = (long) (every * FS);
    for (long start = 0, k = 0; start < (long) x.size(); start += step, ++k)
    {
        const auto s = string (notes[(size_t) k % notes.size()], (int) step + 240, seed + (uint32_t) k, 0.996);
        for (long j = 0; j < step + 240 && start + j < (long) x.size(); ++j)
        {
            const double in = j < 24 ? (double) j / 24.0 : 1.0, out = j < step ? 1.0 : 1.0 - (double) (j - step) / 240.0;
            x[(size_t) (start + j)] += (float) (0.5 * s[(size_t) j] * in * out);
        }
    }
    return x;
}

Sig chords (double secs, double every)
{
    Sig x ((size_t) (secs * FS), 0.0f);
    const std::vector<double>* which[] = { &chordE5, &chordA5, &chordD5 };
    const long step = (long) (every * FS);
    for (long start = 0, k = 0; start < (long) x.size(); start += step, ++k)
        for (size_t v = 0; v < 3; ++v)
        {
            const auto s = string ((*which[k % 3])[v], (int) step, (uint32_t) (k * 3 + (long) v + 1), 0.996);
            for (long j = 0; j < step && start + j < (long) x.size(); ++j) x[(size_t) (start + j)] += (float) (0.2 * s[(size_t) j] * std::min (1.0, (double) (step - j) / 240.0));
        }
    return x;
}

/** No heap call on this thread inside prepare, clear, setSemitones or process: every input, the shift changed every 50 ms. */
void measureHeap()
{
    const double secs = 10.0;
    Lcg rnd (5u);
    Sig noise ((size_t) (secs * FS));
    for (auto& v : noise) v = 0.7f * rnd.unit();
    const std::vector<std::pair<const char*, Sig>> inputs { { "sine", sine (110.0, secs) }, { "plucked strings", line (secs, { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 }, 0.5, 40) },
                                                            { "chords", chords (secs, 1.0) }, { "noise", noise }, { "silence", Sig ((size_t) (secs * FS), 0.0f) } };
    long first = -1, total = 0, pieces = 0;

    heapCalls = 0;
    countingThread = pthread_self();
    shifter.prepare (FS);
    shifter.clear();
    countingThread = nullptr;
    const long preparing = heapCalls.load();

    for (const auto& in : inputs)
        for (const int size : { 64, 32, 0 })
        {
            Sig y = in.second;
            Lcg cut (11u), pick (17u);
            long nextChange = 0;

            for (long pos = 0; pos < (long) y.size();)
            {
                const long n = std::min ((long) (size > 0 ? size : 1 + cut.below (64)), (long) y.size() - pos);
                heapCalls = 0;
                countingThread = pthread_self();
                if (pos >= nextChange) { shifter.setSemitones (pick.below (25) - 12); nextChange += 2400; }
                shifter.process (y.data() + pos, (int) n);
                countingThread = nullptr;
                if (first < 0) first = heapCalls.load();
                total += heapCalls.load();
                ++pieces;
                pos += n;
            }
        }

   #if defined (_WIN32)
    long control = 0;   // (Windows: the count's own proof, as the Doubler's: a new and a delete on this thread must be counted, or no 0 above means anything)
    {
        countingThread = pthread_self(); const long before = heapCalls.load();
        { std::vector<float>* v = new std::vector<float> (1000); __asm__ volatile ("" : : "r" (v) : "memory"); delete v; }
        control = heapCalls.load() - before; countingThread = nullptr;
    }
    std::printf ("{\"test\":\"heap\",\"preparing\":%ld,\"firstPiece\":%ld,\"heapCalls\":%ld,\"pieces\":%ld,\"objectBytes\":%zu,\"aNewAndDeleteCounts\":%ld}\n", preparing, first, total, pieces, sizeof (Transposer), control);
   #else
    std::printf ("{\"test\":\"heap\",\"preparing\":%ld,\"firstPiece\":%ld,\"heapCalls\":%ld,\"pieces\":%ld,\"objectBytes\":%zu}\n", preparing, first, total, pieces, sizeof (Transposer));
   #endif
    std::fflush (stdout);
}

/** What a piece of 64 costs: 20 s of each sound at each shift, every piece timed, three times over. */
void measureCost()
{
    const double secs = 20.0;
    Lcg rnd (21u);
    Sig noise ((size_t) (secs * FS));
    for (auto& v : noise) v = 0.5f * rnd.unit();
    const std::vector<std::pair<const char*, Sig>> inputs { { "plucked strings", line (secs, { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 }, 0.5, 60) },
                                                            { "chords", chords (secs, 1.0) }, { "noise", noise } };
    const long pieces = (long) (secs * FS) / 64;
    std::vector<float> micros ((size_t) pieces);

    for (const auto& in : inputs)
        for (const int st : { 0, -1, -5, -12, 12 })
        {
            double meanOfAll = 0, worstOfAll = 0, worstLeast = 1.0e9, high = 0;
            long searches = 0;

            for (int again = 0; again < 3; ++again)
            {
                Sig y = in.second;
                begin (st, Transposer::longestJumpMs, true);
                double sum = 0, worst = 0;

                for (long p = 0; p < pieces; ++p)
                {
                    const auto t0 = std::chrono::steady_clock::now();
                    shifter.process (y.data() + p * 64, 64);
                    const auto t1 = std::chrono::steady_clock::now();
                    const double us = std::chrono::duration<double, std::micro> (t1 - t0).count();
                    micros[(size_t) p] = (float) us; sum += us; worst = std::max (worst, us);
                }

                std::sort (micros.begin(), micros.end());
                high = micros[(size_t) (pieces * 999 / 1000)];
                meanOfAll += sum / (double) pieces / 3.0;
                worstOfAll = std::max (worstOfAll, worst);
                worstLeast = std::min (worstLeast, worst);
                searches = shifter.counts().searches;
            }

            std::printf ("{\"test\":\"cost\",\"what\":\"%s\",\"st\":%d,\"mean\":%.3f,\"worst\":%.2f,\"worstOfThree\":%.2f,\"in1000\":%.2f,\"searches\":%ld,\"pieces\":%ld}\n",
                         in.first, st, meanOfAll, worstLeast, worstOfAll, high, searches, pieces);
            std::fflush (stdout);
        }
}

//==============================================================================
/** No click when switched: the largest step from one sample to the next against that of the steady sound at the
    shifts either side of the switch, thereabouts (30 ms either way, in blocks of 10 ms). */
void measureSwitching()
{
    const int block = 480;
    const auto stepsOf = [] (const Sig& y)
    {
        std::vector<float> most (y.size() / (size_t) block + 1, 0.0f);
        for (size_t n = 1; n < y.size(); ++n) most[n / (size_t) block] = std::max (most[n / (size_t) block], std::fabs (y[n] - y[n - 1]));
        return most;
    };

    struct Case { const char* what; Sig x; Changes changes; };
    std::vector<Case> cases;

    {   // 0, -2, -5, 0, +7, 0 every 300 ms
        Changes c;
        const int order[] = { 0, -2, -5, 0, 7, 0 };
        for (int k = 0; k < 24; ++k) c.push_back ({ (long) k * 14400, order[k % 6] });
        cases.push_back ({ "sine 110, every 300 ms", sine (110.0, 7.2), c });
        cases.push_back ({ "plucked string, every 300 ms", pluck (110.0, 7.2), c });
        cases.push_back ({ "plucked strings one after another, every 300 ms", line (7.2, { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 }, 0.5, 80), c });
    }
    {   // 200 places by a fixed seed, inside pieces, any shift
        Changes c;
        Lcg rnd (2024u);
        long at = 3000;
        int now = 0;
        for (int k = 0; k < 200; ++k)
        {
            int next = now;
            while (next == now) next = rnd.below (4) == 0 ? 0 : rnd.below (25) - 12;
            c.push_back ({ at, now = next });
            at += 300 + rnd.below (14000);      // (6 to 300 ms: some land inside a fade or a crossfade)
        }
        const double secs = (double) (at + 24000) / FS;
        cases.push_back ({ "sine 110, 200 places", sine (110.0, secs), c });
        cases.push_back ({ "plucked strings one after another, 200 places", line (secs, { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 }, 0.5, 90), c });
        cases.push_back ({ "chords, 200 places", chords (secs, 1.0), c });
    }

    for (const auto& k : cases)
    {
        std::vector<float> steady[25];
        float steadyMost[25] = {};
        for (int st = -12; st <= 12; ++st)
        {
            bool used = st == 0;
            for (const auto& c : k.changes) used = used || c.second == st;
            if (! used) continue;
            Sig y = k.x;
            if (st != 0) { begin (st, Transposer::longestJumpMs, true); play (k.x, y, {}, 64, [] (long, long) {}); }
            steady[st + 12] = stepsOf (y);
            steadyMost[st + 12] = *std::max_element (steady[st + 12].begin(), steady[st + 12].end());
        }

        Sig y, again;
        double nearest = 1.0e9;
        shifter.prepare (FS);
        play (k.x, y, k.changes, 64, [&] (long, long) { nearest = std::min (nearest, shifter.nearestTap()); });
        const auto counts = shifter.counts();
        bool same = true;
        for (const int pieces : { 32, 0, 1 })
        {
            shifter.prepare (FS);
            play (k.x, again, k.changes, pieces, [&] (long, long) { nearest = std::min (nearest, shifter.nearestTap()); });
            same = same && std::memcmp (y.data(), again.data(), y.size() * sizeof (float)) == 0;
        }

        // the shifts in force at a sample: the one asked for last, and any asked for in the 60 ms before
        double worst = 0, worstWhole = 0;
        long worstAt = 0;
        float largestSteady = 0;
        for (int s = 0; s < 25; ++s) largestSteady = std::max (largestSteady, steadyMost[s]);
        size_t c = 0;
        bool finite = true;

        for (long n = 1; n < (long) y.size(); ++n)
        {
            while (c + 1 < k.changes.size() && k.changes[c + 1].first <= n) ++c;
            const float step = std::fabs (y[(size_t) n] - y[(size_t) (n - 1)]);
            finite = finite && std::isfinite (y[(size_t) n]);
            worstWhole = std::max (worstWhole, (double) step / (double) largestSteady);
            if (step < 1.0e-5f) continue;

            float around = 0;
            const long b = n / block;
            const auto look = [&] (int st)
            {
                const auto& m = steady[st + 12];
                for (long j = std::max (0L, b - 3); j <= b + 3 && j < (long) m.size(); ++j) around = std::max (around, m[(size_t) j]);
            };
            look (0);
            if (k.changes[c].first <= n) look (k.changes[c].second);
            for (size_t e = c; e-- > 0 && k.changes[e + 1].first > n - 2880;) look (k.changes[e].second);

            const double ratio = (double) step / (double) std::max (around, 1.0e-6f);
            if (ratio > worst) { worst = ratio; worstAt = n; }
        }

        std::printf ("{\"test\":\"switching\",\"what\":\"%s\",\"changes\":%zu,\"worstStep\":%.3f,\"worstAt\":%ld,\"worstStepWhole\":%.3f,\"samePieces\":%d,\"finite\":%d,"
                     "\"pinned\":%ld,\"nearest\":%.2f,\"splices\":%ld,\"forced\":%ld,\"attacks\":%ld}\n",
                     k.what, k.changes.size(), worst, worstAt, worstWhole, (int) same, (int) finite, counts.pinned, nearest, counts.splices, counts.forced, counts.attacks);
        std::fflush (stdout);
    }
}

/** The reviewer's question (docs/realtime-rules.md 3.4): can a tap ever read ahead of the newest sample? Five minutes
    of loud and soft noise, tones and silence in bursts, the shift changed about 4000 times at places 1 to 150 ms apart
    (many inside a crossfade or a fade), +12 and -12 picked more often than the rest. */
void measureStorm()
{
    const long total = (long) (300.0 * FS);
    Sig x ((size_t) total), y;
    Lcg rnd (77u), pick (78u);
    for (long n = 0, left = 0, kind = 0; n < total; ++n)
    {
        if (left-- <= 0) { left = 500 + rnd.below (20000); kind = rnd.below (5); }
        x[(size_t) n] = kind == 0 ? 0.0f : kind == 1 ? 0.8f * rnd.unit() : kind == 2 ? 0.01f * rnd.unit()
                      : kind == 3 ? (float) (0.6 * std::sin (twoPi * 82.41 * (double) n / FS)) : (float) (0.6 * std::sin (twoPi * 987.77 * (double) n / FS));
    }
    Changes changes;
    for (long at = 100; at < total - 48000; at += 48 + pick.below (7200))
    {
        const int kind = pick.below (6);
        changes.push_back ({ at, kind == 0 ? 12 : kind == 1 ? -12 : kind == 2 ? 0 : pick.below (25) - 12 });
    }
    double nearest = 1.0e9, farthest = 0;
    shifter.prepare (FS);
    play (x, y, changes, 1, [&] (long, long) { nearest = std::min (nearest, shifter.nearestTap()); farthest = std::max (farthest, shifter.tapDelay()); });
    const auto counts = shifter.counts();
    long notFinite = 0;
    float largest = 0;
    for (const float v : y) { notFinite += ! std::isfinite (v); largest = std::max (largest, std::fabs (v)); }
    Sig again;
    bool same = true;
    for (const int pieces : { 64, 0 })
    {
        shifter.prepare (FS);
        play (x, again, changes, pieces, [] (long, long) {});
        same = same && std::memcmp (y.data(), again.data(), y.size() * sizeof (float)) == 0;
    }
    std::printf ("{\"test\":\"storm\",\"changes\":%zu,\"pinned\":%ld,\"nearest\":%.2f,\"farthestMs\":%.2f,\"notFinite\":%ld,\"largest\":%.3f,\"samePieces\":%d,"
                 "\"splices\":%ld,\"forced\":%ld,\"quiet\":%ld,\"searches\":%ld,\"attacks\":%ld}\n",
                 changes.size(), counts.pinned, nearest, farthest / 48.0, notFinite, (double) largest, (int) same,
                 counts.splices, counts.forced, counts.quiet, counts.searches, counts.attacks);
    std::fflush (stdout);
}

//==============================================================================
void fft (std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const std::complex<double> turn (std::cos (twoPi / (double) len), -std::sin (twoPi / (double) len));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k, w *= turn)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v; a[i + k + len / 2] = u - v;
            }
        }
    }
}

/** Below 12 kHz: the power that is not within 12 Hz of a partial of the note, against all of it, in dB. */
double notThePartials (const Sig& y, double f0, long from)
{
    const size_t n = 32768;
    std::vector<std::complex<double>> a (n);
    for (size_t k = 0; k < n; ++k)
    {
        const double t = twoPi * (double) k / (double) (n - 1);      // (Blackman-Harris: what leaks from a partial is 92 dB down)
        a[k] = (double) y[(size_t) from + k] * (0.35875 - 0.48829 * std::cos (t) + 0.14128 * std::cos (2 * t) - 0.01168 * std::cos (3 * t));
    }
    fft (a);
    double partials = 0, rest = 0;
    for (size_t k = 0; k < n / 2; ++k)
    {
        const double f = (double) k * FS / (double) n;
        if (f >= 12000.0) break;
        const double off = std::fabs (f - f0 * std::round (f / f0));
        (off <= 12.0 ? partials : rest) += std::norm (a[k]);      // (a made-up string has a steady offset too: "partial 0")
    }
    return 10.0 * std::log10 (std::max (rest, 1.0e-30) / (partials + rest));
}

void measureAliasing()
{
    const double f = 329.63;
    const auto x = pluck (f, 1.2);
    const long a = (long) (0.3 * FS), b = (long) (0.9 * FS);
    const double own = f * std::pow (2.0, peakCents (x, f, a, b) / 1200.0);
    std::printf ("{\"test\":\"aliasing\",\"what\":\"the plucked high E as it goes in\",\"st\":0,\"f\":%.3f,\"early\":%.1f,\"later\":%.1f}\n", own, notThePartials (x, own, 0), notThePartials (x, own, 14400));

    for (const int st : { 12, 7, 2, -12 })
    {
        const auto r = run (x, st);
        const double f1 = own * std::pow (2.0, st / 12.0);
        std::printf ("{\"test\":\"aliasing\",\"what\":\"the plucked high E\",\"st\":%d,\"f\":%.3f,\"early\":%.1f,\"later\":%.1f}\n", st, f1, notThePartials (r.y, f1, 0), notThePartials (r.y, f1, 14400));
    }
    std::fflush (stdout);
}

/** Other rates are not what the amp plays at; that the constants scale and nothing breaks is all this says. */
void measureRates()
{
    for (const double rate : { 44100.0, 96000.0 })
        for (const int st : { -5, 7 })
        {
            Sig x ((size_t) (1.2 * rate)), y;
            for (size_t n = 0; n < x.size(); ++n) x[n] = (float) (0.5 * std::sin (twoPi * 110.0 * (double) n / rate));
            begin (st, Transposer::longestJumpMs, true, rate);
            double nearest = 1.0e9, farthest = 0;
            play (x, y, {}, 64, [&] (long, long) { nearest = std::min (nearest, shifter.nearestTap()); farthest = std::max (farthest, shifter.tapDelay()); });
            bool finite = true;
            for (const float v : y) finite = finite && std::isfinite (v);
            // (peakCents and cleanDb think in 48 kHz: give them the frequency as it stands in samples)
            const double asAt48 = 110.0 * std::pow (2.0, st / 12.0) * FS / rate;
            const long a = (long) (0.5 * rate), b = (long) (1.1 * rate);
            const double cents = peakCents (y, asAt48, a, b);
            std::printf ("{\"test\":\"rates\",\"rate\":%.0f,\"st\":%d,\"cents\":%.2f,\"clean\":%.1f,\"finite\":%d,\"pinned\":%ld,\"nearest\":%.2f,\"farthestMs\":%.2f}\n",
                         rate, st, cents, cleanDb (y, asAt48 * std::pow (2.0, cents / 1200.0), a, b), (int) finite, shifter.counts().pinned, nearest, farthest / rate * 1000.0);
        }
    std::fflush (stdout);
}

//==============================================================================
// the listening files

void writeWav (const std::string& path, const Sig& x)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) { std::printf ("{\"test\":\"listen\",\"error\":\"could not write %s\"}\n", path.c_str()); return; }
    const uint32_t bytes = (uint32_t) x.size() * 3u;
    const auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    const auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36u + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (1); u32 (48000); u32 (48000 * 3); u16 (3); u16 (24);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    float largest = 0;
    for (const float v : x)
    {
        largest = std::max (largest, std::fabs (v));
        const int32_t s = (int32_t) std::lround (std::max (-1.0, std::min (1.0, (double) v)) * 8388607.0);
        const unsigned char b[3] = { (unsigned char) (s & 0xff), (unsigned char) ((s >> 8) & 0xff), (unsigned char) ((s >> 16) & 0xff) };
        std::fwrite (b, 1, 3, f);
    }
    std::fclose (f);
    std::printf ("{\"test\":\"listen\",\"file\":\"%s\",\"seconds\":%.2f,\"largest\":%.3f}\n", path.c_str(), (double) x.size() / FS, (double) largest);
    std::fflush (stdout);
}

Sig shifted (const Sig& x, int st, double longestMs, bool attack)
{
    Sig y;
    begin (st, longestMs, attack);
    play (x, y, {}, 64, [] (long, long) {});
    return y;
}

std::string nameOf (int st)
{
    return st == 0 ? "dry" : (st < 0 ? "minus" : "plus") + std::to_string (std::abs (st));
}

/** dry, and -1, -2, -5, -12, +7 with jumps up to 25 ms; `both`: also with jumps up to 13 ms, and -2 and -5 with no
    going back at an attack. */
void renders (const std::string& folder, const std::string& name, const Sig& x, bool both)
{
    writeWav (folder + "/" + name + "_dry.wav", x);
    for (const int st : { -1, -2, -5, -12, 7 })
    {
        writeWav (folder + "/" + name + "_" + nameOf (st) + "_lmax25.wav", shifted (x, st, 25.0, true));
        if (both) writeWav (folder + "/" + name + "_" + nameOf (st) + "_lmax13.wav", shifted (x, st, 13.0, true));
        if (both && (st == -2 || st == -5)) writeWav (folder + "/" + name + "_" + nameOf (st) + "_lmax25_no_attack_reset.wav", shifted (x, st, 25.0, false));
    }
}

/** A made-up string is far brighter than a guitar's pickup gives: two gentle low-passes at 5 kHz, and the level set. */
Sig asADirectBox (std::vector<double> x, double level = 0.5)
{
    const double k = 1.0 - std::exp (-twoPi * 5000.0 / FS);
    double a = 0, b = 0, largest = 1.0e-9;
    for (auto& v : x) { a += k * (v - a); b += k * (a - b); v = b; largest = std::max (largest, std::fabs (v)); }
    Sig y (x.size());
    for (size_t n = 0; n < x.size(); ++n) y[n] = (float) (level * x[n] / largest);
    return y;
}

void add (std::vector<double>& x, long at, const std::vector<double>& s, double gain, long fadeOut = 240)
{
    if (x.size() < (size_t) at + s.size()) x.resize ((size_t) at + s.size(), 0.0);
    for (size_t j = 0; j < s.size(); ++j)
        x[(size_t) at + j] += gain * s[j] * std::min (1.0, (double) (s.size() - j) / (double) fadeOut);
}

void listen (const std::string& folder)
{
    {   // the six open strings, each left to ring
        std::vector<double> x;
        const double strings[] = { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 };
        for (int k = 0; k < 6; ++k) add (x, (long) (k * 1.5 * FS), string (strings[k], (int) (1.5 * FS), (uint32_t) k + 1, 0.996), 1.0);
        renders (folder, "plucks", asADirectBox (x), false);
    }
    {   // one string's line: eighth notes at 120, the last left to ring
        const double E2 = 82.41, G2 = 98.0, A2 = 110.0, B2 = 123.47, D3 = 146.83, E3 = 164.81, G3 = 196.0;
        const double notes[] = { E2, E2, G2, E2, A2, E2, B2, A2, G2, E2, D3, E3, G3, E3, D3, B2, A2, G2, E2, G2, A2, B2, D3, E3 };
        const long step = 12000;
        std::vector<double> x;
        for (int k = 0; k < 24; ++k)
            add (x, k * step, string (notes[k], (int) (k == 23 ? 2.0 * FS : step + 240), (uint32_t) (100 + k), 0.996), 1.0);
        renders (folder, "line", asADirectBox (x), false);
    }

    const std::pair<const char*, const std::vector<double>*> chordsFor[] = { { "riff_D5", &chordD5 }, { "riff_A5", &chordA5 }, { "riff_E5", &chordE5 } };
    for (const auto& c : chordsFor)
    {   // sixteen muted hits, eight a second, then the chord left to ring; eight more and it rings again
        std::vector<double> x;
        long at = 0;
        uint32_t seed = 1;
        const auto hits = [&] (int n)
        {
            for (int h = 0; h < n; ++h, at += riffStep)
                for (const double f : *c.second) add (x, at, string (f, riffStep, seed++, 0.97), 1.0 / 3.0, 48);
        };
        const auto ring = [&] (double secs)
        {
            for (const double f : *c.second) add (x, at, string (f, (int) (secs * FS), seed++, 0.996), 1.0 / 3.0);
            at += (long) (secs * FS);
        };
        hits (16); ring (2.0); hits (8); ring (2.5);
        renders (folder, c.first, asADirectBox (x), true);
    }
}

int take (const std::string& folder, const std::string& name, const std::string& file)
{
    FILE* f = std::fopen (file.c_str(), "rb");
    if (f == nullptr) { std::printf ("{\"test\":\"listen\",\"error\":\"could not read %s\"}\n", file.c_str()); return 1; }
    std::fseek (f, 0, SEEK_END);
    Sig x ((size_t) std::ftell (f) / sizeof (float));
    std::fseek (f, 0, SEEK_SET);
    const size_t got = std::fread (x.data(), sizeof (float), x.size(), f);
    std::fclose (f);
    x.resize (got);
    for (auto& v : x) if (! std::isfinite (v)) v = 0.0f;       // (as the amp's first step does)
    renders (folder, "take_" + name, x, true);
    return 0;
}
} // namespace

int main (int argc, char** argv)
{
    malloc_logger = countHeap;
    flushDenormals (true);
    const std::string what = argc > 1 ? argv[1] : "measure";

    if (what == "listen" && argc > 2) { listen (argv[2]); return 0; }
    if (what == "take" && argc > 4)   return take (argv[2], argv[3], argv[4]);
    if (what != "measure")            { std::fprintf (stderr, "amp_transpose measure | listen <folder> | take <folder> <name> <file.f32>\n"); return 2; }

    {   // that the made-up strings are the design check's: Python's random numbers
        PyRandom a (1), b (63);
        const double a0 = a.uniform (-1, 1), a1 = a.uniform (-1, 1), b0 = b.uniform (-1, 1);
        std::printf ("{\"test\":\"random\",\"seed1\":[%.17g,%.17g],\"seed63\":%.17g}\n", a0, a1, b0);
    }

    measureZero();
    measurePitch();
    measureEveryShift();
    measureChords();
    measureFarthest();
    measureRiff();
    measureNumbers();
    measureSwitching();
    measureStorm();
    measureAliasing();
    measureRates();
    measureHeap();
    measureCost();
    std::printf ("{\"test\":\"done\"}\n");
    return 0;
}
