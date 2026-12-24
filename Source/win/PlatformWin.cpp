// (Windows' own headers first, as the Mac's files take Apple's first; JUCE's names are written with juce:: in full
//  below, because windows.h has a Rectangle and more of its own)
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <windows.h>
#include <bcrypt.h>
#include <psapi.h>

#include "../Platform.h"

/*  WINDOWS' BODIES of what Source/Platform.h declares for every system: its part (1) and its part (2), platform::
    (docs/windows-port-plan.md, step W1: "it compiles"). Part (3) is the Mac's alone and has no body here. Part (4),
    at the end, is Windows' alone (step W2: the data folder, and the test-build guard's question).

    Written on the Windows desktop in step W1 and COMPILED AND LINKED ONLY: Live Room was not started in that step,
    so nothing below had run. Tests/platform_seam.py (`--test-platform`) is the check of part (2): it passed on the
    Windows desktop in step W3 (2026-12-15), which also wrote the measuring priority and the memory figure.

    Two kinds of body, and each says which it is:
      STUB     answers "not here" in the way Platform.h allows for (an empty picture, false, 0, nothing done), so
               that the rest links. The step that owns the real code is named.
      WRITTEN  the Windows code itself, where it is a few lines and a stub would be no shorter or would be a trap
               (a SHA-256 that answered anything but the standard's would name every amp sound wrongly). Not run.

    Message thread unless Platform.h says otherwise; none of this is for the audio thread (docs/realtime-rules.md).
*/

//==============================================================================
// (1) Asked by the shared code

// STUB (step W10, with other makers' plugins standing inside Live Room's window: PrintWindow, the plan's 2.1).
// An empty picture: the callers already check for it (PluginEditors.cpp), and a phone then gets no picture of a
// plugin's window.
juce::Image captureNativeView (void*)
{
    return {};
}

// STUB (step W10, with the row above): nothing is clicked. A developer aid for Neural DSP's windows, which are not
// in this work.
void clickNativeView (void*, float, float)
{
}

// STUB (step W7: a small QR library, the owner's yes for the download). An empty picture: the phone panel then
// shows the address alone (RemotePanel lays itself out for no code).
juce::Image makeQrCode (const juce::String&)
{
    return {};
}

// WRITTEN, not run (step W2 sees it: the plan's 2.1, "one line"). Windows' "Animation effects" (Settings >
// Accessibility > Visual effects) is the nearest thing to the Mac's Reduce motion: when it is off, programs are asked
// to leave their own animations out. Motion stays (false) if the system cannot say.
bool systemReducesMotion()
{
    BOOL animations = TRUE;

    if (! SystemParametersInfoW (SPI_GETCLIENTAREAANIMATION, 0, &animations, 0))
        return false;

    return animations == FALSE;
}

// As Platform.h says for a system where no plugin stands inside Live Room's window: false, both. On Windows a
// plugin opens in its own window (PluginPlace::canShowPlugins answers no), so the main window's keyPressed never has
// a plugin's view to give way to. Real answers come with step W10, if other makers' plugins ever stand in the Stage.
bool pluginScreenHandingOn()
{
    return false;
}

bool pluginScreenAnyHasKeyboard()
{
    return false;
}

//==============================================================================
// (2) platform::

namespace platform
{
// WRITTEN, not run (step W2 sees it: "pictures beside the exe"). The Resources folder beside Live Room.exe, where
// CMakeLists.txt mirrors the three picture sets (the plan's 7.3).
juce::File resourcesFolder()
{
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile).getSiblingFile ("Resources");
}

// WRITTEN (Tests/platform_seam.py holds the known answers and is its check: passed on Windows in step W3).
// Windows' own SHA-256 (CNG, bcrypt.dll, in every Windows since Vista: nothing to install, and no JUCE module
// added). In pieces, because it counts a piece's bytes in 32 bits. An empty answer if Windows refuses, which it has
// no reason to: never a wrong fingerprint.
juce::String sha256Hex (const void* data, size_t bytes)
{
    BCRYPT_ALG_HANDLE algorithm = nullptr;
    BCRYPT_HASH_HANDLE hash = nullptr;
    unsigned char digest[32] = {};

    auto ok = BCRYPT_SUCCESS (BCryptOpenAlgorithmProvider (&algorithm, BCRYPT_SHA256_ALGORITHM, nullptr, 0))
           && BCRYPT_SUCCESS (BCryptCreateHash (algorithm, &hash, nullptr, 0, nullptr, 0, 0));

    for (auto* at = static_cast<const unsigned char*> (data); ok && bytes > 0;)
    {
        const auto piece = juce::jmin (bytes, (size_t) 1 << 30);
        ok = BCRYPT_SUCCESS (BCryptHashData (hash, const_cast<PUCHAR> (at), (ULONG) piece, 0));
        at += piece;
        bytes -= piece;
    }

    ok = ok && BCRYPT_SUCCESS (BCryptFinishHash (hash, digest, (ULONG) sizeof (digest), 0));

    if (hash != nullptr)
        BCryptDestroyHash (hash);

    if (algorithm != nullptr)
        BCryptCloseAlgorithmProvider (algorithm, 0);

    return ok ? juce::String::toHexString (digest, (int) sizeof (digest), 0) : juce::String();
}

// WRITTEN (step W3; made and ended by Tests/platform_seam.py, and every figure of Tests/amp_cost.py is timed under
// it). Two things, both for this thread alone and both put back when the last of them on the thread goes:
//
//   1. Its priority to THREAD_PRIORITY_HIGHEST. The amp's loader is a low priority thread (JUCE's Priority::low:
//      below normal), which Windows puts behind everything else that wants a core and, on a processor with fast
//      and slow cores, tends to keep on the slow ones. NOT time critical and not the audio service's "Pro Audio":
//      a measurement is a third of a second of flat-out work, and it may be made while the band plays. At "highest"
//      it is ahead of ordinary work and still behind every audio thread, Windows Audio's and an ASIO driver's alike,
//      as the Mac's "user interactive" is behind its audio thread.
//   2. Power throttling off (what Windows calls high quality of service). Left to itself Windows may throttle a
//      thread it takes for background work: run it at a lower clock speed and on the slow cores (its "efficiency
//      mode", which a person can also switch on for the whole program in Task Manager). A thread that has said
//      "not me" is run at full speed whatever the program was told.
//
// Nothing else in Live Room or in JUCE speaks for a thread's throttling, so what a thread had before is always "the
// system decides", and that is what is put back. One inside another on the same thread: the inner one finds the
// thread raised and neither raises nor lowers it. Either call may be refused (an old Windows 10 does not know the
// second); then that part is simply not done. What a program cannot ask is where the thread then ran: on a PC with
// two kinds of core that is seen only in the figures (Tests/amp_cost.py), and it HAS NOT BEEN SEEN: the desktop
// this was written on has six cores of one kind.
namespace
{
thread_local int measuringOnThisThread = 0;   // (how many live on this thread: the first raises it, the last to go puts it back)
thread_local const char* throttlingAsked = "system";   // (what Windows last took from this thread, for threadStanding: it has no call that says it back)

constexpr intptr_t priorityNotSaid = 1, priorityKeptFrom = 1000;   // (the token: 1, or 1000 + what the thread was, which is -15 to 15)

void throttlingOfThisThread (bool never)
{
    THREAD_POWER_THROTTLING_STATE state {};
    state.Version = THREAD_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = never ? THREAD_POWER_THROTTLING_EXECUTION_SPEED : 0;   // (0: the system decides again)
    state.StateMask = 0;

    if (SetThreadInformation (GetCurrentThread(), ThreadPowerThrottling, &state, (DWORD) sizeof (state)))
        throttlingAsked = never ? "never" : "system";
    else
        throttlingAsked = "refused";
}
}

// (the priority is Windows' own answer. The throttling is not: Windows 11 refuses GetThreadInformation for it, tried
//  in step W3, so this is what Windows last accepted from this thread, or that it refused)
juce::String threadStanding()
{
    return juce::String (GetThreadPriority (GetCurrentThread())) + " " + throttlingAsked;
}

MeasuringPriority::MeasuringPriority()
{
    if (measuringOnThisThread++ > 0)
        return;   // (inside another: the thread is raised already, and this one has nothing to end)

    const auto before = GetThreadPriority (GetCurrentThread());
    const auto raised = before != THREAD_PRIORITY_ERROR_RETURN
                        && before < THREAD_PRIORITY_HIGHEST
                        && SetThreadPriority (GetCurrentThread(), THREAD_PRIORITY_HIGHEST);

    token = (void*) (raised ? priorityKeptFrom + (intptr_t) before : priorityNotSaid);
    throttlingOfThisThread (true);
}

MeasuringPriority::~MeasuringPriority()
{
    --measuringOnThisThread;

    if (token == nullptr)
        return;

    throttlingOfThisThread (false);

    if (const auto kept = (intptr_t) token; kept != priorityNotSaid)
        SetThreadPriority (GetCurrentThread(), (int) (kept - priorityKeptFrom));
}

// WRITTEN (step W3 saw it, with the amp's costs: Tests/platform_seam.py, Tests/amp_cost.py). The processor's name, as the plan's 2.2 says
// ("Intel(R) Core(TM) i7-..."): costs measured on one processor are measured again on another.
juce::String computerModel()
{
    const auto name = juce::SystemStats::getCpuModel().trim();
    return name.isNotEmpty() ? name : juce::String ("unknown");
}

// WRITTEN (step W3; Tests/platform_seam.py holds it to a plausible size and to the 64 MB the check writes to). The
// PRIVATE WORKING SET: the memory that is this process's alone and is in the computer's memory now. Why this one:
//
//   - It is what Platform.h asks for, "as the system's own monitor counts it": Task Manager's Memory column is this
//     figure, as Activity Monitor's is the Mac's.
//   - It counts what the Mac's figure counts: memory the process has written to. A file that is only mapped (the
//     rooms' pictures, docs/architecture.md 4.2) and memory asked for and never touched are in neither.
//   - The other candidate, the commit charge (PrivateUsage, Task Manager's "Commit size"), counts memory from the
//     moment it is asked for, touched or not, so it would show a picture's memory before a pixel is drawn and would
//     read higher than the Mac does for the same work.
//
// Where the two systems part: a Mac goes on counting memory it has compressed or written to disk; Windows takes
// such pages out of the working set. On a PC with memory to spare, which is where the tests' figures are taken, that
// does not happen; on one that is short the figure can read low, and a budget measured there proves nothing.
//
// Windows gives the figure under this name from Windows 10 22H2 (as updated in 2023) and Windows 11 22H2 on. An
// older Windows refuses the question, and the answer is then Platform.h's 0, "it cannot be said", not a figure of
// another meaning.
juce::int64 memoryFootprint()
{
    PROCESS_MEMORY_COUNTERS_EX2 counters {};
    counters.cb = (DWORD) sizeof (counters);

    if (! GetProcessMemoryInfo (GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*> (&counters), (DWORD) sizeof (counters)))
        return 0;

    return (juce::int64) counters.PrivateWorkingSetSize;
}

// STUBS (docs/first-run-plan.md B1, E1 and E2, built on the Mac 2026-12-23; the Windows forms are step W7's).
// WRITTEN, not compiled on Windows. Allowed: Windows has a switch for the microphone too (Settings > Privacy &
// security > Microphone, "Let desktop apps access your microphone"), which is not asked here yet, so the first-run
// guide never blocks on it; when it is off, inputs are silent and nothing says why, as before.
MicrophoneAccess systemMicrophoneAccess()   { return MicrophoneAccess::allowed; }
bool openMicrophoneSettings()               { return false; }

// Unknown for every device: which listed device is the band's interface is then told by its name alone
// (needs::isInterface), and under Windows Audio no device is listed for input and output by one name, so the plain
// list of Audio settings is empty there and a first run opens what it opened before (the plan's 3.3 is W7's).
AudioDeviceKind audioDeviceKind (const juce::String&)   { return AudioDeviceKind::unknown; }
} // namespace platform

//==============================================================================
// (4) Windows only (step W2, "it opens"): asked from inside the shared code's own `#if JUCE_WINDOWS`

// Whether one of that path's folders has that name: whole names, without regard to capitals. The last piece is the
// program's own name and is not a folder. (A real path begins "\\?\C:", which only adds pieces no folder is named.)
static bool pathHasFolderNamed (const juce::String& path, const juce::String& folder)
{
    auto pieces = juce::StringArray::fromTokens (path.replaceCharacter ('/', '\\'), "\\", "");
    pieces.remove (pieces.size() - 1);
    return pieces.contains (folder, true);
}

namespace platform
{
// WRITTEN, not run (step W2: qa-tester's first test copy never asks it, the installed app does). %APPDATA% is the
// user's roaming folder (JUCE asks Windows for CSIDL_APPDATA), and Live Room's folder stands straight in it: there
// is no "Application Support" on Windows. Nothing is made here; Engine's constructor makes the folder it is given.
juce::File dataFolder()
{
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("LiveRoom");
}

// WRITTEN, not run (step W2: qa-tester sees the guard refuse). The path as given first. Then the file's real path,
// because Windows hands a program the path it was started by, and that may be short names
// (C:\Users\...\BUILD-~1\LIVERO~1\Release\LIVERO~1.EXE: this desktop's drive makes them) or go through a link or a
// junction with another name; in either the folder's name is not to be read. The file is opened for nothing (no
// reading, no writing, shared with everyone: a running program's file allows that) only to be asked its path.
// Either check can only add a yes, so if Windows refuses the second, the first stands as it was.
bool standsInFolderNamed (const juce::String& program, const juce::String& folder)
{
    if (pathHasFolderNamed (program, folder))
        return true;

    const auto file = CreateFileW (program.toWideCharPointer(), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                   nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (file == INVALID_HANDLE_VALUE)
        return false;

    std::vector<WCHAR> real (32768);   // (the longest path Windows has)
    const auto length = GetFinalPathNameByHandleW (file, real.data(), (DWORD) real.size(), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
    CloseHandle (file);

    return length > 0 && length < (DWORD) real.size() && pathHasFolderNamed (juce::String (real.data()), folder);
}
} // namespace platform
