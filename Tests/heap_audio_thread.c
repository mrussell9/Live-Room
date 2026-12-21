/* Heap calls made by the audio thread of a whole test copy (docs/realtime-rules.md 3.12; Tests/track_input_heap.py builds and uses this).
 *
 * A library put into a test copy with DYLD_INSERT_LIBRARIES. It sets `malloc_logger` (every malloc, realloc and free in the process
 * passes it; the hook the system's own allocation logging uses, as Tests/amp_heap.cpp does) and counts the calls made on the device's
 * own thread (a thread named "com.apple.audio.IOThread..."). The first distinct places (the callers, ten frames deep, from the one that
 * called malloc or free; with the bytes asked for, 0 for a free) are kept with how often each was met. Every 200 ms the count and those places are written to the file named by LIVEROOM_HEAP_REPORT with the process id added (a new file
 * each time, renamed over the old), so a copy that is stopped or killed leaves its last figures.
 * Nothing here runs on the audio thread but the counting itself: a thread-local flag keeps the hook from calling itself.
 */
#include <execinfo.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

typedef void (malloc_logger_t) (uint32_t type, uintptr_t arg1, uintptr_t arg2, uintptr_t arg3, uintptr_t result, uint32_t skip);
extern malloc_logger_t* malloc_logger;

#define MAX_SITES 128   /* (MOST_SITES in track_input_heap.py) */
#define DEPTH 10

static struct { void* frames[DEPTH]; int depth; uintptr_t size; atomic_long count; } sites[MAX_SITES];
static atomic_int siteCount;
static atomic_long total;
static atomic_long threadsSeen;
static char reportPath[900];
/* (no thread-local variables: their first use allocates, which would call this again. Threads are known by their pthread_t in a
   small table; a thread whose name is not yet set is looked at again on its next call.) */
#define SLOTS 1024
static _Atomic uintptr_t slotThread[SLOTS];
static _Atomic int slotClass[SLOTS];   /* 1: the device's thread, 2: another */
static _Atomic uintptr_t busyThread;   /* the device's thread, while it is inside the counting itself (backtrace may allocate) */

static int classOf (uintptr_t self)
{
    size_t h = (self >> 4) & (SLOTS - 1);
    for (int probe = 0; probe < 8; ++probe, h = (h + 1) & (SLOTS - 1))
    {
        if (atomic_load (&slotThread[h]) == self) return atomic_load (&slotClass[h]);
        if (atomic_load (&slotThread[h]) != 0) continue;
        char name[64] = { 0 };
        pthread_getname_np ((pthread_t) self, name, sizeof (name));
        int c = strncmp (name, "com.apple.audio.IOThread", 24) == 0 ? 1 : 2;
        if (c == 1) atomic_fetch_add (&threadsSeen, 1);
        if (c == 1 || name[0] != 0) { atomic_store (&slotClass[h], c); atomic_store (&slotThread[h], self); }
        return c;
    }
    return 2;
}

static void count (uint32_t type, uintptr_t a1, uintptr_t a2, uintptr_t a3, uintptr_t result, uint32_t skip)
{
    (void) a1; (void) result; (void) skip;
    const uintptr_t self = (uintptr_t) pthread_self();
    if (atomic_load (&busyThread) == self || classOf (self) != 1) return;
    atomic_store (&busyThread, self);
    /* The first two frames are this function and the system's own (malloc, calloc, realloc or free, which calls the logger); the
       third is the caller, the place wanted. (Three were passed over until 2026-12-19, which named the caller's caller: a malloc in
       JUCE's NodeOp::process read as one in GraphRenderSequence::perform.) */
    void* frames[DEPTH + 2]; int depth = backtrace (frames, DEPTH + 2);
    void** mine = frames + 2; depth = depth > 2 ? depth - 2 : 0; if (depth > DEPTH) depth = DEPTH;
    /* How many bytes were asked for (0 for a free): type has 2 for an allocation and 4 for a free, both for a realloc, whose size is
       the third argument. A place that asks for two sizes is listed once for each. */
    const uintptr_t size = (type & 2) == 0 ? 0 : (type & 4) != 0 ? a3 : a2;
    atomic_fetch_add (&total, 1);
    int found = -1, n = atomic_load (&siteCount);
    for (int i = 0; i < n && found < 0; ++i)
        if (sites[i].depth == depth && sites[i].size == size && memcmp (sites[i].frames, mine, sizeof (void*) * (size_t) depth) == 0) found = i;
    if (found < 0 && n < MAX_SITES)
    {
        found = n; memcpy (sites[n].frames, mine, sizeof (void*) * (size_t) depth); sites[n].depth = depth; sites[n].size = size;
        atomic_store (&siteCount, n + 1);
    }
    if (found >= 0) atomic_fetch_add (&sites[found].count, 1);
    atomic_store (&busyThread, 0);
}

static void* writer (void* unused)
{
    (void) unused;
    pthread_setname_np ("heap report");
    char temp[1024]; snprintf (temp, sizeof (temp), "%s.tmp", reportPath);
    for (;;)
    {
        usleep (200000);
        FILE* f = fopen (temp, "w");
        if (f == NULL) continue;
        fprintf (f, "total %ld\naudio threads seen %ld\nsites %d\n", atomic_load (&total), atomic_load (&threadsSeen), atomic_load (&siteCount));
        for (int i = 0; i < atomic_load (&siteCount); ++i)
        {
            fprintf (f, "site %d count %ld bytes %lu\n", i, atomic_load (&sites[i].count), (unsigned long) sites[i].size);
            for (int d = 0; d < sites[i].depth; ++d)
            {
                Dl_info info; const char* name = "?"; const char* image = "";
                if (dladdr (sites[i].frames[d], &info)) { if (info.dli_sname) name = info.dli_sname; if (info.dli_fname) image = strrchr (info.dli_fname, '/') ? strrchr (info.dli_fname, '/') + 1 : info.dli_fname; }
                fprintf (f, "  %p %s %s\n", sites[i].frames[d], image, name);
            }
        }
        fclose (f);
        rename (temp, reportPath);
    }
    return NULL;
}

__attribute__((constructor)) static void start (void)
{
    const char* given = getenv ("LIVEROOM_HEAP_REPORT");
    if (given == NULL) return;
    snprintf (reportPath, sizeof (reportPath), "%s.%d", given, (int) getpid());   /* (a file for each process: a copy that is started again has its own) */
    pthread_t t; pthread_create (&t, NULL, writer, NULL); pthread_detach (t);
    malloc_logger = count;
}
