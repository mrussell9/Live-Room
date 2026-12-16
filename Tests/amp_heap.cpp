// Tests/amp_heap.py builds and runs this: for each amp sound file given, how many heap calls NeuralAmpModelerCore
// makes on the thread inside nam::DSP::process, counted from the very first piece after the loader's work, as
// Source/Amp.cpp does that work (loadNam and Model::findRest: read, the size chosen, Reset (48000, 64) with warming,
// four pieces of silence). 3000 pieces of 64 samples, then 3000 of every length from 1 to 64. A program of its own:
// no Live Room, no audio device, no sound. docs/realtime-rules.md 3.4 says what the count decides.
//
// Heap calls: every malloc, realloc and free in the process passes `malloc_logger` when it is set (the hook the
// system's own allocation logging uses); they are counted only while this thread is inside process().
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>
#if defined (_WIN32)
 #include <malloc.h>
 #include "../Source/win/HeapCount.h"   // (Windows: counts through the program's imports of the heap's three calls; docs/realtime-rules.md 9.3)
#else
 #include <pthread.h>
#endif

#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"
#include "NAM/activations.h"

#if ! defined (_WIN32)
typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
extern malloc_logger_t* malloc_logger;
#endif

#if defined (_WIN32)
static const char* const kSeparators = "/\\";
#else
static const char* const kSeparators = "/";
#endif

static std::atomic<pthread_t> countingThread { nullptr };
static std::atomic<long> heapCalls { 0 };

static void countHeap (uint32_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uint32_t)
{
    if (countingThread.load (std::memory_order_relaxed) == pthread_self())
        heapCalls.fetch_add (1, std::memory_order_relaxed);
}

#if defined (_WIN32)
// The count is only worth a 0 if it sees each way the program asks for memory. Each of these is counted on this thread and
// must come to at least 1 (the rows of kind "control"); amp_heap.py refuses every 0 after a control that counted nothing.
// `volatile` keeps the compiler from dropping a pair it can see through.
static long counted (void (*body) ())
{
    heapCalls = 0;
    countingThread = pthread_self();
    body();
    countingThread = nullptr;
    return heapCalls.load();
}

static void* volatile sink;
static void viaNew()            { sink = new char[4096]; delete[] (char*) sink; }
static void viaMalloc()         { sink = std::malloc (4096); std::free (sink); }
static void viaRealloc()        { void* p = std::malloc (64); p = std::realloc (p, 8192); sink = p; std::free (p); }
static void viaAligned()        { sink = _aligned_malloc (4096, 32); _aligned_free (sink); }   // (what Eigen asks for under AVX2)
static void viaVector()         { std::vector<float> v (1000); sink = v.data(); }
static void viaAlignedNew()     { struct alignas (32) Wide { float f[8]; }; sink = new Wide; delete (Wide*) sink; }
#endif

int main (int argc, char** argv)
{
    malloc_logger = countHeap;

   #if defined (_WIN32)
    {
        const long n = counted (viaNew), m = counted (viaMalloc), r = counted (viaRealloc), a = counted (viaAligned), v = counted (viaVector), w = counted (viaAlignedNew);
        std::printf ("{\"control\":\"new\",\"calls\":%ld}\n{\"control\":\"malloc and free\",\"calls\":%ld}\n{\"control\":\"realloc\",\"calls\":%ld}\n"
                     "{\"control\":\"_aligned_malloc and _aligned_free (32)\",\"calls\":%ld}\n{\"control\":\"std::vector\",\"calls\":%ld}\n{\"control\":\"new of a 32-aligned type\",\"calls\":%ld}\n",
                     n, m, r, a, v, w);
    }
   #endif
    nam::activations::Activation::enable_fast_tanh();   // (as Live Room's amp does)

    for (int a = 1; a < argc; ++a)
        for (const double size : { 1.0, 0.0 })   // (a sound that holds two sizes: both)
        {
            const std::string file = argv[a];
            const auto name = file.substr (file.find_last_of (kSeparators) + 1);

            try
            {
                nam::dspData data;
                nam::DspLoadOptions options;
                options.prewarm = false;
                auto dsp = nam::get_dsp (std::filesystem::path (file), data, options);
                auto* slim = dynamic_cast<nam::SlimmableModel*> (dsp.get());

                if (slim == nullptr && size == 0.0)
                    continue;

                if (slim != nullptr)
                    slim->SetSlimmableSize (size);

                dsp->SetPrewarmOnReset (true);
                dsp->Reset (48000.0, 64);
                float in[64] = {}, out[64] = {};
                float* inP = in;
                float* outP = out;

                for (int i = 0; i < 4; ++i)
                    dsp->process (&inP, &outP, 64);

                long first = 0, total = 0, n = 0;
                bool finite = true;
                unsigned seed = 1;
                double micros = 0;

                for (int piece = 0; piece < 6000; ++piece)
                {
                    const int frames = piece < 3000 ? 64 : 1 + (int) (((seed = seed * 1664525u + 1013904223u) >> 16) % 64);

                    for (int i = 0; i < frames; ++i, ++n)
                        in[i] = 0.2f * (float) std::sin (6.283185307179586 * 240.0 * (double) n / 48000.0);

                    heapCalls = 0;
                    countingThread = pthread_self();
                    const auto t0 = std::chrono::steady_clock::now();
                    dsp->process (&inP, &outP, frames);
                    const auto t1 = std::chrono::steady_clock::now();
                    countingThread = nullptr;

                    if (piece == 0) first = heapCalls.load();
                    if (piece < 3000) micros += std::chrono::duration<double, std::micro> (t1 - t0).count();
                    total += heapCalls.load();

                    for (int i = 0; i < frames; ++i)
                        finite = finite && std::isfinite (out[i]);
                }

                std::printf ("{\"file\":\"%s\",\"kind\":\"%s\",\"size\":\"%s\",\"firstPiece\":%ld,\"heapCalls\":%ld,\"finite\":%d,\"meanMicros\":%.2f}\n",
                             name.c_str(), data.architecture.c_str(), slim == nullptr ? "whole" : size > 0.5 ? "full" : "lite", first, total, (int) finite, micros / 3000.0);
            }
            catch (const std::exception& e)
            {
                std::printf ("{\"file\":\"%s\",\"error\":\"%s\"}\n", name.c_str(), e.what());
            }

            std::fflush (stdout);
        }

    return 0;
}
