#pragma once
/*  Windows only (docs/windows-port-plan.md 6.3, step W5; docs/realtime-rules.md 9.3): counting the heap calls a thread makes.

    WHAT IT IS, AND WHY IT IS THE WAY CHOSEN. The Mac counts through `malloc_logger`, a hook the system's allocator offers.
    Windows has none in a Release program. The two ways the plan named were: the debug C runtime's allocation hook in an
    optimised test build (/MTd and _DEBUG: not the code the app runs, since the standard library, Eigen and JUCE change
    with them, and not usable inside the Release app where `--test-amp` counts), or replacing what the program imports.
    This is the second, taken one layer lower than malloc: the Release program (/MT, the runtime linked in) reaches the
    heap by three imports from KERNEL32.dll only, `HeapAlloc`, `HeapReAlloc` and `HeapFree` (read with llvm-readobj in the
    app and in the test programs: the same three). Every malloc, calloc, realloc, free, _aligned_malloc, _aligned_free,
    operator new and operator delete of the program ends in one of them, so patching those three import slots in the
    program's own image counts them all, aligned forms (Eigen's, under AVX2) included, and no allocator is replaced: the
    memory comes from the same place, by the same code. What it does not see: a call made inside another DLL (Windows' own,
    a plugin's), and allocation that is not the heap (VirtualAlloc, memory mapped files). Neither is on the amp's way.
    Tests/amp_heap.cpp starts with a control for each of the forms, and each must count at least 1 before any amp is run.

    The counting is the Mac's shape on purpose, so that the lines of the test programs are the same on both systems:
    `malloc_logger` is assigned a function that is called for every heap call (type 1 for HeapAlloc, 2 for HeapReAlloc, 3
    for HeapFree; the arguments are the size or the pointer), and decides itself which thread counts, with `pthread_self()`
    (the thread's id, never 0). The function must not allocate, wait or call the runtime's heap.

    In the app this is only touched by the `--test-amp` aid (AmpTest.cpp), which calls `install()` as it starts. Nothing
    else of the app includes it. In the small programs of Tests/ it installs itself the first time `malloc_logger` is set. */
#if defined (_WIN32)
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>

namespace liveroom_heap
{
typedef void (Logger) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);

inline std::atomic<Logger*> logger { nullptr };

inline LPVOID (WINAPI* realAlloc) (HANDLE, DWORD, SIZE_T) = nullptr;
inline LPVOID (WINAPI* realReAlloc) (HANDLE, DWORD, LPVOID, SIZE_T) = nullptr;
inline BOOL   (WINAPI* realFree) (HANDLE, DWORD, LPVOID) = nullptr;

inline LPVOID WINAPI countedAlloc (HANDLE heap, DWORD flags, SIZE_T bytes)
{
    if (auto* l = logger.load (std::memory_order_relaxed)) l (1, (uintptr_t) bytes, 0, 0, 0, 0);
    return realAlloc (heap, flags, bytes);
}

inline LPVOID WINAPI countedReAlloc (HANDLE heap, DWORD flags, LPVOID block, SIZE_T bytes)
{
    if (auto* l = logger.load (std::memory_order_relaxed)) l (2, (uintptr_t) block, (uintptr_t) bytes, 0, 0, 0);
    return realReAlloc (heap, flags, block, bytes);
}

inline BOOL WINAPI countedFree (HANDLE heap, DWORD flags, LPVOID block)
{
    if (auto* l = logger.load (std::memory_order_relaxed)) l (3, (uintptr_t) block, 0, 0, 0, 0);
    return realFree (heap, flags, block);
}

/** Replaces this program's import slots for KERNEL32's HeapAlloc, HeapReAlloc and HeapFree. True when all three were found
    (and now count), false if the image has fewer: then nothing is promised and the caller must say so. Once only. */
inline bool install()
{
    static std::atomic<int> state { 0 };   // 0 not tried, 1 done, 2 failed
    int expected = 0;

    if (! state.compare_exchange_strong (expected, 3))   // (3: being done by another thread: wait for it)
    {
        while (state.load() == 3) Sleep (1);
        return state.load() == 1;
    }

    auto* base = (BYTE*) GetModuleHandleW (nullptr);
    auto* dos = (IMAGE_DOS_HEADER*) base;
    auto* nt = (IMAGE_NT_HEADERS*) (base + dos->e_lfanew);
    const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
    int found = 0;

    if (dir.VirtualAddress != 0)
        for (auto* d = (IMAGE_IMPORT_DESCRIPTOR*) (base + dir.VirtualAddress); d->Name != 0; ++d)
        {
            const char* dll = (const char*) (base + d->Name);

            if (_strnicmp (dll, "kernel32", 8) != 0 && _strnicmp (dll, "api-ms-win-core-heap", 20) != 0)
                continue;

            if (d->OriginalFirstThunk == 0)
                continue;

            auto* names = (IMAGE_THUNK_DATA*) (base + d->OriginalFirstThunk);
            auto* slots = (IMAGE_THUNK_DATA*) (base + d->FirstThunk);

            for (; names->u1.AddressOfData != 0; ++names, ++slots)
            {
                if (IMAGE_SNAP_BY_ORDINAL (names->u1.Ordinal))
                    continue;

                const char* name = (const char*) ((IMAGE_IMPORT_BY_NAME*) (base + names->u1.AddressOfData))->Name;
                void* hook = nullptr;
                void** original = nullptr;

                if      (std::strcmp (name, "HeapAlloc") == 0)   { hook = (void*) &countedAlloc;   original = (void**) &realAlloc; }
                else if (std::strcmp (name, "HeapReAlloc") == 0) { hook = (void*) &countedReAlloc; original = (void**) &realReAlloc; }
                else if (std::strcmp (name, "HeapFree") == 0)    { hook = (void*) &countedFree;    original = (void**) &realFree; }
                else continue;

                DWORD was = 0;
                if (! VirtualProtect (&slots->u1.Function, sizeof (void*), PAGE_READWRITE, &was))
                    continue;

                *original = (void*) slots->u1.Function;   // (set before the slot is: a call arriving through it finds it)
                slots->u1.Function = (ULONGLONG) hook;
                VirtualProtect (&slots->u1.Function, sizeof (void*), was, &was);
                ++found;
            }
        }

    state = found == 3 ? 1 : 2;
    return found == 3;
}
}

// The Mac's names, so that the lines which use them are the same on both systems.
using pthread_t = void*;
inline pthread_t pthread_self() { return (void*) (uintptr_t) GetCurrentThreadId(); }
typedef liveroom_heap::Logger malloc_logger_t;

struct MallocLoggerSlot
{
    operator malloc_logger_t*() const { return liveroom_heap::logger.load (std::memory_order_relaxed); }

    MallocLoggerSlot& operator= (malloc_logger_t* l)
    {
        if (l != nullptr && ! liveroom_heap::install())
        {
            std::fputs ("HeapCount.h: this program does not import HeapAlloc, HeapReAlloc and HeapFree from KERNEL32: heap calls cannot be counted\n", stderr);
            std::abort();
        }

        liveroom_heap::logger.store (l, std::memory_order_relaxed);
        return *this;
    }
};

inline MallocLoggerSlot malloc_logger;
#endif
