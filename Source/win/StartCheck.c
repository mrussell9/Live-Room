/*  Windows only: the program's entry point (docs/windows-port-plan.md 2.5.1; docs/realtime-rules.md 9.4).

    Every other file of Live Room is built for a processor with AVX2 (CMakeLists.txt, LIVEROOM_ARCH: /arch:AVX2,
    which this compiler reads as "a processor of 2013's kind, whole"). On a processor without those instructions the
    program would die on the first of them, and that is before WinMain: Neural Amp Modeler's Core and JUCE make
    static objects, which run first. So the question is asked here, where the linker starts the program
    (/ENTRY:LiveRoomStart), before Microsoft's runtime is set up and before any static object is made:
      - a processor that has them all: on to the runtime's own entry, WinMainCRTStartup, as if this file were not here
      - one that has not: one sentence in a plain box, and the program ends with the code 64

    WHAT THIS FILE MAY DO. Nothing is set up when it runs: no heap of the runtime's, no stack check, no static
    object. It calls kernel32 and user32 only, keeps nothing on the heap and uses no function of the runtime (not
    memset, not wcslen: nothing). It is C, not C++, and includes <windows.h> and <intrin.h> only, so that it shares
    no inline function or template with the files built the other way.

    HOW IT IS BUILT. In a target of its own (LiveRoomStart) that is never given the switch, and with /GS- (the
    stack check's cookie is set up by the runtime, later). The line below stops a build that gives it the switch.
    No link-time optimisation over it and no sanitizer in it, ever: both would put other code before the question.
    Tests/start_check.py reads the built object (no instruction beyond the plain x86-64 every PC that runs Windows 10
    has; nothing asked of the runtime but its entry) and runs the program through the door below.

    A TEST COPY has nobody to press OK. With LIVEROOM_DATA_DIR set there is no box: the code alone. And with
    LIVEROOM_OLD_PROCESSOR set as well, the answer is "has not" on any processor: the one door a test has, since
    the PCs this is built on have AVX2. Without LIVEROOM_DATA_DIR that second name does nothing, so the installed
    app has no such door. */

#if defined (__AVX__)
 #error "Source/win/StartCheck.c is being built for a processor with AVX: it is the one file that never is (docs/windows-port-plan.md 2.5.1, point 2). Take /arch: off the target LiveRoomStart."
#endif

#include <windows.h>
#include <intrin.h>

/*  Microsoft's runtime's own entry for a program that has WinMain (JUCE's START_JUCE_APPLICATION gives WinMain, not
    wWinMain). As the installed runtime declares it: `extern "C" DWORD WinMainCRTStartup(LPVOID)`, in
    VC\Tools\MSVC\14.44.35207\crt\src\vcruntime\exe_winmain.cpp (read 2026-12-15). */
DWORD WinMainCRTStartup (LPVOID);

/*  What the program ends with when the processor will not do. Tests/start_check.py knows the number. */
enum { endedForTheProcessor = 64 };

/*  Every instruction set the compiler may use by itself under /arch:AVX2 (the plan's 2.5.1, point 6: what clang-cl
    19 defines under it), each by the bit the processor answers with. Intel's and AMD's manuals, CPUID. */
enum
{
    /* leaf 1, ECX */
    hasSse3       = 1u << 0,
    hasSsse3      = 1u << 9,
    hasFma        = 1u << 12,    /* a multiply and an add as one instruction */
    hasCmpxchg16b = 1u << 13,
    hasSse41      = 1u << 19,
    hasSse42      = 1u << 20,
    hasMovbe      = 1u << 22,
    hasPopcnt     = 1u << 23,
    hasOsxsave    = 1u << 27,    /* the system has switched on the saving of extended registers at all */
    hasAvx        = 1u << 28,
    hasF16c       = 1u << 29,

    /* leaf 7, subleaf 0, EBX */
    hasBmi1       = 1u << 3,
    hasAvx2       = 1u << 5,
    hasBmi2       = 1u << 8,

    /* leaf 0x80000001, ECX */
    hasLahf       = 1u << 0,
    hasLzcnt      = 1u << 5
};

static int processorHasThemAll (void)
{
    int r[4];   /* EAX, EBX, ECX, EDX, as __cpuid fills them */

    const unsigned inLeaf1 = hasSse3 | hasSsse3 | hasFma | hasCmpxchg16b | hasSse41 | hasSse42
                           | hasMovbe | hasPopcnt | hasOsxsave | hasAvx | hasF16c;
    const unsigned inLeaf7 = hasBmi1 | hasAvx2 | hasBmi2;
    const unsigned inLeafExtended1 = hasLahf | hasLzcnt;

    __cpuid (r, 0);                                       /* leaf 0: the highest leaf the processor answers */
    if ((unsigned) r[0] < 7u)
        return 0;

    __cpuid (r, 1);
    if (((unsigned) r[2] & inLeaf1) != inLeaf1)
        return 0;

    __cpuidex (r, 7, 0);
    if (((unsigned) r[1] & inLeaf7) != inLeaf7)
        return 0;

    __cpuid (r, (int) 0x80000000u);                       /* the highest extended leaf */
    if ((unsigned) r[0] < 0x80000001u)
        return 0;

    __cpuid (r, (int) 0x80000001u);
    if (((unsigned) r[2] & inLeafExtended1) != inLeafExtended1)
        return 0;

    /*  The processor has them; does Windows keep the wide registers for a thread when it switches to another?
        Windows' own answer (the processor's would be `_xgetbv (0) & 6`: the same two, the SSE registers and the
        upper halves AVX adds). */
    {
        const DWORD64 kept = XSTATE_MASK_LEGACY_SSE | XSTATE_MASK_AVX;

        if ((GetEnabledXStateFeatures() & kept) != kept)
            return 0;
    }

    return 1;
}

/*  True if the environment holds `name` with anything in it (the app's own test is the same: a name set to nothing
    is not set). The two letters are never read: only whether there are any. */
static int isSet (const WCHAR* name)
{
    WCHAR few[2];

    return GetEnvironmentVariableW (name, few, 2) != 0;
}

/*  The sentence, until W7's review words it (the plan's 2.5.1, point 3; beginner-advocate reads it then). */
static const WCHAR theSentence[] =
    L"Live Room cannot run on this computer. Its processor does not have AVX2, which Live Room's built-in amp needs. "
    L"Most PCs sold since about 2015 have it; some low-cost ones (Intel Celeron, Pentium and Atom) did not until about 2021. "
    L"Nothing is wrong with this copy of Live Room, and installing it again will not help.";

DWORD LiveRoomStart (LPVOID given)
{
    const int testCopy = isSet (L"LIVEROOM_DATA_DIR");
    const int pretendItIsOld = testCopy && isSet (L"LIVEROOM_OLD_PROCESSOR");

    if (! pretendItIsOld && processorHasThemAll())
        return WinMainCRTStartup (given);

    if (! testCopy)
        MessageBoxW (NULL, theSentence, L"Live Room", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);

    ExitProcess (endedForTheProcessor);
}
