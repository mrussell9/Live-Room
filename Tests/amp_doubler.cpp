// Tests/amp_doubler.py builds and runs this: Neural Amp Modeler's Doubler (amp::Doubler, Source/AmpDoubler.h,
// docs/nam-plan.md 5e) alone. A program of its own: no Live Room, no JUCE, no audio device, no sound. It makes its own
// signals (sines; plucked strings, chords and a muted riff by Karplus-Strong; random numbers), runs them through the
// doubler and prints what it measures, one JSON object a line. What the figures must be is in amp_doubler.py.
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
#include <pthread.h>
#include <string>
#include <utility>
#include <vector>

#include "AmpDoubler.h"

#if defined (__SSE__)
 #include <xmmintrin.h>
#endif

typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
extern malloc_logger_t* malloc_logger;

namespace
{
const double FS = 48000.0;
const double twoPi = 6.283185307179586476925;
using Sig = std::vector<float>;
using amp::Doubler;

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
/** A run of the doubler over a signal: the switch and Spread changed at the given places, the signal cut into pieces by
    `cut` (0: every length from 1 to 64 in turn; else that length), and also at every change, so that a change lands on
    the same sample however the pieces are cut. */
struct Change { long at; bool on; float spread; };
struct Result { Sig second; double tapLeast = 0, tapMost = 0, tapSum = 0; long tapCount = 0, held = 0, heap = 0; double worstSpeed = 0; bool activeAtEnd = false; };

long heapInAll = 0, runsInAll = 0, samplesInAll = 0;

Result run (const Sig& x, const std::vector<Change>& changes, int cut, double centre = Doubler::centreMs, double rate = FS, bool speed = false)
{
    static Doubler d;       // (32 kB: not on the stack of a test's helper)
    bool on = false; float spread = 10.0f; size_t next = 0;
    if (! changes.empty() && changes[0].at == 0) { on = changes[0].on; spread = changes[0].spread; next = 1; }
    d.set (on, spread); d.prepare (rate); d.setCentreForTest (centre);      // (prepare snaps to the switch: no fade in)
    Result r; r.second.assign (x.size(), 0.0f);
    countingThread = pthread_self(); const long heapBefore = heapCalls.load();
    long at = 0; int len = 0; double last = d.tapNow();
    while (at < (long) x.size())
    {
        while (next < changes.size() && changes[next].at <= at) { on = changes[next].on; spread = changes[next].spread; ++next; }
        int n = cut > 0 ? cut : (len = len % 64 + 1);
        if (next < changes.size() && changes[next].at < at + n) n = (int) (changes[next].at - at);
        n = (int) std::min ((long) n, (long) x.size() - at);
        d.set (on, spread);
        d.process (x.data() + at, r.second.data() + at, n);
        if (d.active()) { r.tapSum += d.tapNow(); ++r.tapCount; if (speed && n == 1) r.worstSpeed = std::max (r.worstSpeed, std::fabs (d.tapNow() - last)); }
        last = d.tapNow();
        at += n;
    }
    r.heap = heapCalls.load() - heapBefore; countingThread = nullptr;
    heapInAll += r.heap; ++runsInAll; samplesInAll += (long) x.size();
    r.tapLeast = d.leastTap(); r.tapMost = d.mostTap(); r.held = d.heldAtABound(); r.activeAtEnd = d.active();
    return r;
}

double rms (const Sig& y, long a, long b) { double s = 0; for (long i = a; i < b; ++i) s += (double) y[(size_t) i] * y[(size_t) i]; return std::sqrt (s / (double) std::max (1L, b - a)); }
double db (double x) { return 20.0 * std::log10 (std::max (1.0e-12, x)); }
float largestOf (const Sig& y, long a, long b) { float m = 0; for (long i = a; i < b; ++i) m = std::max (m, std::fabs (y[(size_t) i])); return m; }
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

const int cuts[] = { 64, 32, 0 };
const char* cutName (int c) { return c == 64 ? "64" : c == 32 ? "32" : "1 to 64"; }

//==============================================================================
/** Off is untouched: `second` is `played` bit for bit from the first piece, and again 30 ms after switching off. */
void offIsUntouched()
{
    {   // a new object, prepared and never told anything, is off
        static Doubler fresh; fresh.prepare (FS); const auto x = noise (0.1, 0.5f, 1); Sig y (x.size(), 9.0f);
        for (long at = 0; at + 64 <= (long) x.size(); at += 64) fresh.process (x.data() + at, y.data() + at, 64);
        std::printf ("{\"test\":\"new\",\"same\":%d,\"active\":%d}\n", (int) sameBits (y, x, 0, (long) (x.size() / 64 * 64)), (int) fresh.active());
    }
    const auto x = noise (4.0, 0.5f, 3);
    for (const int cut : cuts)
    {
        const auto never = run (x, {}, cut);
        // on at 1 s, off at 2 s: from 2 s and 30 ms (and one sample) on, the input again
        const auto onOff = run (x, { { 48000, true, 10.0f }, { 96000, false, 10.0f } }, cut);
        const long back = 96000 + (long) (0.030 * FS);
        std::printf ("{\"test\":\"off\",\"cut\":\"%s\",\"neverOnSame\":%d,\"neverOnActive\":%d,\"differsWhileOn\":%d,\"sameBeforeOn\":%d,\"sameFrom30msAfterOff\":%d,\"activeAtEnd\":%d,\"heap\":%ld}\n",
                     cutName (cut), (int) sameBits (never.second, x, 0, (long) x.size()), (int) never.activeAtEnd, (int) ! sameBits (onOff.second, x, 60000, 96000),
                     (int) sameBits (onOff.second, x, 0, 48000), (int) sameBits (onOff.second, x, back, (long) x.size()), (int) onOff.activeAtEnd, never.heap + onOff.heap);
        // with Spread at 0 and the switch on: the same sound as off
        const auto zero = run (x, { { 0, true, 0.0f } }, cut);
        std::printf ("{\"test\":\"spreadZero\",\"cut\":\"%s\",\"same\":%d,\"active\":%d}\n", cutName (cut), (int) sameBits (zero.second, x, 0, (long) x.size()), (int) zero.activeAtEnd);
    }
}

/** The tap: between 9 and 30 ms at every Spread and every time behind that is rendered, for ten minutes; its speed. */
void theTap()
{
    const Sig x ((size_t) (600.0 * FS), 0.0f);
    for (const double centre : { 12.0, 18.0, 25.0 })
        for (const float spread : { 10.0f, 7.0f, 4.0f })
        {
            const auto r = run (x, { { 0, true, spread } }, 64, centre);
            std::printf ("{\"test\":\"tap\",\"centre\":%.0f,\"spread\":%.0f,\"minutes\":10,\"leastMs\":%.4f,\"mostMs\":%.4f,\"averageMs\":%.4f,\"held\":%ld}\n",
                         centre, (double) spread, r.tapLeast / 48.0, r.tapMost / 48.0, r.tapSum / (double) r.tapCount / 48.0, r.held);
        }
    // its speed, sample by sample, for two minutes (pieces of one sample, so that every step is seen)
    const Sig two ((size_t) (120.0 * FS), 0.0f);
    const auto r = run (two, { { 0, true, 10.0f } }, 1, Doubler::centreMs, FS, true);
    std::printf ("{\"test\":\"speed\",\"worstShareOfRealTime\":%.6f,\"cents\":%.3f}\n", r.worstSpeed, 1200.0 * std::log2 (1.0 + r.worstSpeed));
    // asked for nonsense: the bounds hold
    for (const double centre : { 0.0, 5.0, 60.0, 1.0e9 })
    {
        const auto b = run (Sig ((size_t) (60.0 * FS), 0.0f), { { 0, true, 10.0f } }, 64, centre);
        std::printf ("{\"test\":\"bounds\",\"asked\":%.0f,\"leastMs\":%.4f,\"mostMs\":%.4f,\"held\":%ld}\n", centre, b.tapLeast / 48.0, b.tapMost / 48.0, b.held);
    }
}

/** Pitch: a sine in; the second take's pitch every 100 ms against the played one, for a minute. */
void pitch()
{
    for (const double f : { 110.0, 330.0, 988.0 })
    {
        const auto x = sine (f, 101.0);
        const auto r = run (x, { { 0, true, 10.0f } }, 64);
        double worst = 0, least = 1e9, most = -1e9; int n = 0;
        for (long a = 48000; a + 4800 <= 61 * 48000L; a += 4800, ++n)
        {
            const double cents = 1200.0 * std::log2 (frequency (r.second, a, a + 4800) / f);
            worst = std::max (worst, std::fabs (cents)); least = std::min (least, cents); most = std::max (most, cents);
        }
        const double minute = 1200.0 * std::log2 (frequency (r.second, 48000, 61 * 48000L) / frequency (x, 48000, 61 * 48000L));
        const double whole = 1200.0 * std::log2 (frequency (r.second, 48000, (long) x.size()) / frequency (x, 48000, (long) x.size()));
        std::printf ("{\"test\":\"pitch\",\"hz\":%.0f,\"windows\":%d,\"flattest\":%.3f,\"sharpest\":%.3f,\"worst\":%.3f,\"overAMinute\":%.4f,\"overTheDriftsTurn\":%.4f,\"levelDb\":%.3f}\n",
                     f, n, least, most, worst, minute, whole, db (rms (r.second, 48000, (long) x.size()) / rms (x, 48000, (long) x.size())));
    }
}

/** Level: the second take against the played one over ten seconds; no sample of the right beyond the input's largest. */
void level()
{
    Sig strings; { const auto p = plucks(); strings.assign (p.size(), 0.0f); for (size_t i = 0; i < p.size(); ++i) strings[i] = (float) p[i]; strings.resize ((size_t) (10.0 * FS), 0.0f); }
    Sig ampish = throughAMadeUpAmp (chords(), 4.0); ampish.resize ((size_t) (10.0 * FS), 0.0f);
    // noise as wide as a guitar amp's sound is (the made-up cab's high cuts), and white noise to the top, which no cab gives
    Sig cabNoise; { std::vector<double> n ((size_t) (10.0 * FS)); Lcg r (5); for (auto& v : n) v = 0.2 * (double) r.unit(); cabNoise = throughAMadeUpAmp (n, 0.01); cabNoise.resize ((size_t) (10.0 * FS)); }
    const std::pair<const char*, Sig> inputs[] = { { "plucked strings", strings }, { "strummed chords through the made-up amp", ampish }, { "noise through the made-up cab", cabNoise }, { "white noise", noise (10.0, 0.5f, 7) },
                                                    { "a full-scale square", [] { Sig s ((size_t) (10.0 * FS)); for (size_t i = 0; i < s.size(); ++i) s[i] = (i / 109) % 2 ? 1.0f : -1.0f; return s; }() } };
    for (const auto& in : inputs)
        for (const float spread : { 10.0f, 7.0f, 4.0f, 0.5f })
        {
            const auto r = run (in.second, { { 0, true, spread } }, 64);
            const long a = 2400, b = (long) in.second.size();
            std::printf ("{\"test\":\"level\",\"what\":\"%s\",\"spread\":%.1f,\"secondDb\":%.3f,\"largest\":%.5f,\"largestIn\":%.5f}\n",
                         in.first, (double) spread, db (rms (r.second, a, b) / rms (in.second, a - (long) (Doubler::centreMs * 48.0), b - (long) (Doubler::centreMs * 48.0))),
                         (double) largestOf (r.second, 0, b), (double) largestOf (in.second, 0, b));
        }
}

/** The top of the second take: the cubic between samples dulls it a little, and by an amount that moves as the tap
    moves. A sine at each pitch for 20 s: the second take's level over all of it, and its least and most in 5 ms pieces. */
void theTop()
{
    for (const double f : { 1000.0, 2000.0, 4000.0, 6000.0, 8000.0, 10000.0, 15000.0 })
    {
        const auto x = sine (f, 20.0);
        const auto r = run (x, { { 0, true, 10.0f } }, 64);
        double least = 1e9, most = -1e9;
        for (long a = 48000; a + 240 <= (long) x.size(); a += 240) { const double v = db (rms (r.second, a, a + 240) / rms (x, a, a + 240)); least = std::min (least, v); most = std::max (most, v); }
        std::printf ("{\"test\":\"top\",\"hz\":%.0f,\"levelDb\":%.3f,\"leastDb\":%.3f,\"mostDb\":%.3f,\"largest\":%.5f}\n", f, db (rms (r.second, 48000, (long) x.size()) / rms (x, 48000, (long) x.size())), least, most, (double) largestOf (r.second, 48000, (long) x.size()));
    }
}

/** No click: on, off and Spread thrown end to end at 200 places chosen by a fixed seed, under a sine and a plucked string. */
void noClick()
{
    std::vector<double> p; { uint32_t seed = 9; for (int k = 0; k < 40; ++k) add (p, (long) (k * 0.5 * FS), string (k % 2 ? 110.0 : 196.0, (int) (0.75 * FS), seed++, 0.996), 0.5, 240); }
    Sig bare (p.size()); for (size_t i = 0; i < p.size(); ++i) bare[i] = (float) p[i];
    const std::pair<const char*, Sig> inputs[] = { { "sine 110 Hz", sine (110.0, 20.0) }, { "sine 330 Hz", sine (330.0, 20.0) }, { "sine 988 Hz", sine (988.0, 20.0) },
                                                    { "plucked strings through the made-up amp", throughAMadeUpAmp (p, 3.0) }, { "bare plucked strings", bare } };
    for (const auto& in : inputs)
    {
        const long total = (long) in.second.size();
        // the steady sound: the played one, and the second take left alone at Spread 10
        const float steady = std::max (largestStep (in.second, 0, total), largestStep (run (in.second, { { 0, true, 10.0f } }, 64).second, 0, total));
        for (const int cut : cuts)
        {
            Lcg rnd (2024); std::vector<Change> changes; long at = 4800;
            for (int k = 0; k < 200 && at < total - 4800; ++k)
            {
                // (end to end: on at 10, off, on at 0 then 10, Spread 10 to 0 and back, and now and then before the last ramp has ended)
                const int what = rnd.below (6);
                changes.push_back ({ at, what != 1, what == 2 || what == 4 ? 0.0f : what == 5 ? (float) rnd.below (11) : 10.0f });
                at += rnd.below (4) == 0 ? 200 + rnd.below (1000) : 1500 + rnd.below (5000);
            }
            const auto r = run (in.second, changes, cut);
            const float worst = largestStep (r.second, 0, total);
            std::printf ("{\"test\":\"click\",\"what\":\"%s\",\"cut\":\"%s\",\"changes\":%d,\"largestStep\":%.6f,\"steady\":%.6f,\"ratio\":%.4f,\"heap\":%ld}\n",
                         in.first, cutName (cut), (int) changes.size(), (double) worst, (double) steady, (double) (worst / steady), r.heap);
        }
    }
}

/** Bad and awkward input: every sample out a number, none a denormal. 10 s each, the Doubler on, and switched. */
void numbers()
{
    const float inf = std::numeric_limits<float>::infinity(), nan = std::numeric_limits<float>::quiet_NaN();
    const auto with = [inf, nan] (Sig s) { Lcg r (77); for (size_t i = 500; i < s.size(); i += 3000 + (size_t) r.below (9000)) s[i] = r.below (3) == 0 ? nan : r.below (2) ? inf : -inf; return s; };
    const Sig n = noise (10.0, 0.5f, 11);
    const std::pair<const char*, Sig> inputs[] = {
        { "silence", Sig ((size_t) (10.0 * FS), 0.0f) }, { "a steady offset", Sig ((size_t) (10.0 * FS), 0.7f) },
        { "a full-scale square", [] { Sig s ((size_t) (10.0 * FS)); for (size_t i = 0; i < s.size(); ++i) s[i] = (i / 109) % 2 ? 1.0f : -1.0f; return s; }() },
        { "noise", n }, { "a signal at 1e-39", [] { Sig s ((size_t) (10.0 * FS)); Lcg r (3); for (auto& v : s) { const uint32_t u = (r.next() & 0x000fffffu) | (r.below (2) ? 0x80000000u : 0u); std::memcpy (&v, &u, 4); } return s; }() },
        { "noise with infinities and not-a-numbers", with (n) }, { "silence with infinities and not-a-numbers", with (Sig ((size_t) (10.0 * FS), 0.0f)) } };
    for (const auto& in : inputs)
        for (int switched = 0; switched < 2; ++switched)
        {
            std::vector<Change> changes { { 0, true, 10.0f } };
            if (switched) { Lcg r (5); for (long at = 3000; at < (long) in.second.size() - 9000; at += 2000 + r.below (4000)) changes.push_back ({ at, r.below (3) != 0, (float) r.below (11) }); changes.push_back ({ (long) in.second.size() - 6000, true, 6.0f }); }
            const auto r = run (in.second, changes, 0);
            long notFinite = 0, denormal = 0, badIn = 0, badWhileOff = 0, denormalIn = 0; float largest = 0;
            for (size_t i = 0; i < r.second.size(); ++i)
            {
                const float v = r.second[i];
                badIn += ! std::isfinite (in.second[i]); denormalIn += std::fpclassify (in.second[i]) == FP_SUBNORMAL;
                // (off, `second` is the copy of `played`, bit for bit: what is not a number there is the input's own, and the amp's last look is after it)
                if (! std::isfinite (v)) { if (! std::isfinite (in.second[i]) && std::memcmp (&v, &in.second[i], 4) == 0 && switched) ++badWhileOff; else ++notFinite; }
                else { denormal += std::fpclassify (v) == FP_SUBNORMAL && std::memcmp (&v, &in.second[i], 4) != 0; largest = std::max (largest, std::fabs (v)); }
            }
            float largestIn = 0; for (const float v : in.second) if (std::isfinite (v)) largestIn = std::max (largestIn, std::fabs (v));
            std::printf ("{\"test\":\"numbers\",\"what\":\"%s\",\"switched\":%d,\"notFinite\":%ld,\"denormal\":%ld,\"notNumbersIn\":%ld,\"denormalsIn\":%ld,\"copiedWhileOff\":%ld,\"largest\":%.6g,\"largestIn\":%.6g,\"held\":%ld,\"heap\":%ld}\n",
                         in.first, switched, notFinite, denormal, badIn, denormalIn, badWhileOff, (double) largest, (double) largestIn, r.held, r.heap);
        }
}

/** The same bits however the blocks are cut, through switching and turning; and the heap. */
void sameBitsHoweverCut()
{
    const auto x = noise (30.0, 0.5f, 21);
    Lcg rnd (99); std::vector<Change> changes { { 0, false, 10.0f } };
    for (long at = 1000; at < (long) x.size() - 20000; at += 300 + rnd.below (20000)) changes.push_back ({ at, rnd.below (4) != 0, (float) rnd.below (101) / 10.0f });
    uint64_t prints[4] = {}; long heap = 0; int k = 0;
    for (const int cut : { 64, 32, 0, 1 }) { const auto r = run (x, changes, cut); prints[k++] = printOf (r.second); heap += r.heap; }
    std::printf ("{\"test\":\"cuts\",\"changes\":%d,\"print64\":\"%016llx\",\"print32\":\"%016llx\",\"print1to64\":\"%016llx\",\"print1\":\"%016llx\",\"heap\":%ld}\n",
                 (int) changes.size(), (unsigned long long) prints[0], (unsigned long long) prints[1], (unsigned long long) prints[2], (unsigned long long) prints[3], heap);
    // and the same on every run: a fixed start
    const auto again = run (x, changes, 64);
    std::printf ("{\"test\":\"again\",\"same\":%d}\n", (int) (printOf (again.second) == prints[0]));
    // clear() in the middle is a fresh start: what follows is what a new doubler gives
    {
        static Doubler a, b; a.set (true, 10.0f); a.prepare (FS); b.set (true, 10.0f); b.prepare (FS);
        Sig ya (x.size()), yb (x.size());
        for (long at = 0; at + 64 <= 96000; at += 64) a.process (x.data() + at, ya.data() + at, 64);
        a.clear(); const bool stillOn = a.active();
        for (long at = 0; at + 64 <= 96000; at += 64) { a.process (x.data() + at, ya.data() + at, 64); b.process (x.data() + at, yb.data() + at, 64); }
        std::printf ("{\"test\":\"clear\",\"activeAfter\":%d,\"sameAsFresh\":%d}\n", (int) stillOn, (int) sameBits (ya, yb, 0, 96000));
    }
}

/** Other rates: the times in milliseconds, and that the tap stays inside the ring. */
void rates()
{
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0, 384000.0 })
        for (const double centre : { 12.0, 18.0, 25.0 })
        {
            const auto x = sine (330.0, 30.0, 0.5, rate);
            const auto r = run (x, { { 0, true, 10.0f } }, 64, centre, rate);
            static Doubler d; d.prepare (rate);
            long notFinite = 0; for (const float v : r.second) notFinite += ! std::isfinite (v);
            std::printf ("{\"test\":\"rate\",\"rate\":%.0f,\"centre\":%.0f,\"leastMs\":%.4f,\"mostMs\":%.4f,\"mostSamples\":%.1f,\"ring\":%d,\"held\":%ld,\"notFinite\":%ld,\"levelDb\":%.3f}\n",
                         rate, centre, r.tapLeast / d.samplesPerMs(), r.tapMost / d.samplesPerMs(), r.tapMost, Doubler::ringSize, r.held, notFinite,
                         db (rms (r.second, (long) rate, (long) x.size()) / rms (x, (long) rate, (long) x.size())));
        }
    // the ramp's length at each rate: on at a known sample, when is the second take fully there
    for (const double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        static Doubler d; d.set (false, 10.0f); d.prepare (rate); Sig x ((size_t) rate, 0.25f), y (x.size()); long full = -1;
        d.set (true, 10.0f);
        for (long at = 0; at < (long) x.size(); ++at) { d.process (x.data() + at, y.data() + at, 1); if (full < 0 && d.mixNow() >= 1.0f) full = at + 1; }
        std::printf ("{\"test\":\"ramp\",\"rate\":%.0f,\"ms\":%.3f}\n", rate, (double) full * 1000.0 / rate);
    }
}

/** What it costs: a piece of 64, on and off. Each piece is timed in seven runs of the same ten seconds and the least
    of the seven is that piece's time (the Mac is shared: the least is the work, the rest is the Mac). */
void cost()
{
    Sig x = throughAMadeUpAmp (chords(), 4.0); x.resize ((size_t) (10.0 * FS), 0.0f);
    const int pieces = (int) (x.size() / 64);
    for (int on = 0; on < 2; ++on)
    {
        std::vector<double> least ((size_t) pieces, 1.0e9); Sig y (x.size()); static Doubler d;
        double wholeRun = 1.0e12; uint64_t print = 0;
        for (int pass = 0; pass < 25; ++pass)
        {
            d.set (on != 0, 10.0f); d.prepare (FS);
            const auto t0 = std::chrono::steady_clock::now();
            for (int p = 0; p < pieces; ++p) { d.set (on != 0, 10.0f); d.process (x.data() + (size_t) p * 64, y.data() + (size_t) p * 64, 64); }
            wholeRun = std::min (wholeRun, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count());
            print ^= printOf (y);       // (the work is used, so it is done)
        }
        for (int pass = 0; pass < 7; ++pass)
        {
            d.set (on != 0, 10.0f); d.prepare (FS);
            for (int p = 0; p < pieces; ++p)
            {
                const auto t0 = std::chrono::steady_clock::now();
                d.set (on != 0, 10.0f);
                d.process (x.data() + (size_t) p * 64, y.data() + (size_t) p * 64, 64);
                const double us = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count();
                least[(size_t) p] = std::min (least[(size_t) p], us);
            }
        }
        double worst = 0; for (const double v : least) worst = std::max (worst, v);
        // (the clock's tick: the least time it can tell from none)
        double tick = 1.0e9; for (int k = 0; k < 200000; ++k) { const auto t0 = std::chrono::steady_clock::now(); const double v = std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count(); if (v > 0) tick = std::min (tick, v); }
        // the plain copy of a piece into a ring, for the plan's "at off no more than the copy into the ring"
        double copy = 1.0e12; { static float ring[8192]; uint32_t w = 0;
            for (int pass = 0; pass < 25; ++pass) { const auto t0 = std::chrono::steady_clock::now();
                for (int p = 0; p < pieces; ++p) { for (int i = 0; i < 64; ++i) ring[(w + (uint32_t) i) & 8191u] = x[(size_t) p * 64 + (size_t) i]; w += 64; std::memcpy (y.data() + (size_t) p * 64, x.data() + (size_t) p * 64, 256); __asm__ volatile ("" : : "r" (ring), "r" (y.data()) : "memory"); }
                copy = std::min (copy, std::chrono::duration<double, std::micro> (std::chrono::steady_clock::now() - t0).count()); } }
        std::printf ("{\"test\":\"cost\",\"on\":%d,\"pieces\":%d,\"averageMicros\":%.4f,\"worstMicros\":%.4f,\"tickMicros\":%.4f,\"plainCopyMicros\":%.4f,\"bytes\":%zu,\"print\":\"%016llx\"}\n",
                     on, pieces, wholeRun / pieces, worst, tick, copy / pieces, sizeof (Doubler), (unsigned long long) print);
    }
}

//==============================================================================
// the listening files
void writeWav (const std::string& path, const Sig& left, const Sig& right)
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
    std::printf ("{\"test\":\"listen\",\"file\":\"%s\",\"seconds\":%.2f,\"largest\":%.3f,\"leftDb\":%.2f,\"rightDb\":%.2f}\n", path.c_str(), (double) left.size() / FS, (double) largest,
                 db (rms (left, 0, (long) left.size())), db (rms (right, 0, (long) right.size())));
    std::fflush (stdout);
}

/** The files are named after the question each answers, so that they sort into the order to listen in:
      1_how_far_behind    the second take 12, 18 or 25 ms behind (two guitars apart, Spread 10), and the Doubler off
      2_apart_or_wide     the two placings of 5e 5.5 from the same playing, the second take 18 ms behind
      3_spread            Spread 10, 7 and 4 (two guitars apart, 18 ms)
      4_into_one_output   the two placings with their sides added and halved: what one output would get with no rule
      0_source            the made-up playing in the left channel alone (what `ndsp_doubler.py render` reads) */
void listen (const std::string& folder)
{
    const std::pair<const char*, Sig> sources[] = { { "chords", throughAMadeUpAmp (chords(), 4.0) }, { "riff", throughAMadeUpAmp (riff(), 8.0) }, { "plucks", throughAMadeUpAmp (plucks(), 1.5) } };
    for (const auto& s : sources)
    {
        const Sig& d = s.second; const std::string name = std::string ("__") + s.first + "__";
        const auto secondTake = [&d] (double centre, float spread) { return run (d, { { 0, true, spread } }, 64, centre).second; };
        // B, one guitar made wide (5e 5.5): the played take in the middle, the second take added on one side and taken
        // away on the other (w = 1), all of it turned down 3 dB so that a side is as loud as the plain amp's
        const auto wide = [&d] (const Sig& c, Sig& l, Sig& r) { l.resize (d.size()); r.resize (d.size()); for (size_t i = 0; i < d.size(); ++i) { l[i] = 0.70710678f * (d[i] + c[i]); r[i] = 0.70710678f * (d[i] - c[i]); } };
        const auto added = [] (const Sig& l, const Sig& r) { Sig one (l.size()); for (size_t i = 0; i < l.size(); ++i) one[i] = 0.5f * (l[i] + r[i]); return one; };
        Sig l, r;

        writeWav (folder + "/0_source" + name + "left_channel_only.wav", d, Sig (d.size(), 0.0f));

        writeWav (folder + "/1_how_far_behind" + name + "doubler_off.wav", d, d);
        for (const double centre : { 12.0, 18.0, 25.0 })
            writeWav (folder + "/1_how_far_behind" + name + std::to_string ((int) centre) + "ms.wav", d, secondTake (centre, 10.0f));

        const Sig c = secondTake (18.0, 10.0f);
        writeWav (folder + "/2_apart_or_wide" + name + "two_guitars_apart.wav", d, c);
        wide (c, l, r);
        writeWav (folder + "/2_apart_or_wide" + name + "one_wide_guitar.wav", l, r);

        for (const float spread : { 10.0f, 7.0f, 4.0f })
            writeWav (folder + "/3_spread" + name + std::to_string ((int) spread) + ".wav", d, secondTake (18.0, spread));

        { const Sig one = added (d, c); writeWav (folder + "/4_into_one_output" + name + "two_guitars_apart.wav", one, one); }
        { const Sig one = added (l, r); writeWav (folder + "/4_into_one_output" + name + "one_wide_guitar.wav", one, one); }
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
    theTap();
    pitch();
    level();
    theTop();
    noClick();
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
