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

#include "../Platform.h"

/*  WINDOWS' BODIES of what Source/Platform.h declares for every system: its part (1) and its part (2), platform::
    (docs/windows-port-plan.md, step W1: "it compiles"). Part (3) is the Mac's alone and has no body here. Part (4),
    at the end, is Windows' alone (step W2: the data folder, and the test-build guard's question).

    Written on the Windows desktop in step W1 and COMPILED AND LINKED ONLY: Live Room was not started in that step,
    so nothing below has run. Tests/platform_seam.py (`--test-platform`) is the first check of part (2), in step W2.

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

// WRITTEN, not run (step W3 owns fingerprints; Tests/platform_seam.py holds the known answers and is its check).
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

// STUB (step W3: "the measuring priority", the plan's 2.2: raise the thread and switch off power throttling for it,
// ended on the same thread). Until then a sound's cost is measured at whatever the asking thread is run at, so on a
// PC with fast and slow cores a sound may be counted dearer than the audio thread would pay for it. Nothing is
// asked of the system here, and there is nothing to end.
MeasuringPriority::MeasuringPriority()
{
    juce::ignoreUnused (token);
}

MeasuringPriority::~MeasuringPriority()
{
}

// WRITTEN, not run (step W3 sees it, with the amp's costs). The processor's name, as the plan's 2.2 says
// ("Intel(R) Core(TM) i7-..."): costs measured on one processor are measured again on another.
juce::String computerModel()
{
    const auto name = juce::SystemStats::getCpuModel().trim();
    return name.isNotEmpty() ? name : juce::String ("unknown");
}

// STUB (step W5 or W6, whichever first needs the tests' memory figures; `--test-platform` will say so in W2). 0 is
// Platform.h's "it cannot be said". Left to its owner because there is a choice in it: Task Manager's "Memory" is
// the private working set, which GetProcessMemoryInfo does not give under that name on every Windows 10, and the
// rooms' budget (docs/architecture.md 4.2) should be counted as the system's own monitor counts it.
juce::int64 memoryFootprint()
{
    return 0;
}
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
