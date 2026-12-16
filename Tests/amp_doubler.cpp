// Tests/amp_doubler.py builds and runs this: Neural Amp Modeler's Doubler (amp::Doubler, Source/AmpDoubler.h,
// docs/nam-plan.md 5e) alone. A program of its own: no Live Room, no JUCE, no audio device, no sound. It makes its own
// signals (sines; plucked strings, chords and a muted riff by Karplus-Strong; a second kind of string made of partials;
// random numbers), runs them through the doubler and prints what it measures, one JSON object a line. What the figures
// must be is in amp_doubler.py.
//
// The doubler takes two sounds: `played`, the amp's finished sound, which it copies, and `heard`, the player's sound
// before anything has driven it, in which it looks for struck notes. Here `played` is the made-up playing through a
// made-up amp and `heard` the same playing bare, unless a test says otherwise. No recording is read.
//
//   amp_doubler measure               every measurement of 5e 9.1
//   amp_doubler listen <folder>       .wav files for the owner's ears (48 kHz, 24 bit, two channels). Nothing is played
//
// The whole program runs with denormals flushed to zero, as the amp's block does (juce::ScopedNoDenormals).
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>
#if ! defined (_WIN32)
#include <pthread.h>
#endif
#include <string>
#include <utility>
#include <vector>

#include "AmpDoubler.h"

#if defined (__SSE__)
 #include <xmmintrin.h>
#endif

#if defined (_WIN32)
// WINDOWS (docs/windows-port-plan.md, step W3): HEAP CALLS ARE NOT COUNTED YET. The hook is macOS's alone; which
// Windows way takes its place is step W5's (the plan's 6.3). The names the lines below use stand here, so that those
// lines are the same on every system, but nothing ever counts: every heap figure this program prints on Windows is
// "not counted", whatever its number, and Tests/amp_doubler.py says so: its "a new and a delete are counted" is 0 here.
using pthread_t = void*;
static pthread_t pthread_self() { return nullptr; }
typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
static malloc_logger_t* malloc_logger = nullptr;
#else
typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
extern malloc_logger_t* malloc_logger;
#endif

namespace
{
const double FS = 48000.0;
const double twoPi = 6.283185307179586476925;
using Sig = std::vector<float>;
using amp::Doubler;

// (a count of samples longer than any here, to start a search for the least from: a `long` has 32 bits on Windows)
#if defined (_WIN32)
const long longerThanAny = 1L << 30;
#else
const long longerThanAny = 1L << 60;
#endif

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

struct Lcg
{
    uint32_t s;
    explicit Lcg (uint32_t seed) : s (seed) {}
    uint32_t next()                 { s = s * 1664525u + 1013904223u; return s >> 8; }
    int below (int n)               { return (int) (next() % (uint32_t) n); }
    float unit()                    { return (float) next() / 8388608.0f - 1.0f; }      // -1..1
};

//==============================================================================
// the signals
std::vector<double> string (double f, int n, uint32_t seed, double keep, double rate = FS)
{
    Lcg rnd (seed * 2654435761u + 12345u);
    const int n0 = (int) (rate / f);
    std::vector<double> buf ((size_t) n0 + 1), out ((size_t) n);
    for (auto& v : buf) v = (double) rnd.unit();

    for (int k = 0, i = 0; k < n; ++k)
    {
        const double a = buf[(size_t) i], b = buf[(size_t) ((i + 1) % (n0 + 1))];
        out[(size_t) k] = a;
        buf[(size_t) i] = keep * 0.5 * (a + b);
        i = (i + 1) % (n0 + 1);
    }
    return out;
}

/** The same string struck softly: what sets it going has its top taken off (one high cut at `dullHz`, round the
    string and round again) and the note comes up over `riseMs`. A made-up stand-in for flesh, a soft pick or a tone
    knob turned down: the made-up strings above all begin with a full burst of noise, which no real string does. */
std::vector<double> softString (double f, int n, uint32_t seed, double keep, double dullHz, double riseMs)
{
    Lcg rnd (seed * 2654435761u + 12345u);
    const int n0 = (int) (FS / f);
    std::vector<double> buf ((size_t) n0 + 1), out ((size_t) n);
    for (auto& v : buf) v = (double) rnd.unit();
    const double k = 1.0 - std::exp (-6.283185307179586476925 * dullHz / FS); double low = 0, most = 0;
    for (int pass = 0; pass < 2; ++pass) for (auto& v : buf) { low += k * (v - low); if (pass == 1) v = low; }
    for (const auto v : buf) most = std::max (most, std::fabs (v));
    for (auto& v : buf) v *= 0.7 / most;        // (as large as a plain string's sound soon is)
    for (int q = 0, i = 0; q < n; ++q)
    {
        const double a = buf[(size_t) i], b = buf[(size_t) ((i + 1) % (n0 + 1))];
        out[(size_t) q] = a * std::min (1.0, (double) (q + 1) / (riseMs * 0.001 * FS));
        buf[(size_t) i] = keep * 0.5 * (a + b);
        i = (i + 1) % (n0 + 1);
    }
    return out;
}

Sig sine (double f, double secs, double level = 0.5, double rate = FS)
{
    Sig x ((size_t) (secs * rate));
    for (size_t n = 0; n < x.size(); ++n) x[n] = (float) (level * std::sin (twoPi * f * (double) n / rate));
    return x;
}

Sig noise (double secs, float level, uint32_t seed)
{
    Lcg r (seed); Sig x ((size_t) (secs * FS));
    for (auto& v : x) v = level * r.unit();
    return x;
}

void add (std::vector<double>& x, long at, const std::vector<double>& s, double gain, int fadeOut = 0)
{
    if (x.size() < (size_t) at + s.size()) x.resize ((size_t) at + s.size(), 0.0);
    for (size_t i = 0; i < s.size(); ++i)
    {
        const double f = fadeOut > 0 && s.size() - i <= (size_t) fadeOut ? (double) (s.size() - i) / fadeOut : 1.0;
        x[(size_t) at + i] += gain * f * s[i];
    }
}

const std::vector<double> chordE5 { 82.41, 123.47, 164.81 }, chordA5 { 110.0, 164.81, 220.0 }, chordD5 { 146.83, 220.0, 293.66 }, chordG5 { 98.0, 146.83, 196.0 };
const std::vector<double> openE { 82.41, 123.47, 164.81, 207.65, 246.94, 329.63 }, openA { 110.0, 164.81, 220.0, 277.18, 329.63 }, openD { 146.83, 220.0, 293.66, 369.99 }, openG { 98.0, 123.47, 146.83, 196.0, 246.94, 392.0 };

/** Plucked strings: the six open strings, each left to ring for a second and a half. */
std::vector<double> plucks()
{
    std::vector<double> x;
    const double strings[] = { 82.41, 110.0, 146.83, 196.0, 246.94, 329.63 };
    for (int k = 0; k < 6; ++k) add (x, (long) (k * 1.5 * FS), string (strings[k], (int) (1.5 * FS), (uint32_t) k + 1, 0.996), 0.6);
    return x;
}

/** Strummed chords: E, A, D, G, two bars each at 100 to the minute, the strings struck 12 ms apart, down then up. */
std::vector<double> chords()
{
    std::vector<double> x; uint32_t seed = 40; long at = 0; const long beat = (long) (0.6 * FS);
    const std::vector<double>* seq[] = { &openE, &openA, &openD, &openG };
    for (const auto* c : seq)
        for (int s = 0; s < 4; ++s, at += beat)
        {
            const bool down = s % 2 == 0;
            for (size_t k = 0; k < c->size(); ++k)
            {
                const size_t which = down ? k : c->size() - 1 - k;
                add (x, at + (long) ((double) k * 0.012 * FS), string ((*c)[which], (int) (s == 3 ? 2 * beat : beat + 480), seed++, 0.9975), (down ? 0.6 : 0.45) / (double) c->size() * 2.0, 480);
            }
        }
    return x;
}

/** A muted riff: eight hits a second on power chords, E E E E A A D D and again, the kind of playing a late copy turns into two hits. */
std::vector<double> riff()
{
    std::vector<double> x; uint32_t seed = 300; long at = 0; const int step = 6000;
    const std::vector<double>* seq[] = { &chordE5, &chordE5, &chordE5, &chordE5, &chordA5, &chordA5, &chordD5, &chordD5 };
    for (int rep = 0; rep < 3; ++rep)
        for (const auto* c : seq)
            for (int h = 0; h < 2; ++h, at += step)
                for (const double f : *c) add (x, at, string (f, step, seed++, 0.97), 1.0 / 3.0, 48);
    add (x, at, string (82.41, (int) (2.0 * FS), seed++, 0.996), 0.3); add (x, at, string (123.47, (int) (2.0 * FS), seed++, 0.996), 0.3);
    return x;
}

/** The riff and the chords again, every string struck softly. */
std::vector<double> softRiff (double dullHz, double riseMs)
{
    std::vector<double> x; uint32_t seed = 300; long at = 0; const int step = 6000;
    const std::vector<double>* seq[] = { &chordE5, &chordE5, &chordE5, &chordE5, &chordA5, &chordA5, &chordD5, &chordD5 };
    for (int rep = 0; rep < 3; ++rep)
        for (const auto* c : seq)
            for (int h = 0; h < 2; ++h, at += step)
                for (const double f : *c) add (x, at, softString (f, step, seed++, 0.97, dullHz, riseMs), 1.0 / 3.0, 48);
    add (x, at, softString (82.41, (int) (2.0 * FS), seed++, 0.996, dullHz, riseMs), 0.3); add (x, at, softString (123.47, (int) (2.0 * FS), seed++, 0.996, dullHz, riseMs), 0.3);
    return x;
}
std::vector<double> softChords (double dullHz, double riseMs)
{
    std::vector<double> x; uint32_t seed = 40; long at = 0; const long beat = (long) (0.6 * FS);
    const std::vector<double>* seq[] = { &openE, &openA, &openD, &openG };
    for (const auto* c : seq)
        for (int s = 0; s < 4; ++s, at += beat)
        {
            const bool down = s % 2 == 0;
            for (size_t k = 0; k < c->size(); ++k)
            {
                const size_t which = down ? k : c->size() - 1 - k;
                add (x, at + (long) ((double) k * 0.012 * FS), softString ((*c)[which], (int) (s == 3 ? 2 * beat : beat + 480), seed++, 0.9975, dullHz, riseMs), (down ? 0.6 : 0.45) / (double) c->size() * 2.0, 480);
            }
        }
    return x;
}

/** Something like an amp, made up here so that the listening files are not bare strings (the Doubler stands after the
    amp and the cab): the strings pushed into a soft clip, then a cab's rough shape, a low cut at 90 Hz and two high cuts
    at 4.5 kHz. Not a model of anything. `drive` 1 is nearly clean, 8 is a crunch. */
Sig throughAMadeUpAmp (const std::vector<double>& x, double drive)
{
    Sig y (x.size() + (size_t) (0.5 * FS), 0.0f);
    const double hp = std::exp (-twoPi * 90.0 / FS), lp = 1.0 - std::exp (-twoPi * 4500.0 / FS);
    double h = 0, hIn = 0, l1 = 0, l2 = 0, largest = 0;
    for (size_t i = 0; i < y.size(); ++i)
    {
        const double in = i < x.size() ? x[i] : 0.0;
        const double clipped = std::tanh (drive * in) / std::tanh (drive);
        h = hp * (h + clipped - hIn); hIn = clipped;
        l1 += lp * (h - l1); l2 += lp * (l1 - l2);
        y[i] = (float) l2; largest = std::max (largest, std::fabs (l2));
    }
    for (auto& v : y) v = (float) (0.5 * v / largest);      // (the loudest sample at half of full scale: room for two takes in one channel)
    return y;
}

//==============================================================================
// Where the made-up playing strikes: the sample at which each hit begins.
std::vector<long> riffHits()    { std::vector<long> h; for (int k = 0; k < 49; ++k) h.push_back ((long) k * 6000); return h; }
std::vector<long> chordHits()   { std::vector<long> h; for (int k = 0; k < 16; ++k) h.push_back ((long) k * (long) (0.6 * FS)); return h; }
std::vector<long> pluckHits()   { std::vector<long> h; for (int k = 0; k < 6; ++k) h.push_back ((long) (k * 1.5 * FS)); return h; }

Sig bareOf (const std::vector<double>& x, size_t length) { Sig y (length, 0.0f); for (size_t i = 0; i < std::min (length, x.size()); ++i) y[i] = (float) x[i]; return y; }
Sig repeated (const Sig& x, size_t length) { Sig y (length); for (size_t i = 0; i < length; ++i) y[i] = x[i % x.size()]; return y; }

/** The made-up playing as the amp would have it: `played` is the strings through the made-up amp (what the Doubler
    copies), `heard` is the same strings bare (what it looks for struck notes in), `hits` where each note is struck. */
struct Playing { Sig played, heard; std::vector<long> hits; };
Playing playing (const std::vector<double>& bare, double drive, std::vector<long> hits = {})
{
    Playing p; p.played = throughAMadeUpAmp (bare, drive); p.heard = bareOf (bare, p.played.size()); p.hits = std::move (hits); return p;
}
/** The riff, the chords and the plucks end to end: 28 s of playing. */
std::vector<double> allThePlaying (std::vector<long>* hits = nullptr)
{
    std::vector<double> x; add (x, 0, riff(), 1.0);
    if (hits != nullptr) *hits = riffHits();
    long at = (long) x.size(); add (x, at, chords(), 1.0);
    if (hits != nullptr) for (const long h : chordHits()) hits->push_back (at + h);
    at = (long) x.size(); add (x, at, plucks(), 1.0);
    if (hits != nullptr) for (const long h : pluckHits()) hits->push_back (at + h);
    return x;
}

//==============================================================================
/** A run of the doubler: the switch and Spread changed at the given places, the sound cut into pieces by `cut` (0: every
    length from 1 to 64 in turn; else that length), and also at every change, so that a change lands on the same sample
    however the pieces are cut. `loops`: the same sound that many times end to end (only the last is kept). With
    `trace` the pieces are one sample long and the distance, and whether the second take is one tap alone at full mix,
    are kept for every sample. An event is a new distance begun: `at` is the first sample of the piece it began in. */
struct Change { long at; bool on; float spread; };
struct Event { long at; int distance, before; bool attack; };
struct Result
{
    Sig second; std::vector<Event> events; std::vector<int> dist; std::vector<unsigned char> pure;
    int least = 0, most = 0; long attacks = 0, turns = 0, fades = 0, heap = 0; bool activeAtEnd = false;
};

long heapInAll = 0, runsInAll = 0, samplesInAll = 0;

Result run (const Sig& played, const Sig& heard, const std::vector<Change>& changes, int cut, double rate = FS, bool trace = false, int loops = 1)
{
    static Doubler d;       // (32 kB: not on the stack of a test's helper)
    bool on = false; float spread = (float) Doubler::spreadStartMs; size_t next = 0;
    if (! changes.empty() && changes[0].at == 0) { on = changes[0].on; spread = changes[0].spread; next = 1; }
    d.set (on, spread); d.prepare (rate);       // (prepare snaps to the switch: no fade in)
    const long size = (long) played.size();
    Result r; r.second.assign (played.size(), 0.0f);
    r.events.reserve ((size_t) ((double) size * loops / (0.02 * rate)) + 64);       // (so that keeping one asks for no memory)
    if (trace) { r.dist.assign (played.size(), 0); r.pure.assign (played.size(), 0); cut = 1; }
    countingThread = pthread_self(); const long heapBefore = heapCalls.load();
    long fadesSeen = 0, attacksSeen = 0; int distanceSeen = d.distanceNow(), len = 0;
    for (int loop = 0; loop < loops; ++loop)
    {
        const long base = (long) loop * size;
        for (long at = 0; at < size;)
        {
            while (next < changes.size() && changes[next].at <= base + at) { on = changes[next].on; spread = changes[next].spread; ++next; }
            int n = cut > 0 ? cut : (len = len % 64 + 1);
            if (next < changes.size() && changes[next].at < base + at + n) n = (int) (changes[next].at - base - at);
            n = (int) std::min ((long) n, size - at);
            d.set (on, spread);
            d.process (played.data() + at, heard.data() + at, r.second.data() + at, n);
            if (d.fadesBegun() != fadesSeen)
            {
                if (r.events.size() < r.events.capacity()) r.events.push_back ({ base + at, d.distanceNow(), distanceSeen, d.attacksTaken() != attacksSeen });
                fadesSeen = d.fadesBegun(); attacksSeen = d.attacksTaken();
            }
            distanceSeen = d.distanceNow();
            if (trace) { r.dist[(size_t) at] = d.distanceNow(); r.pure[(size_t) at] = d.active() && ! d.fading() && d.mixNow() >= 1.0f; }
            at += n;
        }
    }
    r.heap = heapCalls.load() - heapBefore; countingThread = nullptr;
    heapInAll += r.heap; ++runsInAll; samplesInAll += size * loops;
    r.least = d.leastDistance(); r.most = d.mostDistance(); r.attacks = d.attacksTaken(); r.turns = d.spreadTurnsTaken(); r.fades = d.fadesBegun(); r.activeAtEnd = d.active();
    return r;
}

double rms (const Sig& y, long a, long b) { double s = 0; for (long i = a; i < b; ++i) s += (double) y[(size_t) i] * y[(size_t) i]; return std::sqrt (s / (double) std::max (1L, b - a)); }
double db (double x) { return 20.0 * std::log10 (std::max (1.0e-12, x)); }
float largestOf (const Sig& y, long a, long b) { float m = 0; for (long i = a; i < b; ++i) if (std::isfinite (y[(size_t) i])) m = std::max (m, std::fabs (y[(size_t) i])); return m; }
float largestStep (const Sig& y, long a, long b) { float m = 0; for (long i = a + 1; i < b; ++i) m = std::max (m, std::fabs (y[(size_t) i] - y[(size_t) i - 1])); return m; }
double frequency (const Sig& y, long a, long b, double rate = FS)   // upward crossings of zero, with hysteresis, placed between samples
{
    const float h = 0.1f * largestOf (y, a, b);
    double first = -1, last = -1; long count = 0; bool armed = false;
    for (long i = a + 1; i < b; ++i)
    {
        if (y[(size_t) i] < -h) armed = true;
        if (armed && y[(size_t) i - 1] <= 0 && y[(size_t) i] > 0)
        {
            const double t = (double) (i - 1) + (0.0 - y[(size_t) i - 1]) / (double) (y[(size_t) i] - y[(size_t) i - 1]);
            if (first < 0) first = t; last = t; ++count; armed = false;
        }
    }
    return count < 3 ? 0.0 : (double) (count - 1) * rate / (last - first);
}
uint64_t printOf (const Sig& y) { uint64_t h = 1469598103934665603ull; for (const float v : y) { uint32_t u; std::memcpy (&u, &v, 4); for (int k = 0; k < 4; ++k) { h ^= (u >> (8 * k)) & 0xffu; h *= 1099511628211ull; } } return h; }
bool sameBits (const Sig& a, const Sig& b, long from, long to) { return std::memcmp (a.data() + from, b.data() + from, sizeof (float) * (size_t) (to - from)) == 0; }

/** The sound above `fc`: a fourth-order high cut's opposite (two second-order sections), for "what a change adds at the top". */
Sig above (const Sig& x, double fc)
{
    std::vector<double> v (x.begin(), x.end());
    for (const double q : { 0.54119610, 1.30656296 })
    {
        const double w = twoPi * fc / FS, cs = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        const double b0 = (1.0 + cs) / 2.0 / a0, b1 = -(1.0 + cs) / a0, a1 = -2.0 * cs / a0, a2 = (1.0 - al) / a0;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (auto& s : v) { const double out = b0 * s + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = s; y2 = y1; y1 = out; s = out; }
    }
    Sig y (x.size()); for (size_t i = 0; i < y.size(); ++i) y[i] = (float) v[i];
    return y;
}
double power (const Sig& y, long a, long b) { double s = 0; for (long i = a; i < b; ++i) s += (double) y[(size_t) i] * y[(size_t) i]; return s; }

const int cuts[] = { 64, 32, 0 };
const char* cutName (int c) { return c == 64 ? "64" : c == 32 ? "32" : "1 to 64"; }
const float spreads[] = { 5.0f, 6.0f, 11.5f, 20.0f };
Sig squareWave() { Sig s ((size_t) (10.0 * FS)); for (size_t i = 0; i < s.size(); ++i) s[i] = (i / 109) % 2 ? 1.0f : -1.0f; return s; }

/** Where the second take is one tap alone at full mix (a traced run): is each sample the played take's own, `dist`
    samples earlier, bit for bit? */
struct Copied { long checked = 0, wrong = 0; double sumSecond = 0, sumPlayed = 0; long longestFrom = 0, longestTo = 0; };
Copied theCopyIn (const Sig& played, const Result& r)
{
    Copied c; long from = 0;
    for (long i = 0; i < (long) played.size(); ++i)
    {
        const bool pure = r.pure[(size_t) i] != 0;
        if (pure)
        {
            // (the played take's own sample; one that is no ordinary number is silence in the copy: AmpDoubler.h, "Numbers")
            const long j = i - r.dist[(size_t) i]; float want = j >= 0 ? played[(size_t) j] : 0.0f;
            if (! (std::fabs (want) < Doubler::tooLarge && std::fabs (want) >= Doubler::smallest)) want = 0.0f;
            ++c.checked; c.wrong += std::memcmp (&want, &r.second[(size_t) i], 4) != 0;
            c.sumSecond += (double) r.second[(size_t) i] * r.second[(size_t) i]; c.sumPlayed += (double) want * want;
        }
        const bool same = pure && i > 0 && r.pure[(size_t) i - 1] != 0 && r.dist[(size_t) i] == r.dist[(size_t) i - 1];
        if (! same) from = i;
        if (pure && i + 1 - from > c.longestTo - c.longestFrom) { c.longestFrom = from; c.longestTo = i + 1; }
    }
    return c;
}

//==============================================================================
/** Off is untouched: `second` is `played` bit for bit from the first piece, and again 30 ms after switching off; `heard`
    may hold anything. */
void offIsUntouched()
{
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    Sig anything ((size_t) (4.0 * FS)); { Lcg r (17); for (auto& v : anything) { const int k = r.below (5); v = k == 0 ? nan : k == 1 ? inf : k == 2 ? -3.0e38f : r.unit(); } }
    {   // a new object, prepared and never told anything, is off
        static Doubler fresh; fresh.prepare (FS); const auto x = noise (0.1, 0.5f, 1); Sig y (x.size(), 9.0f);
        for (long at = 0; at + 64 <= (long) x.size(); at += 64) fresh.process (x.data() + at, anything.data() + at, y.data() + at, 64);
        std::printf ("{\"test\":\"new\",\"same\":%d,\"active\":%d}\n", (int) sameBits (y, x, 0, (long) (x.size() / 64 * 64)), (int) fresh.active());
    }
    const auto x = noise (4.0, 0.5f, 3);
    const Sig heard = repeated (bareOf (riff(), riff().size()), x.size());
    for (const int cut : cuts)
    {
        const auto never = run (x, anything, {}, cut);
        // on at 1 s, off at 2 s: from 2 s and 30 ms on, the input again
        const auto onOff = run (x, heard, { { 48000, true, 6.0f }, { 96000, false, 6.0f } }, cut);
        const long back = 96000 + (long) (0.030 * FS);
        std::printf ("{\"test\":\"off\",\"cut\":\"%s\",\"neverOnSame\":%d,\"neverOnActive\":%d,\"neverOnAttacks\":%ld,\"differsWhileOn\":%d,\"sameBeforeOn\":%d,\"sameFrom30msAfterOff\":%d,\"activeAtEnd\":%d,\"heap\":%ld}\n",
                     cutName (cut), (int) sameBits (never.second, x, 0, (long) x.size()), (int) never.activeAtEnd, never.fades, (int) ! sameBits (onOff.second, x, 60000, 96000),
                     (int) sameBits (onOff.second, x, 0, 48000), (int) sameBits (onOff.second, x, back, (long) x.size()), (int) onOff.activeAtEnd, never.heap + onOff.heap);
    }
}

/** The copy is the played take: between changes `second[i]` is `played[i - D]`, the same bits, on every kind of sound,
    while the made-up riff is what is heard (so the distance changes eight times a second). */
void theCopy()
{
    const auto riffBare = riff();
    const size_t len = (size_t) (10.0 * FS);
    const Sig heardRiff = repeated (bareOf (riffBare, riffBare.size()), len);
    Sig strings; { const auto p = plucks(); strings = bareOf (p, len); }
    Sig ampish = throughAMadeUpAmp (chords(), 4.0); ampish.resize (len, 0.0f);
    Sig cabNoise; { std::vector<double> n (len); Lcg r (5); for (auto& v : n) v = 0.2 * (double) r.unit(); cabNoise = throughAMadeUpAmp (n, 0.01); cabNoise.resize (len); }
    Sig riffAmped = repeated (throughAMadeUpAmp (riffBare, 8.0), len);
    struct In { const char* what; Sig x; double hz; };
    const In inputs[] = { { "white noise", noise (10.0, 0.5f, 7), 0 }, { "a full-scale square", squareWave(), 0 }, { "a sine at 110 Hz", sine (110.0, 10.0), 110 }, { "a sine at 330 Hz", sine (330.0, 10.0), 330 },
                          { "a sine at 988 Hz", sine (988.0, 10.0), 988 }, { "noise through the made-up cab", cabNoise, 0 }, { "strummed chords through the made-up amp", ampish, 0 },
                          { "bare plucked strings", strings, 0 }, { "the muted riff through the made-up amp", riffAmped, 0 } };
    for (const auto& in : inputs)
        for (const float spread : spreads)
        {
            const auto r = run (in.x, heardRiff, { { 0, true, spread } }, 1, FS, true);
            const auto c = theCopyIn (in.x, r);
            const long a = c.longestFrom, b = c.longestTo; const int D = r.dist[(size_t) a];
            const double cents = in.hz > 0 && a - D >= 0 ? 1200.0 * std::log2 (frequency (r.second, a, b) / frequency (in.x, a - D, b - D)) : 0.0;
            std::printf ("{\"test\":\"copy\",\"what\":\"%s\",\"spread\":%.1f,\"checked\":%ld,\"wrong\":%ld,\"samples\":%zu,\"changes\":%zu,\"largest\":%.6f,\"largestIn\":%.6f,\"betweenDb\":%.4f,\"overallDb\":%.4f,"
                         "\"sine\":%d,\"cents\":%.4f,\"longestMs\":%.1f,\"heap\":%ld}\n",
                         in.what, (double) spread, c.checked, c.wrong, in.x.size(), r.events.size(), (double) largestOf (r.second, 0, (long) len), (double) largestOf (in.x, 0, (long) len),
                         db (std::sqrt (c.sumSecond / std::max (1.0e-30, c.sumPlayed))), db (rms (r.second, 1440, (long) len) / rms (in.x, 1440, (long) len)), (int) (in.hz > 0), cents, (double) (b - a) / 48.0, r.heap);
        }
}

/** The distance: ten minutes of the made-up playing at each Spread; every draw; and Spreads that are no Spread. */
void theDistance()
{
    const Playing p = playing (allThePlaying(), 6.0);
    const int loops = (int) std::ceil (600.0 * FS / (double) p.played.size());
    const auto measure = [&p] (float spread, int times, const char* test, const char* asked)
    {
        const auto r = run (p.played, p.heard, { { 0, true, spread } }, 64, FS, false, times);
        const float s = std::isfinite (spread) ? std::min (20.0f, std::max (5.0f, spread)) : (spread > 0.0f ? 20.0f : 5.0f);
        const int base = (int) ((double) s * 48.0 + 0.5); int fifths[5] = {}, leastDrawn = 1 << 30, mostDrawn = -(1 << 30); long outside = 0, leastGap = longerThanAny;
        for (size_t k = 0; k < r.events.size(); ++k)
        {
            const int extra = r.events[k].distance - base;
            outside += extra < 0 || extra > 480; leastDrawn = std::min (leastDrawn, extra); mostDrawn = std::max (mostDrawn, extra);
            ++fifths[std::min (4, std::max (0, extra * 5 / 481))];
            if (k > 0) leastGap = std::min (leastGap, r.events[k].at - r.events[k - 1].at);
        }
        std::printf ("{\"test\":\"%s\",\"asked\":\"%s\",\"spread\":%.1f,\"minutes\":%.2f,\"draws\":%zu,\"attacks\":%ld,\"turns\":%ld,\"leastMs\":%.4f,\"mostMs\":%.4f,\"leastDrawnMs\":%.4f,\"mostDrawnMs\":%.4f,\"outside\":%ld,"
                     "\"fifths\":[%d,%d,%d,%d,%d],\"leastGapMs\":%.2f,\"heap\":%ld}\n", test, asked, (double) s, (double) p.played.size() * times / FS / 60.0, r.events.size(), r.attacks, r.turns,
                     r.least / 48.0, r.most / 48.0, leastDrawn / 48.0, mostDrawn / 48.0, outside, fifths[0], fifths[1], fifths[2], fifths[3], fifths[4], (double) leastGap / 48.0, r.heap);
    };
    for (const float spread : spreads) measure (spread, loops, "distance", "");
    const float nan = std::numeric_limits<float>::quiet_NaN(), inf = std::numeric_limits<float>::infinity();
    measure (0.0f, 2, "bounds", "0"); measure (3.0f, 2, "bounds", "3"); measure (-5.0f, 2, "bounds", "-5"); measure (60.0f, 2, "bounds", "60"); measure (1.0e9f, 2, "bounds", "a thousand million");
    measure (nan, 2, "bounds", "not a number"); measure (inf, 2, "bounds", "an infinity"); measure (-inf, 2, "bounds", "an infinity below nothing");
}

/** Which hits were found, and how late. A hit is found if an attack was taken from 1 ms before it to `window` after. */
struct Found { int found = 0, within = 0, extra = 0; double worstMs = -1.0e9, sumMs = 0; long leastGap = longerThanAny; std::string times; };
Found match (const std::vector<Event>& events, const std::vector<long>& hits, long window, long shift = 0)
{
    Found f; std::vector<char> used (events.size(), 0);
    for (const long hit : hits)
        for (size_t k = 0; k < events.size(); ++k)
            if (! used[k] && events[k].attack && events[k].at >= hit + shift - 48 && events[k].at <= hit + shift + window)
            {
                used[k] = 1; ++f.found; const double late = (double) (events[k].at - hit) / 48.0;
                f.within += late <= 2.0; f.worstMs = std::max (f.worstMs, late); f.sumMs += late;
                char text[32]; std::snprintf (text, sizeof (text), "%s%.2f", f.times.empty() ? "" : ",", late); f.times += text;
                break;
            }
    for (size_t k = 0; k < events.size(); ++k) { f.extra += ! used[k]; if (k > 0) f.leastGap = std::min (f.leastGap, events[k].at - events[k - 1].at); }
    return f;
}

/** The attacks: every hit of the muted riff whatever the drive of `played`, the strums, the plucks, and how late; nothing
    found that is not there; never two within the wait; and the same with `heard` 32 samples early and 32 late. */
void theAttacks()
{
    const auto report = [] (const char* what, const char* how, const Playing& p, long window, int shift)
    {
        Sig heard (p.heard.size(), 0.0f);       // (`heard` early or late against `played`: the amp may be a few samples out)
        for (long i = 0; i < (long) heard.size(); ++i) { const long j = i - shift; if (j >= 0 && j < (long) heard.size()) heard[(size_t) i] = p.heard[(size_t) j]; }
        const auto r = run (p.played, heard, { { 0, true, 6.0f } }, 1, FS, true);
        const auto f = match (r.events, p.hits, window, std::min (0, shift));
        std::printf ("{\"test\":\"attacks\",\"what\":\"%s\",\"how\":\"%s\",\"hits\":%zu,\"found\":%d,\"within2ms\":%d,\"extra\":%d,\"worstMs\":%.3f,\"averageMs\":%.3f,\"leastGapMs\":%.2f,\"waitMs\":%.2f,\"times\":[%s],\"heap\":%ld}\n",
                     what, how, p.hits.size(), f.found, f.within, f.extra, f.worstMs, f.sumMs / std::max (1, f.found), (double) f.leastGap / 48.0, Doubler::waitMs, f.times.c_str(), r.heap);
    };
    for (const double drive : { 1.0, 4.0, 8.0, 30.0 })
    {
        char how[64]; std::snprintf (how, sizeof (how), "played through the made-up amp at drive %.0f", drive);
        report ("the muted riff", how, playing (riff(), drive, riffHits()), 96, 0);
    }
    report ("the muted riff", "heard 32 samples early", playing (riff(), 8.0, riffHits()), 96, -32);
    report ("the muted riff", "heard 32 samples late", playing (riff(), 8.0, riffHits()), 96, 32);
    report ("the muted riff", "played and heard at a tenth of the level", [] { auto p = playing (riff(), 8.0, riffHits()); for (auto& v : p.heard) v *= 0.1f; return p; }(), 96, 0);
    report ("the muted riff", "played and heard at a hundredth of the level", [] { auto p = playing (riff(), 8.0, riffHits()); for (auto& v : p.heard) v *= 0.01f; return p; }(), 96, 0);
    // struck softly: not what the plan asks, told so that the made-up strings' full burst of noise is not all there is
    for (const auto& soft : { std::pair<double, double> { 3000.0, 0.5 }, { 1000.0, 1.0 }, { 500.0, 2.0 } })
    {
        char how[96]; std::snprintf (how, sizeof (how), "every string struck softly: dulled above %.0f Hz, coming up over %.1f ms", soft.first, soft.second);
        report ("the muted riff", how, playing (softRiff (soft.first, soft.second), 8.0, riffHits()), 240, 0);
        report ("the strummed chords", how, playing (softChords (soft.first, soft.second), 4.0, chordHits()), (long) (0.075 * FS), 0);
    }
    for (const int shift : { 0, -32, 32 })
    {
        const char* how = shift == 0 ? "" : shift < 0 ? "heard 32 samples early" : "heard 32 samples late";
        report ("the strummed chords", how, playing (chords(), 4.0, chordHits()), (long) (0.075 * FS), shift);
        report ("the six plucks", how, playing (plucks(), 1.5, pluckHits()), 96, shift);
    }

    // nothing found that is not there: what is taken after the first sound's own attack
    const auto quiet = [] (const char* what, const Sig& x, double seconds)
    {
        const auto r = run (x, x, { { 0, true, 6.0f } }, 64);
        long first = -1, after = 0; for (const auto& e : r.events) { if (first < 0) first = e.at; else ++after; }
        std::printf ("{\"test\":\"nothing\",\"what\":\"%s\",\"seconds\":%.0f,\"first\":%ld,\"after\":%ld}\n", what, seconds, first, after);
    };
    for (const double hz : { 41.2, 82.41, 110.0, 440.0, 1318.5 }) { char what[48]; std::snprintf (what, sizeof (what), "a steady tone at %.0f Hz", hz); quiet (what, sine (hz, 20.0, 0.3), 20.0); }
    {
        const std::pair<const char*, const std::vector<double>*> held[] = { { "E", &openE }, { "A", &openA }, { "D", &openD }, { "G", &openG }, { "E5", &chordE5 }, { "A5", &chordA5 }, { "D5", &chordD5 } };
        uint32_t seed = 700;
        for (const auto& c : held)
        {
            std::vector<double> x;
            for (size_t k = 0; k < c.second->size(); ++k) add (x, (long) ((double) k * 0.012 * FS), string ((*c.second)[k], (int) (8.0 * FS), seed++, 0.9985), 0.2);
            char what[64]; std::snprintf (what, sizeof (what), "a chord struck once and held (%s)", c.first);
            quiet (what, bareOf (x, (size_t) (8.0 * FS)), 8.0);
        }
        // a note held with the hand shaking it: its level up and down 2 dB five times a second
        Sig shaken = sine (196.0, 10.0, 0.3); for (size_t i = 0; i < shaken.size(); ++i) shaken[i] *= (float) std::pow (10.0, 0.05 * 2.0 * std::sin (twoPi * 5.0 * (double) i / FS));
        quiet ("a tone whose level goes up and down 2 dB five times a second", shaken, 10.0);
    }
    quiet ("steady noise", noise (10.0, 0.3f, 31), 10.0);
    quiet ("steady noise far under any playing (90 dB under full scale)", noise (10.0, 3.0e-5f, 32), 10.0);
    quiet ("silence", Sig ((size_t) (10.0 * FS), 0.0f), 10.0);
}

//==============================================================================
// Harder made-up playing (docs/nam-plan.md 5e section 14, step D1d). TOLD, NOT CHECKED, but for the low notes with a
// sharp edge: the detector's constants stay free to move when a real guitar has been played through it. No recording is
// read here either.

/** The second kind of made-up string, written for the real-time review of the Doubler (5e 14) and taken from it as it
    was: a sum of partials as a pickup sees a plucked string. Their sizes fall as one over the number, with the notches
    of where the string is plucked and where the pickup stands; each is a little sharp of a whole multiple, as on a
    stiff string; the high ones die sooner (`bright`: 0.3 dull, 1 middling, 3 bright). It begins at once, with no burst
    of noise, and keeps its top far longer than the Karplus-Strong string above. `mute`: how many times sooner all of
    it dies. Not a guitar either. */
std::vector<double> string2 (double f0, int n, uint32_t seed, double bright, double mute = 1.0)
{
    Lcg r (seed * 7919u + 3u); std::vector<double> out ((size_t) n, 0.0);
    const double pluck = 0.10 + 0.06 * (0.5 + 0.5 * (double) r.unit()), pick = 0.18 + 0.05 * (double) r.unit(), stiff = 4.0e-5 + 6.0e-5 * (0.5 + 0.5 * (double) r.unit());
    for (int k = 1; k <= 60; ++k)
    {
        const double f = k * f0 * std::sqrt (1.0 + stiff * k * k); if (f > 14000.0) break;
        const double w = twoPi * f / FS, dies = std::exp (-mute * (0.6 + 0.004 / bright * k * k) / FS);
        double size = std::sin (k * 3.14159265 * pluck) * std::sin (k * 3.14159265 * pick) / k, turn = 0.0;
        for (int i = 0; i < n; ++i) { out[(size_t) i] += size * std::sin (turn); turn += w; size *= dies; }
    }
    double most = 0; for (const double v : out) most = std::max (most, std::fabs (v));
    for (auto& v : out) v *= 0.7 / most;
    return out;
}

struct Piece { std::vector<double> x; std::vector<long> hits; long window = 96; };

/** A muted riff of the second kind: the riff above, 48 hits, each string dying forty times sooner. */
Piece riff2 (double bright)
{
    Piece p; long at = 0; const int step = 6000; uint32_t seed = 300;
    const std::vector<double>* seq[] = { &chordE5, &chordE5, &chordE5, &chordE5, &chordA5, &chordA5, &chordD5, &chordD5 };
    for (int rep = 0; rep < 3; ++rep)
        for (const auto* c : seq)
            for (int h = 0; h < 2; ++h, at += step)
            {
                p.hits.push_back (at);
                for (const double f : *c) add (p.x, at, string2 (f, step, seed++, bright, 40.0), 1.0 / 3.0, 48);
            }
    return p;
}
/** Strums of the second kind: the chords above, each ringing until the next is struck, the strings `apartMs` apart. A
    strum is found if an attack is taken from 1 ms before its first string to 75 ms after. */
Piece strums2 (double bright, double apartMs)
{
    Piece p; long at = 0; const long beat = (long) (0.6 * FS); p.window = (long) (0.075 * FS); uint32_t seed = 100;
    const std::vector<double>* seq[] = { &openE, &openA, &openD, &openG };
    for (const auto* c : seq)
        for (int s = 0; s < 4; ++s, at += beat)
        {
            p.hits.push_back (at);
            for (size_t k = 0; k < c->size(); ++k)
            {
                const size_t which = s % 2 == 0 ? k : c->size() - 1 - k;
                add (p.x, at + (long) ((double) k * apartMs * 0.001 * FS), string2 ((*c)[which], (int) (s == 3 ? 2 * beat : beat + 480), seed++, bright), (s % 2 == 0 ? 0.6 : 0.45) / (double) c->size() * 2.0, 480);
            }
        }
    return p;
}
/** Single notes every 400 ms: each left ringing under the next two, or stopped as the next begins. Found within 10 ms. */
Piece notes2 (double bright, bool ringingOn)
{
    Piece p; p.window = 480; uint32_t seed = 500;
    const double notes[] = { 110.0, 146.83, 196.0, 164.81, 246.94, 220.0, 329.63, 196.0 };
    for (int k = 0; k < 24; ++k)
    {
        const long at = (long) (k * 0.4 * FS); p.hits.push_back (at);
        add (p.x, at, string2 (notes[k % 8], (int) ((ringingOn ? 1.2 : 0.4) * FS), seed++, bright), 0.4, 480);
    }
    return p;
}
/** Seven chords of the second kind, each struck once (its strings 12 ms apart) and held 8 s. */
Piece held2 (double bright)
{
    Piece p; p.window = (long) (0.075 * FS); uint32_t seed = 900; long at = 0;
    const std::vector<double>* held[] = { &openE, &openA, &openD, &openG, &chordE5, &chordA5, &chordD5 };
    for (const auto* c : held)
    {
        p.hits.push_back (at);
        for (size_t k = 0; k < c->size(); ++k) add (p.x, at + (long) ((double) k * 0.012 * FS), string2 ((*c)[k], (int) (8.0 * FS) - 4800, seed++, bright), 0.2, 2400);
        at += (long) (8.0 * FS);
    }
    return p;
}

/** A made-up pickup and cable: one resonance at 4 kHz and 12 dB an octave above it, at half the level. The second kind
    of string has partials to 14 kHz, which no pickup gives; hiss is added after this, where an input's hiss comes in. */
Sig throughAMadeUpPickup (const Sig& x)
{
    const double w0 = twoPi * 4000.0 / FS, al = std::sin (w0) / 4.0, c = std::cos (w0), a0 = 1.0 + al;
    const double b0 = (1.0 - c) / 2.0 / a0, b1 = (1.0 - c) / a0, a1 = -2.0 * c / a0, a2 = (1.0 - al) / a0;
    Sig y (x.size()); double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    for (size_t i = 0; i < x.size(); ++i) { const double v = b0 * x[i] + b1 * x1 + b0 * x2 - a1 * y1 - a2 * y2; x2 = x1; x1 = x[i]; y2 = y1; y1 = v; y[i] = (float) (0.5 * v); }
    return y;
}

/** What is heard: the playing at `level`, through the made-up pickup or not, with hiss (every sample by chance between
    plus and minus `hiss`) under it. */
Sig heardOf (const std::vector<double>& x, double level, float hiss, bool pickup, size_t tail = 24000)
{
    Sig h (x.size() + tail, 0.0f);
    for (size_t i = 0; i < x.size(); ++i) h[i] = (float) (level * x[i]);
    if (pickup) h = throughAMadeUpPickup (h);
    if (hiss > 0.0f) { Lcg r (77); for (auto& v : h) v += hiss * r.unit(); }
    return h;
}
long takenAfterTheFirst (const Sig& x) { const auto r = run (x, x, { { 0, true, 6.0f } }, 64); return r.events.empty() ? 0 : (long) r.events.size() - 1; }

void harderPlaying()
{
    const std::pair<const char*, double> kinds[] = { { "dull", 0.3 }, { "middling", 1.0 }, { "bright", 3.0 } };
    const char* names[] = { "a muted riff, eight hits a second", "strums, the strings 12 ms apart", "strums, the strings 3 ms apart", "single notes, each ringing on under the next two", "single notes, each stopped as the next begins", "seven chords held 8 s each" };
    std::vector<Piece> pieces;      // (six of each kind)
    for (const auto& k : kinds) { pieces.push_back (riff2 (k.second)); pieces.push_back (strums2 (k.second, 12.0)); pieces.push_back (strums2 (k.second, 3.0)); pieces.push_back (notes2 (k.second, true)); pieces.push_back (notes2 (k.second, false)); pieces.push_back (held2 (k.second)); }

    // the second kind of string, bare and through the made-up pickup, as it comes and at a tenth, with hiss under it
    for (const int pickup : { 0, 1 })
        for (const auto& lh : { std::pair<double, float> { 1.0, 0.0f }, { 1.0, 0.0003f }, { 1.0, 0.001f }, { 0.1, 0.0f }, { 0.1, 0.0003f }, { 0.1, 0.001f } })
            for (int w = 0; w < 6; ++w)
                for (int k = 0; k < 3; ++k)
                {
                    const Piece& p = pieces[(size_t) (k * 6 + w)];
                    const Sig h = heardOf (p.x, lh.first, lh.second, pickup != 0);
                    const auto r = run (h, h, { { 0, true, 6.0f } }, 1, FS, true);
                    const auto f = match (r.events, p.hits, p.window);
                    std::printf ("{\"test\":\"second\",\"what\":\"%s\",\"kind\":\"%s\",\"pickup\":%d,\"level\":%g,\"hiss\":%g,\"largest\":%.5f,\"hits\":%zu,\"found\":%d,\"within2ms\":%d,\"extra\":%d}\n",
                                 names[w], kinds[k].first, pickup, lh.first, (double) lh.second, (double) largestOf (h, 0, (long) h.size()), p.hits.size(), f.found, f.within, f.extra);
                }

    // the level at which soft playing is lost: the test's own riff struck softly and dully, and the second kind's dull strings
    for (const double level : { 1.0, 0.1, 0.03, 0.01, 0.003, 0.001, 0.0003 })
    {
        const auto tell = [level] (const char* what, const Sig& h, const std::vector<long>& hits, long window)
        {
            const auto r = run (h, h, { { 0, true, 6.0f } }, 1, FS, true);
            const auto f = match (r.events, hits, window);
            std::printf ("{\"test\":\"lost\",\"what\":\"%s\",\"level\":%g,\"largest\":%.6f,\"hits\":%zu,\"found\":%d,\"extra\":%d}\n", what, level, (double) largestOf (h, 0, (long) h.size()), hits.size(), f.found, f.extra);
        };
        tell ("the test's riff as it comes", heardOf (riff(), level, 0.0f, false), riffHits(), 96);
        tell ("the test's riff, every string struck softly: dulled above 500 Hz, coming up over 2 ms", heardOf (softRiff (500.0, 2.0), level, 0.0f, false), riffHits(), 240);
        tell ("the second kind, dull: the muted riff", heardOf (pieces[0].x, level, 0.0f, false), pieces[0].hits, pieces[0].window);
        tell ("the second kind, dull: single notes ringing on", heardOf (pieces[3].x, level, 0.0f, false), pieces[3].hits, pieces[3].window);
    }

    // low notes with one sharp edge in each turn of the wave, 20 s each: CHECKED from 41.2 Hz up (5e 14)
    for (const double hz : { 30.87, 36.71, 41.2, 46.25, 55.0, 61.74, 82.41, 110.0, 196.0 })
    {
        Sig saw ((size_t) (20.0 * FS)), click (saw.size(), 0.0f); double turn = 0;
        for (size_t i = 0; i < saw.size(); ++i) { saw[i] = (float) (0.3 * (2.0 * turn - 1.0)); turn += hz / FS; if (turn >= 1.0) { turn -= 1.0; click[i] = 0.3f; } }
        std::printf ("{\"test\":\"edge\",\"what\":\"a sawtooth\",\"hz\":%.2f,\"seconds\":20,\"after\":%ld}\n", hz, takenAfterTheFirst (saw));
        std::printf ("{\"test\":\"edge\",\"what\":\"one click in each turn\",\"hz\":%.2f,\"seconds\":20,\"after\":%ld}\n", hz, takenAfterTheFirst (click));
    }

    // a chord held 8 s whose strings then end dead, each in one sample, 12 ms after one another (no hand does that; a
    // gate or a dropout before the amp could): what is taken at the ends
    {
        std::vector<double> x; uint32_t seed = 900;
        for (size_t k = 0; k < openE.size(); ++k) add (x, (long) ((double) k * 0.012 * FS), string (openE[k], (int) (8.0 * FS), seed++, 0.9975), 0.2);
        Sig h = bareOf (x, x.size() + 48000); for (auto& v : h) v *= 0.3f;
        const auto r = run (h, h, { { 0, true, 6.0f } }, 64);
        long atTheEnds = 0; for (const auto& e : r.events) atTheEnds += e.at >= (long) (7.9 * FS);
        std::printf ("{\"test\":\"dead\",\"taken\":%zu,\"atTheEnds\":%ld}\n", r.events.size(), atTheEnds);
    }

    // noise in a narrow band (a resonance on random numbers), 10 s each at a level of 0.1
    for (const double centre : { 500.0, 2000.0, 5000.0 })
        for (const double width : { 10.0, 50.0, 300.0 })
        {
            Lcg r (9); Sig x ((size_t) (10.0 * FS));
            const double R = std::exp (-3.14159265 * width / FS), c = 2.0 * R * std::cos (twoPi * centre / FS);
            double y1 = 0, y2 = 0, sum = 0;
            for (auto& v : x) { const double y = (double) r.unit() + c * y1 - R * R * y2; y2 = y1; y1 = y; v = (float) y; sum += y * y; }
            const double g = 0.1 / std::sqrt (sum / (double) x.size()); for (auto& v : x) v = (float) (v * g);
            std::printf ("{\"test\":\"band\",\"centre\":%.0f,\"width\":%.0f,\"seconds\":10,\"after\":%ld}\n", centre, width, takenAfterTheFirst (x));
        }
}

/** No attack is split, at Spread 5: for every attack found, the fade has ended before that attack's own copy comes out at
    the nearer of the two distances. `margin` is how many samples before. */
void noAttackIsSplit()
{
    const auto report = [] (const char* what, const Playing& p, long window)
    {
        static Doubler d; d.prepare (FS); const int fade = d.fadeSamples();
        const auto r = run (p.played, p.heard, { { 0, true, 5.0f } }, 1, FS, true);
        long least = longerThanAny, split = 0, counted = 0, late = 0;
        for (const long hit : p.hits)
            for (const auto& e : r.events)
                if (e.attack && e.at >= hit - 48 && e.at <= hit + window)
                {
                    // the fade is over (the new tap alone) from sample e.at + fade - 1; the hit's copy begins at hit + the nearer distance
                    const long margin = hit + std::min (e.distance, e.before) - (e.at + fade - 1);
                    least = std::min (least, margin); split += margin < 0; ++counted; late += e.at - hit > 96;
                    break;
                }
        std::printf ("{\"test\":\"split\",\"what\":\"%s\",\"hits\":%zu,\"attacks\":%ld,\"split\":%ld,\"leastMarginMs\":%.3f,\"foundLaterThan2ms\":%ld,\"fadeMs\":%.3f,\"nearestMs\":%.3f}\n",
                     what, p.hits.size(), counted, split, (double) least / 48.0, late, fade / 48.0, r.least / 48.0);
    };
    {   // the riff five times over: 245 hits
        std::vector<double> x; std::vector<long> hits; const auto one = riff();
        for (int k = 0; k < 5; ++k) { const long at = (long) x.size(); add (x, at, one, 1.0); for (const long h : riffHits()) hits.push_back (at + h); }
        report ("the muted riff, five times over", playing (x, 8.0, hits), 96);
    }
    report ("the six plucks", playing (plucks(), 1.5, pluckHits()), 96);
    report ("the strummed chords", playing (chords(), 4.0, chordHits()), (long) (0.075 * FS));
}

/** No click. (a) Through every change of distance the playing makes. (b) On, off and Spread thrown end to end at 200
    places chosen by a fixed seed. (c) What a change adds above 6 and 10 kHz. */
void noClick()
{
    std::vector<double> ring; { uint32_t seed = 9; for (int k = 0; k < 40; ++k) add (ring, (long) (k * 0.5 * FS), string (k % 2 ? 110.0 : 196.0, (int) (0.75 * FS), seed++, 0.996), 0.5, 240); }
    std::vector<long> ringHits; for (int k = 0; k < 40; ++k) ringHits.push_back ((long) (k * 0.5 * FS));
    struct Named { const char* what; Playing p; };
    const Named plays[] = { { "the muted riff through the made-up amp", playing (riff(), 8.0, riffHits()) }, { "the strummed chords through the made-up amp", playing (chords(), 4.0, chordHits()) },
                            { "the six plucks through the made-up amp", playing (plucks(), 1.5, pluckHits()) }, { "plucked strings left ringing, through the made-up amp", playing (ring, 3.0, ringHits) },
                            { "the muted riff, bare", [] { auto p = playing (riff(), 8.0, riffHits()); p.played = p.heard; return p; }() },
                            { "plucked strings left ringing, bare", [&] { auto p = playing (ring, 3.0, ringHits); p.played = p.heard; return p; }() } };
    // (a) and (c)
    for (const auto& n : plays)
    {
        const Sig top6 = above (n.p.played, 6000.0), top10 = above (n.p.played, 10000.0);
        for (const float spread : spreads)
        {
            const auto r = run (n.p.played, n.p.heard, { { 0, true, spread } }, 1, FS, true);
            const long total = (long) n.p.played.size();
            static Doubler d; d.prepare (FS); const long fade = d.fadeSamples();
            std::printf ("{\"test\":\"changes\",\"what\":\"%s\",\"spread\":%.1f,\"changes\":%zu,\"largestStep\":%.6f,\"played\":%.6f,\"ratio\":%.4f", n.what, (double) spread, r.events.size(),
                         (double) largestStep (r.second, 0, total), (double) largestStep (n.p.played, 0, total), (double) (largestStep (r.second, 0, total) / largestStep (n.p.played, 0, total)));
            // the sound at the top during each change against the stretch just before it; and the same two stretches of
            // the old tap had it played on (what the sound does by itself)
            for (int band = 0; band < 2; ++band)
            {
                const Sig& hp = band == 0 ? top6 : top10; const Sig hs = above (r.second, band == 0 ? 6000.0 : 10000.0);
                // (the loudest the played sound itself is at the top, in any stretch as long as a fade: a change whose
                //  top is 60 dB or more under that is counted apart. There the old tap is a note that has rung out, with
                //  next to nothing at the top to compare with)
                double loudest = 1.0e-30; for (long a = 0; a + fade <= total; a += fade / 2) loudest = std::max (loudest, power (hp, a, a + fade));
                double sumChange = 0, sumNone = 0, worstChange = -1.0e9, worstNone = -1.0e9, quietWorst = -1.0e9; int count = 0, quiet = 0;
                for (const auto& e : r.events)
                {
                    const long a = e.at, o = e.at - e.before;
                    if (o - fade < 0 || a + fade > total) continue;
                    const double before = power (hs, a - fade, a), during = power (hs, a, a + fade), oldBefore = power (hp, o - fade, o), oldDuring = power (hp, o, o + fade);
                    const double under = 10.0 * std::log10 (std::max (1.0e-30, during) / loudest);
                    if (under < -60.0 || before < 1.0e-25 || oldBefore < 1.0e-25 || oldDuring < 1.0e-25) { ++quiet; quietWorst = std::max (quietWorst, under); continue; }
                    const double change = 10.0 * std::log10 (std::max (1.0e-30, during) / before), none = 10.0 * std::log10 (oldDuring / oldBefore);
                    sumChange += change; sumNone += none; worstChange = std::max (worstChange, change); worstNone = std::max (worstNone, none); ++count;
                }
                std::printf (",\"top%d\":{\"count\":%d,\"change\":%.2f,\"changeWorst\":%.2f,\"none\":%.2f,\"noneWorst\":%.2f,\"quiet\":%d,\"quietWorstUnderTheLoudest\":%.1f}", band == 0 ? 6 : 10, count,
                             sumChange / std::max (1, count), count ? worstChange : 0.0, sumNone / std::max (1, count), count ? worstNone : 0.0, quiet, quiet ? quietWorst : 0.0);
            }
            std::printf (",\"heap\":%ld}\n", r.heap);
        }
    }
    // (b)
    const Sig heardRiff = repeated (bareOf (riff(), riff().size()), (size_t) (20.0 * FS));
    struct Thrown { const char* what; Sig played, heard; double hz; };
    const Thrown thrown[] = { { "sine 110 Hz", sine (110.0, 20.0), heardRiff, 110 }, { "sine 330 Hz", sine (330.0, 20.0), heardRiff, 330 }, { "sine 988 Hz", sine (988.0, 20.0), heardRiff, 988 },
                              { plays[3].what, plays[3].p.played, plays[3].p.heard, 0 }, { plays[5].what, plays[5].p.played, plays[5].p.heard, 0 },
                              { plays[0].what, plays[0].p.played, plays[0].p.heard, 0 }, { plays[1].what, plays[1].p.played, plays[1].p.heard, 0 } };
    for (const auto& in : thrown)
    {
        const long total = (long) in.played.size();
        const float steady = largestStep (in.played, 0, total);
        for (const int cut : cuts)
        {
            Lcg rnd (2024); std::vector<Change> changes; long at = 4800; int count = 0;
            for (; count < 200; ++count)
            {
                // (on, off, and Spread from end to end; now and then before the last ramp or fade has ended)
                const int what = rnd.below (6);
                changes.push_back ({ at % (total - 9600) + 4800, what != 1, what == 2 ? 5.0f : what == 4 ? 20.0f : what == 5 ? 5.0f + 0.01f * (float) rnd.below (1501) : (count % 2 ? 20.0f : 5.0f) });
                at += rnd.below (4) == 0 ? 200 + rnd.below (1000) : 1500 + rnd.below (5000);
                if (at >= total - 9600) break;
            }
            const auto r = run (in.played, in.heard, changes, cut);
            const float worst = largestStep (r.second, 0, total);
            // (what there is above 6 kHz in the loudest 3 ms of the second take, against the played sound's own level in 3 ms)
            const Sig top = above (r.second, 6000.0); double loudestTop = 1.0e-30;
            for (long a = 4800; a + 144 <= total; a += 72) loudestTop = std::max (loudestTop, power (top, a, a + 144));
            const double own = (double) rms (in.played, 0, total);
            std::printf ("{\"test\":\"click\",\"what\":\"%s\",\"hz\":%.0f,\"cut\":\"%s\",\"changes\":%d,\"distances\":%ld,\"largestStep\":%.6f,\"steady\":%.6f,\"ratio\":%.4f,\"topDb\":%.1f,\"heap\":%ld}\n",
                         in.what, in.hz, cutName (cut), (int) changes.size(), r.fades, (double) worst, (double) steady, (double) (worst / steady), 10.0 * std::log10 (loudestTop / 144.0 / (own * own)), r.heap);
        }
    }
}

/** Spread turned with nothing struck: a new distance, by one fade, within the wait. */
void spreadTurned()
{
    static Doubler d; d.prepare (FS); const long wait = d.waitSamples(), fade = d.fadeSamples();
    {
        // a steady tone (its start is the one attack); Spread to 15 at 2 s; to 5 at 4 s and to 20 ten ms later, inside the wait
        const Sig x = sine (110.0, 6.0, 0.3);
        const auto r = run (x, x, { { 0, true, 6.0f }, { 96000, true, 15.0f }, { 192000, true, 5.0f }, { 192480, true, 20.0f } }, 1, FS, true);
        std::string list;
        for (const auto& e : r.events) { char t[96]; std::snprintf (t, sizeof (t), "%s{\"at\":%ld,\"ms\":%.4f,\"attack\":%d}", list.empty() ? "" : ",", e.at, e.distance / 48.0, (int) e.attack); list += t; }
        long fading = 0; for (long i = 96000; i < 96000 + 2 * fade; ++i) fading += ! r.pure[(size_t) i];
        std::printf ("{\"test\":\"turn\",\"events\":[%s],\"fadingSamplesAfterTheFirstTurn\":%ld,\"fadeSamples\":%ld,\"waitSamples\":%ld,\"ratio\":%.4f}\n", list.c_str(), fading, fade, wait,
                     (double) (largestStep (r.second, 4800, (long) x.size()) / largestStep (x, 0, (long) x.size())));
    }
    {
        // the knob turned from one end to the other and back over four seconds, under ringing strings that nothing strikes anew in `heard`
        std::vector<double> ring; { uint32_t seed = 9; for (int k = 0; k < 12; ++k) add (ring, (long) (k * 0.5 * FS), string (k % 2 ? 110.0 : 196.0, (int) (0.75 * FS), seed++, 0.996), 0.5, 240); }
        const Sig x = throughAMadeUpAmp (ring, 3.0); const Sig silent (x.size(), 0.0f);
        std::vector<Change> changes { { 0, true, 5.0f } };
        for (long at = 48000; at < 48000 + 4 * 48000; at += 64) { const double t = (double) (at - 48000) / (4.0 * FS); changes.push_back ({ at, true, (float) (5.0 + 15.0 * (t < 0.5 ? 2.0 * t : 2.0 - 2.0 * t)) }); }
        const auto r = run (x, silent, changes, 64);
        long leastGap = longerThanAny; for (size_t k = 1; k < r.events.size(); ++k) leastGap = std::min (leastGap, r.events[k].at - r.events[k - 1].at);
        std::printf ("{\"test\":\"turning\",\"turns\":%ld,\"attacks\":%ld,\"leastGapMs\":%.2f,\"leastMs\":%.3f,\"mostMs\":%.3f,\"ratio\":%.4f,\"heap\":%ld}\n", r.turns, r.attacks, (double) leastGap / 48.0, r.least / 48.0, r.most / 48.0,
                     (double) (largestStep (r.second, 0, (long) x.size()) / largestStep (x, 0, (long) x.size())), r.heap);
    }
}

/** Bad and awkward input, in `played`, in `heard` and in both: every sample out a number, none a denormal. 10 s each,
    the Doubler on, and switched and turned throughout. */
void numbers()
{
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    const auto with = [inf, nan] (Sig s) { Lcg r (77); for (size_t i = 500; i < s.size(); i += 3000 + (size_t) r.below (9000)) s[i] = r.below (3) == 0 ? nan : r.below (2) ? inf : -inf; return s; };
    const Sig n = noise (10.0, 0.5f, 11);
    const auto huge = [&n] { Sig s = n; const float sizes[] = { 1.0e20f, 1.0e30f, 3.0e37f, 3.0e38f }; int k = 0;      // (a piece of 64 at each size and sign, a second apart)
                             for (size_t at = 24000; at + 64 <= s.size(); at += 48000, ++k) for (size_t i = 0; i < 64; ++i) s[at + i] = (k % 2 ? -1.0f : 1.0f) * sizes[(k / 2) % 4]; return s; };
    const Sig heardRiff = repeated (bareOf (riff(), riff().size()), n.size());
    const std::pair<const char*, Sig> kinds[] = {
        { "silence", Sig (n.size(), 0.0f) }, { "a steady offset", Sig (n.size(), 0.7f) }, { "a full-scale square", squareWave() }, { "noise", n },
        { "a signal at 1e-39", [&n] { Sig s (n.size()); Lcg r (3); for (auto& v : s) { const uint32_t u = (r.next() & 0x000fffffu) | (r.below (2) ? 0x80000000u : 0u); std::memcpy (&v, &u, 4); } return s; }() },
        { "noise with infinities and not-a-numbers", with (n) }, { "silence with infinities and not-a-numbers", with (Sig (n.size(), 0.0f)) },
        { "noise with pieces at 1e20, 1e30, 3e37 and 3e38 of both signs", huge() } };
    for (const auto& kind : kinds)
        for (int where = 0; where < 3; ++where)
            for (int switched = 0; switched < 2; ++switched)
            {
                const Sig& played = where == 1 ? n : kind.second; const Sig& heard = where == 0 ? heardRiff : kind.second;
                std::vector<Change> changes { { 0, true, 6.0f } };
                if (switched) { Lcg r (5); for (long at = 3000; at < (long) played.size() - 9000; at += 2000 + r.below (4000)) changes.push_back ({ at, r.below (3) != 0, 5.0f + 0.1f * (float) r.below (151) }); changes.push_back ({ (long) played.size() - 6000, true, 6.0f }); }
                const auto r = run (played, heard, changes, 0);
                long notFinite = 0, denormal = 0, badIn = 0, copiedWhileOff = 0, denormalIn = 0; float largest = 0, largestIn = 0, largestTaken = 0;
                for (size_t i = 0; i < r.second.size(); ++i)
                {
                    const float v = r.second[i], in = played[i]; const bool own = std::memcmp (&v, &in, 4) == 0;
                    badIn += ! std::isfinite (in) || ! std::isfinite (heard[i]); denormalIn += std::fpclassify (in) == FP_SUBNORMAL || std::fpclassify (heard[i]) == FP_SUBNORMAL;
                    // (off, `second` is the copy of `played`, bit for bit: what is not a number there is the input's own, and the amp's last look is after it)
                    if (! std::isfinite (v)) { if (own && switched) ++copiedWhileOff; else ++notFinite; }
                    else { if (std::fpclassify (v) == FP_SUBNORMAL) { if (own && switched) ++copiedWhileOff; else ++denormal; } largest = std::max (largest, std::fabs (v)); }
                    if (std::isfinite (in)) { largestIn = std::max (largestIn, std::fabs (in)); if (std::fabs (in) < Doubler::tooLarge) largestTaken = std::max (largestTaken, std::fabs (in)); }
                }
                std::printf ("{\"test\":\"numbers\",\"what\":\"%s\",\"where\":\"%s\",\"switched\":%d,\"notFinite\":%ld,\"denormal\":%ld,\"badIn\":%ld,\"denormalsIn\":%ld,\"copiedWhileOff\":%ld,\"largest\":%.6g,\"largestIn\":%.6g,\"largestTaken\":%.6g,"
                             "\"distances\":%ld,\"leastMs\":%.3f,\"mostMs\":%.3f,\"heap\":%ld}\n",
                             kind.first, where == 0 ? "played" : where == 1 ? "heard" : "played and heard", switched, notFinite, denormal, badIn, denormalIn, copiedWhileOff, (double) largest, (double) largestIn, (double) largestTaken,
                             r.fades, r.least / 48.0, r.most / 48.0, r.heap);
            }
}

/** The same bits however the blocks are cut, through playing, switching and turning; the same on a second run; and
    clear() in the middle is a fresh start. */
void sameBitsHoweverCut()
{
    const Playing p = playing (allThePlaying(), 6.0);
    Lcg rnd (99); std::vector<Change> changes { { 0, false, 6.0f } };
    for (long at = 1000; at < (long) p.played.size() - 20000; at += 300 + rnd.below (20000)) changes.push_back ({ at, rnd.below (4) != 0, 5.0f + 0.01f * (float) rnd.below (1501) });
    uint64_t prints[4] = {}; long heap = 0, fades[4] = {}; int k = 0;
    for (const int cut : { 64, 32, 0, 1 }) { const auto r = run (p.played, p.heard, changes, cut); fades[k] = r.fades; prints[k++] = printOf (r.second); heap += r.heap; }
    std::printf ("{\"test\":\"cuts\",\"changes\":%d,\"distances\":[%ld,%ld,%ld,%ld],\"print64\":\"%016llx\",\"print32\":\"%016llx\",\"print1to64\":\"%016llx\",\"print1\":\"%016llx\",\"heap\":%ld}\n",
                 (int) changes.size(), fades[0], fades[1], fades[2], fades[3], (unsigned long long) prints[0], (unsigned long long) prints[1], (unsigned long long) prints[2], (unsigned long long) prints[3], heap);
    const auto again = run (p.played, p.heard, changes, 64);
    std::printf ("{\"test\":\"again\",\"same\":%d}\n", (int) (printOf (again.second) == prints[0]));
    {
        static Doubler a, b; a.set (true, 11.5f); a.prepare (FS); b.set (true, 11.5f); b.prepare (FS);
        Sig ya (p.played.size()), yb (p.played.size());
        for (long at = 0; at + 64 <= 192000; at += 64) a.process (p.played.data() + at, p.heard.data() + at, ya.data() + at, 64);
        const long drawnBefore = a.fadesBegun();
        a.clear(); const bool stillOn = a.active(); const int atStart = a.distanceNow();
        for (long at = 0; at + 64 <= 192000; at += 64) { a.process (p.played.data() + at, p.heard.data() + at, ya.data() + at, 64); b.process (p.played.data() + at, p.heard.data() + at, yb.data() + at, 64); }
        std::printf ("{\"test\":\"clear\",\"activeAfter\":%d,\"sameAsFresh\":%d,\"distancesBefore\":%ld,\"distanceAfterClearMs\":%.4f,\"sameDistancesAsFresh\":%d}\n", (int) stillOn, (int) sameBits (ya, yb, 0, 192000), drawnBefore, atStart / 48.0,
                     (int) (a.fadesBegun() == b.fadesBegun() && a.distanceNow() == b.distanceNow()));
    }
}

/** Other rates: the times in milliseconds, whole samples at each, and the distance inside the ring. The playing is muted
    notes eight a second, made at the rate. */
void rates()
{
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0, 384000.0 })
    {
        const long step = (long) (0.125 * rate); const int hitsCount = 80;
        std::vector<double> x; std::vector<long> hits;
        for (int k = 0; k < hitsCount; ++k) { hits.push_back (k * step); for (const double f : chordE5) add (x, k * step, string (f, (int) step, (uint32_t) (900 + k), 0.97, rate), 1.0 / 3.0, (int) (0.001 * rate)); }
        const Sig bare = bareOf (x, x.size());
        static Doubler d; d.prepare (rate); const double perMs = d.samplesPerMs();
        for (const float spread : { 5.0f, 20.0f })
        {
            const auto r = run (bare, bare, { { 0, true, spread } }, 1, rate, true);
            const auto c = theCopyIn (bare, r);
            const int base = (int) ((double) spread * perMs + 0.5); int leastDrawn = 1 << 30, mostDrawn = -(1 << 30), found = 0; double worstLate = 0;
            for (const auto& e : r.events) { leastDrawn = std::min (leastDrawn, e.distance - base); mostDrawn = std::max (mostDrawn, e.distance - base); }
            for (const long hit : hits) for (const auto& e : r.events) if (e.attack && e.at >= hit && e.at <= hit + (long) (0.002 * rate)) { ++found; worstLate = std::max (worstLate, (double) (e.at - hit) / perMs); break; }
            long notFinite = 0; for (const float v : r.second) notFinite += ! std::isfinite (v);
            std::printf ("{\"test\":\"rate\",\"rate\":%.0f,\"spread\":%.1f,\"hits\":%d,\"found\":%d,\"worstLateMs\":%.3f,\"draws\":%zu,\"leastMs\":%.4f,\"mostMs\":%.4f,\"leastDrawnMs\":%.4f,\"mostDrawnMs\":%.4f,\"mostSamples\":%d,\"ring\":%d,"
                         "\"fadeMs\":%.4f,\"waitMs\":%.4f,\"nearestMs\":%.4f,\"farthestMs\":%.4f,\"checked\":%ld,\"wrong\":%ld,\"notFinite\":%ld,\"sampleMs\":%.5f}\n",
                         rate, (double) spread, hitsCount, found, worstLate, r.events.size(), r.least / perMs, r.most / perMs, leastDrawn / perMs, mostDrawn / perMs, r.most, Doubler::ringSize,
                         d.fadeSamples() / perMs, d.waitSamples() / perMs, d.nearestSamples() / perMs, d.farthestSamples() / perMs, c.checked, c.wrong, notFinite, 1.0 / perMs);
        }
    }
    // the ramp's length at each rate: on at a known sample, when is the second take fully there
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        static Doubler d; d.set (false, 6.0f); d.prepare (rate); Sig x ((size_t) rate, 0.25f), y (x.size()); long full = -1;
        d.set (true, 6.0f);
        for (long at = 0; at < (long) x.size(); ++at) { d.process (x.data() + at, x.data() + at, y.data() + at, 1); if (full < 0 && d.mixNow() >= 1.0f) full = at + 1; }
        std::printf ("{\"test\":\"ramp\",\"rate\":%.0f,\"ms\":%.3f}\n", rate, (double) full * 1000.0 / rate);
    }
}

/** What it costs: a piece of 64, on and off. Each piece is timed in seven runs of the same ten seconds and the least
    of the seven is that piece's time (the Mac is shared: the least is the work, the rest is the Mac). */
void cost()
{
    Playing p = playing (chords(), 4.0); p.played.resize ((size_t) (10.0 * FS), 0.0f); p.heard.resize (p.played.size(), 0.0f);
    const Sig& x = p.played; const Sig& h = p.heard;
    const int pieces = (int) (x.size() / 64);
    for (int on = 0; on < 2; ++on)
    {
        std::vector<double> least ((size_t) pieces, 1.0e9); Sig y (x.size()); static Doubler d;
        double wholeRun = 1.0e12; uint64_t print = 0; long distances = 0;
        for (int pass = 0; pass < 25; ++pass)
        {
            d.set (on != 0, 6.0f); d.prepare (FS);
            const auto t0 = std::chrono::steady_clock::now();
            for (int q = 0; q < pieces; ++q) { d.set (on != 0, 6.0f); d.process (x.data() + (size_t) q * 64, h.data() + (size_t) q * 64, y.data() + (size_t) q * 64, 64); }
            wholeRun = std::min (wholeRun, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count());
            print ^= printOf (y); distances = d.fadesBegun();      // (the work is used, so it is done)
        }
        for (int pass = 0; pass < 7; ++pass)
        {
            d.set (on != 0, 6.0f); d.prepare (FS);
            for (int q = 0; q < pieces; ++q)
            {
                const auto t0 = std::chrono::steady_clock::now();
                d.set (on != 0, 6.0f);
                d.process (x.data() + (size_t) q * 64, h.data() + (size_t) q * 64, y.data() + (size_t) q * 64, 64);
                const double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count();
                least[(size_t) q] = std::min (least[(size_t) q], us);
            }
        }
        double worst = 0; for (const double v : least) worst = std::max (worst, v);
        // (the clock's tick: the least time it can tell from none)
        double tick = 1.0e9; for (int k = 0; k < 200000; ++k) { const auto t0 = std::chrono::steady_clock::now(); const double v = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count(); if (v > 0) tick = std::min (tick, v); }
        // the plain copy of a piece into a ring, for the plan's "at off no more than the copy into the ring"
        double copy = 1.0e12; { static float ring[8192]; uint32_t w = 0;
            for (int pass = 0; pass < 25; ++pass) { const auto t0 = std::chrono::steady_clock::now();
                for (int q = 0; q < pieces; ++q) { for (int i = 0; i < 64; ++i) ring[(w + (uint32_t) i) & 8191u] = x[(size_t) q * 64 + (size_t) i]; w += 64; std::memcpy (y.data() + (size_t) q * 64, x.data() + (size_t) q * 64, 256); __asm__ volatile ("" : : "r" (ring), "r" (y.data()) : "memory"); }
                copy = std::min (copy, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count()); } }
        std::printf ("{\"test\":\"cost\",\"on\":%d,\"pieces\":%d,\"distances\":%ld,\"averageMicros\":%.4f,\"worstMicros\":%.4f,\"tickMicros\":%.4f,\"plainCopyMicros\":%.4f,\"bytes\":%zu,\"print\":\"%016llx\"}\n",
                     on, pieces, distances, wholeRun / pieces, worst, tick, copy / pieces, sizeof (Doubler), (unsigned long long) print);
    }
}

//==============================================================================
// the listening files
void writeWav (const std::string& path, const Sig& left, const Sig& right, int distances = 0)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr) { std::printf ("{\"test\":\"listen\",\"error\":\"could not write %s\"}\n", path.c_str()); return; }
    const uint32_t bytes = (uint32_t) left.size() * 6u;
    const auto u32 = [f] (uint32_t v) { std::fwrite (&v, 4, 1, f); };
    const auto u16 = [f] (uint16_t v) { std::fwrite (&v, 2, 1, f); };
    std::fwrite ("RIFF", 1, 4, f); u32 (36u + bytes); std::fwrite ("WAVEfmt ", 1, 8, f);
    u32 (16); u16 (1); u16 (2); u32 (48000); u32 (48000 * 6); u16 (6); u16 (24);
    std::fwrite ("data", 1, 4, f); u32 (bytes);
    float largest = 0;
    for (size_t i = 0; i < left.size(); ++i)
        for (const float v : { left[i], right[i] })
        {
            largest = std::max (largest, std::fabs (v));
            const int32_t s = (int32_t) std::lround (std::max (-1.0, std::min (1.0, (double) v)) * 8388607.0);
            const unsigned char b[3] = { (unsigned char) (s & 0xff), (unsigned char) ((s >> 8) & 0xff), (unsigned char) ((s >> 16) & 0xff) };
            std::fwrite (b, 1, 3, f);
        }
    std::fclose (f);
    std::printf ("{\"test\":\"listen\",\"file\":\"%s\",\"seconds\":%.2f,\"largest\":%.3f,\"leftDb\":%.2f,\"rightDb\":%.2f,\"distances\":%d}\n", path.c_str(), (double) left.size() / FS, (double) largest,
                 db (rms (left, 0, (long) left.size())), db (rms (right, 0, (long) right.size())), distances);
    std::fflush (stdout);
}

/** For the owner's ears (5e D2b), made-up playing only. Each file's name says what it is, so that the ones to compare
    sort together:
      <playing>__0_source__left_channel_only     the made-up playing in the left channel alone (what `ndsp_doubler.py listen` reads)
      <playing>__1_doubler_off                   the plain amp on both sides
      <playing>__spread_05.0ms__ours__right_as_loud      ours at each Spread: left the played take, right the second,
      <playing>__spread_05.0ms__ours__right_1.3dB_up     as loud as the left, and 1.3 dB louder as Neural DSP's is
      added_into_one_output/...                   each of those with its two sides added and halved: what a mix on one
                                                  output would get if the engine had no rule for it (5e section 5)
    `ndsp_doubler.py listen` puts Neural DSP's beside them as <playing>__spread_05.0ms__neural_dsp. */
void listen (const std::string& folder)
{
    struct Source { const char* name; Playing p; };
    const Source sources[] = { { "chords", playing (chords(), 4.0) }, { "riff", playing (riff(), 8.0) }, { "plucks", playing (plucks(), 1.5) } };
    const float up = 1.1614486f;        // 1.3 dB
    for (const auto& s : sources)
    {
        const Sig& d = s.p.played; const std::string name = folder + "/" + s.name + "__", one = folder + "/added_into_one_output/" + s.name + "__";
        const auto added = [] (const Sig& l, const Sig& r, float gain) { Sig sum (l.size()); for (size_t i = 0; i < l.size(); ++i) sum[i] = 0.5f * (l[i] + gain * r[i]); return sum; };
        writeWav (name + "0_source__left_channel_only.wav", d, Sig (d.size(), 0.0f));
        writeWav (name + "1_doubler_off.wav", d, d);
        for (const float spread : spreads)
        {
            const auto r = run (d, s.p.heard, { { 0, true, spread } }, 64);
            char at[32]; std::snprintf (at, sizeof (at), "spread_%04.1fms__ours__", (double) spread);
            Sig louder (d.size()); for (size_t i = 0; i < d.size(); ++i) louder[i] = up * r.second[i];
            writeWav (name + at + "right_as_loud.wav", d, r.second, (int) r.events.size());
            writeWav (name + at + "right_1.3dB_up.wav", d, louder, (int) r.events.size());
            { const Sig sum = added (d, r.second, 1.0f); writeWav (one + at + "right_as_loud.wav", sum, sum); }
            { const Sig sum = added (d, r.second, up); writeWav (one + at + "right_1.3dB_up.wav", sum, sum); }
        }
    }
}
}

int main (int argc, char** argv)
{
    malloc_logger = countHeap;
    flushDenormals (true);
    const std::string what = argc > 1 ? argv[1] : "";
    if (what == "listen" && argc > 2) { listen (argv[2]); return 0; }
    if (what != "measure")            { std::fprintf (stderr, "amp_doubler measure | listen <folder>\n"); return 2; }
    offIsUntouched();
    theCopy();
    theDistance();
    theAttacks();
    harderPlaying();
    noAttackIsSplit();
    noClick();
    spreadTurned();
    numbers();
    sameBitsHoweverCut();
    rates();
    cost();
    {
        countingThread = pthread_self(); const long before = heapCalls.load();
        { std::vector<float>* v = new std::vector<float> (1000); __asm__ volatile ("" : : "r" (v) : "memory"); delete v; }
        const long counted = heapCalls.load() - before; countingThread = nullptr;
        std::printf ("{\"test\":\"heap\",\"runs\":%ld,\"samples\":%ld,\"heapCalls\":%ld,\"aNewAndDeleteCounts\":%ld}\n", runsInAll, samplesInAll, heapInAll, counted);
    }
    std::printf ("{\"test\":\"done\"}\n");
    return 0;
}
