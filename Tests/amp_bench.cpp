// Phase 0 of docs/nam-plan.md: what a Neural Amp Modeler model costs on this Mac, measured with no audio device, no
// window and no sound. Built and run by Tests/amp_bench.py, which makes the models (random weights, Tests/amp_models.py).
// Nothing of Live Room or JUCE is in it: only NeuralAmpModelerCore and Eigen from third_party/.
//
//   amp_bench <file.nam> [more.nam ...]      one line of JSON per measurement
//
// What a "block" is here: every instance processed once, one after another on one thread, as the band's graph runs its
// players. Flat out: block after block with no pause (the kindest case: caches warm). Paced: one block every block
// period, sleeping in between, as a device asks for them (caches and the core's clock as they really are).
//
// On Windows (docs/windows-port-plan.md, step W3) the same program, with Windows' own calls where the Mac's stand:
// every such place is inside `#if defined (_WIN32)`. Heap calls are counted there since step W5 (docs/windows-port-plan.md
// 6.3) through the program's imports of the heap's three calls (Source/win/HeapCount.h).
#if defined (_WIN32)
 #define _USE_MATH_DEFINES   // (M_PI, which Microsoft's <cmath> gives only when asked)
#endif
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <string>
#include <thread>
#include <typeinfo>
#include <vector>

#if defined (_WIN32)
 #ifndef NOMINMAX
  #define NOMINMAX
 #endif
 #ifndef WIN32_LEAN_AND_MEAN
  #define WIN32_LEAN_AND_MEAN
 #endif
 #include <windows.h>
 #include <avrt.h>
 #pragma comment (lib, "avrt")
#else
#include <pthread.h>
#include <pthread/qos.h>
#include <mach/mach.h>
#include <mach/mach_time.h>
#include <mach/thread_policy.h>
#endif

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

#if defined (_WIN32)
// WINDOWS. Heap calls are counted through Source/win/HeapCount.h (which gives malloc_logger and pthread_self as the Mac has them).
#include "../Source/win/HeapCount.h"
constexpr bool heapCounted = true;
static std::atomic<pthread_t> countingThread { nullptr };
static std::atomic<long> heapCalls { 0 };
static void countHeap (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (countingThread.load (std::memory_order_relaxed) == pthread_self())
        heapCalls.fetch_add (1, std::memory_order_relaxed);
}

// The scheduling an audio device's thread has on Windows: the multimedia service's "Pro Audio" task, which is what
// Windows Audio's own thread is given (JUCE asks for the same) and what an ASIO driver's thread is commonly given.
static bool asAudioThread (double)
{
    DWORD index = 0;
    return AvSetMmThreadCharacteristicsW (L"Pro Audio", &index) != nullptr;
}

// A flat-out run's thread: ahead of ordinary work and never throttled to a low clock or a slow core, as the app's
// own measurement runs (platform::MeasuringPriority, Source/win/PlatformWin.cpp).
static void asFastThread()
{
    SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    THREAD_POWER_THROTTLING_STATE state {};
    state.Version = THREAD_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = THREAD_POWER_THROTTLING_EXECUTION_SPEED;
    state.StateMask = 0;
    SetThreadInformation (GetCurrentThread(), ThreadPowerThrottling, &state, (DWORD) sizeof (state));
}
#else
constexpr bool heapCounted = true;
// Every malloc, realloc and free in the process passes this hook when it is set (what MallocStackLogging uses).
// Counted only on the thread that is processing, between the two marks.
typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
extern malloc_logger_t* malloc_logger;
// (Which thread is "processing" is a plain atomic and not a thread_local: the first touch of a thread_local allocates,
// and that allocation would come back in here.)
static std::atomic<pthread_t> countingThread { nullptr };
static std::atomic<long> heapCalls { 0 };
static void countHeap (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (countingThread.load (std::memory_order_relaxed) == pthread_self())
        heapCalls.fetch_add (1, std::memory_order_relaxed);
}

// The scheduling an audio device's thread has: so many microseconds of work in every block period, not to be put off.
// With it a paced run is not pushed aside by other work on the Mac, as the band's audio thread is not.
static bool asAudioThread (double periodSeconds)
{
    mach_timebase_info_data_t base; mach_timebase_info (&base);
    const double ticksPerSecond = 1.0e9 * (double) base.denom / (double) base.numer;
    thread_time_constraint_policy_data_t policy;
    policy.period = (uint32_t) (periodSeconds * ticksPerSecond);
    policy.computation = (uint32_t) (periodSeconds * 0.5 * ticksPerSecond);
    policy.constraint = (uint32_t) (periodSeconds * ticksPerSecond);
    policy.preemptible = 1;
    return thread_policy_set (mach_thread_self(), THREAD_TIME_CONSTRAINT_POLICY, (thread_policy_t) &policy, THREAD_TIME_CONSTRAINT_POLICY_COUNT) == KERN_SUCCESS;
}
#endif

using Clock = std::chrono::steady_clock;
static double micros (Clock::duration d) { return std::chrono::duration<double, std::micro> (d).count(); }

// A paced run's wait for the moment the next block is due.
#if defined (_WIN32)
// (Windows' plain sleep wakes on its own tick, a millisecond at best and commonly 15: no way to pace blocks of
//  1.3 ms. A waitable timer of the high resolution kind, Windows 10 1803 and later, wakes within a fraction of a
//  millisecond; where Windows has none, the plain sleep.)
static void waitUntil (Clock::time_point when)
{
    static const HANDLE timer = CreateWaitableTimerExW (nullptr, nullptr, 0x00000002 /* CREATE_WAITABLE_TIMER_HIGH_RESOLUTION */, TIMER_ALL_ACCESS);
    const auto left = std::chrono::duration_cast<std::chrono::nanoseconds> (when - Clock::now()).count() / 100;   // (in Windows' units of 100 ns)

    if (left <= 0)
        return;

    LARGE_INTEGER due;
    due.QuadPart = -left;   // (negative: from now)

    if (timer != nullptr && SetWaitableTimer (timer, &due, 0, nullptr, nullptr, FALSE))
        WaitForSingleObject (timer, INFINITE);
    else
        std::this_thread::sleep_until (when);
}
#else
static void waitUntil (Clock::time_point when) { std::this_thread::sleep_until (when); }
#endif

struct Stats { double mean = 0, median = 0, p99 = 0, worst = 0; };

static Stats statsOf (std::vector<double>& t)
{
    Stats s;
    if (t.empty()) return s;
    std::sort (t.begin(), t.end());
    double sum = 0; for (auto v : t) sum += v;
    s.mean = sum / (double) t.size();
    s.median = t[t.size() / 2];
    s.p99 = t[std::min (t.size() - 1, (size_t) ((double) t.size() * 0.99))];
    s.worst = t.back();
    return s;
}

// A guitar-like signal: a few strings' worth of partials that die away and are struck again, with a little noise.
static void fillInput (std::vector<NAM_SAMPLE>& in, long& n, double rate)
{
    static uint32_t seed = 12345;
    for (auto& x : in)
    {
        const double t = (double) n / rate, strike = std::fmod (t, 0.5);
        double v = 0;
        for (int h = 1; h <= 6; ++h) v += std::sin (2.0 * M_PI * 110.0 * h * t) / h;
        seed = seed * 1664525u + 1013904223u;
        v = v * 0.25 * std::exp (-strike * 4.0) + ((double) (seed >> 8) / 8388608.0 - 1.0) * 0.002;
        x = (NAM_SAMPLE) v; ++n;
    }
}

struct Run { std::string file, size; int instances, block; bool paced; double seconds; int repeats; };

static void measure (const Run& r)
{
    const double rate = 48000.0;
    std::vector<std::unique_ptr<nam::DSP>> models;
    double loadMs = 0, resetMs = 0;
    std::string kind;

    for (int i = 0; i < r.instances; ++i)
    {
        nam::DspLoadOptions options; options.prewarm = false;
        auto t0 = Clock::now();
        auto m = nam::get_dsp (std::filesystem::path (r.file), options);
        auto t1 = Clock::now();
        if (auto* slim = dynamic_cast<nam::SlimmableModel*> (m.get()))
            slim->SetSlimmableSize (r.size == "lite" ? 0.0 : 1.0);
        m->SetPrewarmOnReset (true);
        auto t2 = Clock::now();
        m->Reset (rate, r.block);   // (sizes it for the block and warms it up: the work a loader thread does)
        auto t3 = Clock::now();
        if (i == 0) { loadMs = micros (t1 - t0) / 1000.0; resetMs = micros (t3 - t2) / 1000.0; kind = typeid (*m).name(); }
        models.push_back (std::move (m));
    }

    std::vector<NAM_SAMPLE> in ((size_t) r.block), out ((size_t) r.block);
    NAM_SAMPLE* inP = in.data(); NAM_SAMPLE* outP = out.data();
    const long blocks = (long) (r.seconds * rate / r.block);
    std::vector<double> times; times.reserve ((size_t) blocks);
    long n = 0, heap = 0; double peak = 0, worstOfAll = 0; bool finite = true;
    const auto period = std::chrono::duration_cast<Clock::duration> (std::chrono::duration<double> (r.block / rate));
    Stats s; s.median = 1.0e12;

    // The Mac is rarely idle (other work takes the cores for a moment and a block is measured long): the run is
    // repeated, the figures of the quietest repetition are the model's own cost, and the worst block of all
    // repetitions is kept beside them for what the Mac was doing.
    if (r.paced && ! asAudioThread (r.block / rate))
        std::fprintf (stderr, "the audio thread's scheduling was refused\n");

    for (int rep = 0; rep < r.repeats; ++rep)
    {
        times.clear();
        auto next = Clock::now();

        for (long b = -200; b < blocks; ++b)   // (200 blocks first that are not counted)
        {
            fillInput (in, n, rate);
            if (r.paced) { next += period; waitUntil (next); }
            if (b == 0) heapCalls = 0;
            countingThread = pthread_self();
            const auto t0 = Clock::now();
            for (auto& m : models) m->process (&inP, &outP, r.block);
            const auto t1 = Clock::now();
            countingThread = nullptr;
            if (b >= 0) times.push_back (micros (t1 - t0));
            for (auto v : out) { finite = finite && std::isfinite ((double) v); peak = std::max (peak, std::abs ((double) v)); }
        }

        heap += heapCalls.load();
        const auto one = statsOf (times);
        worstOfAll = std::max (worstOfAll, one.worst);
        if (one.median < s.median) s = one;
    }

    const double blockMicros = 1.0e6 * r.block / rate;
    std::printf ("{\"file\":\"%s\",\"size\":\"%s\",\"kind\":\"%s\",\"instances\":%d,\"block\":%d,\"paced\":%d,\"blocks\":%ld,"
                 "\"meanMicros\":%.2f,\"medianMicros\":%.2f,\"p99Micros\":%.2f,\"worstMicros\":%.2f,\"worstOfAllMicros\":%.2f,\"blockMicros\":%.1f,"
                 "\"medianPercent\":%.2f,\"worstPercent\":%.2f,\"loadMs\":%.2f,\"resetMs\":%.2f,\"heapCalls\":%ld,\"finite\":%d,\"peak\":%.4f,"
                 "\"supportsAnyRate\":%d,\"expectedRate\":%.0f,\"hasLoudness\":%d}\n",
                 r.file.substr (r.file.find_last_of ('/') + 1).c_str(), r.size.c_str(), kind.c_str(), r.instances, r.block, (int) r.paced, blocks,
                 s.mean, s.median, s.p99, s.worst, worstOfAll, blockMicros, 100.0 * s.median / blockMicros, 100.0 * s.worst / blockMicros,
                 loadMs, resetMs, heapCounted ? heap : -1L, (int) finite, peak,
                 (int) models[0]->SupportsArbitrarySampleRate(), models[0]->GetExpectedSampleRate(), (int) models[0]->HasLoudness());
    std::fflush (stdout);
}

int main (int argc, char** argv)
{
   #if defined (_WIN32)
    asFastThread();
    malloc_logger = countHeap;
   #else
    pthread_set_qos_class_self_np (QOS_CLASS_USER_INTERACTIVE, 0);   // (a performance core, as near to an audio thread as a plain program gets)
    malloc_logger = countHeap;
   #endif
    nam::activations::Activation::enable_fast_tanh();   // (as the NAM plugin does, and as Live Room's amp does)
    const bool quick = argc > 1 && std::string (argv[1]) == "--quick";
    const bool pacedOnly = argc > 1 && std::string (argv[1]) == "--paced";

    for (int a = quick || pacedOnly ? 2 : 1; a < argc; ++a)
    {
        const std::string file = argv[a];
        const bool container = file.find ("a2") != std::string::npos;
        for (const std::string size : container ? std::vector<std::string> { "full", "lite" } : std::vector<std::string> { "whole" })
        {
            try
            {
                // (each paced run on a thread of its own: a thread given the audio thread's scheduling keeps it)
                if (! pacedOnly)
                    for (int block : { 64, 512 })
                        for (int instances : { 1, 3, 6 })
                            measure ({ file, size, instances, block, false, 2.0, quick ? 2 : 7 });
                if (! quick)
                    for (int block : { 64, 512 })
                        for (int instances : { 1, 3, 6 })
                        {
                            std::thread one ([&] { measure ({ file, size, instances, block, true, block == 64 ? 4.0 : 3.0, 2 }); });
                            one.join();
                        }
            }
            catch (const std::exception& e) { std::printf ("{\"file\":\"%s\",\"error\":\"%s\"}\n", file.c_str(), e.what()); }
        }
    }
    return 0;
}
