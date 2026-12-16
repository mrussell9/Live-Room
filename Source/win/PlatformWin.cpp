// (Windows' own headers first, as the Mac's files take Apple's first; JUCE's names are written with juce:: in full
//  below, because windows.h has a Rectangle and more of its own)
#ifndef WIN32_LEAN_AND_MEAN
 #define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
 #define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
#include <bcrypt.h>
#include <psapi.h>
#include <dxgi1_4.h>

#pragma comment (lib, "iphlpapi.lib")   // (GetAdaptersAddresses: phoneAddresses below)

#include "../Platform.h"

/*  WINDOWS' BODIES of what Source/Platform.h declares for every system: its part (1) and its part (2), platform::
    (docs/windows-port-plan.md, step W1: "it compiles"). Part (3) is the Mac's alone and has no body here. Part (4),
    at the end, is Windows' alone (step W2: the data folder, and the test-build guard's question; step W4: the
    phones' connections and the address they are shown).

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

//==============================================================================
// (4) Windows only, step W4 ("a phone connects by its address"): Remote.cpp's two socket calls and the address shown

namespace
{
bool containsAnyOf (const juce::String& text, std::initializer_list<const char*> words)
{
    for (auto* w : words)
        if (text.containsIgnoreCase (w))
            return true;

    return false;
}

struct Candidate
{
    juce::String address, adapter, description, passedOver;   // (passedOver empty: a phone could reach it)
    int rank = 0;
};

// Every IPv4 address of every adapter, as Windows lists them (its own order breaks a tie in rank).
std::vector<Candidate> everyAddress()
{
    std::vector<Candidate> found;
    std::vector<char> buffer (16384);

    for (int attempt = 0; attempt < 3; ++attempt)
    {
        auto size = (ULONG) buffer.size();
        const auto result = GetAdaptersAddresses (AF_INET, GAA_FLAG_INCLUDE_GATEWAYS | GAA_FLAG_SKIP_ANYCAST
                                                  | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, nullptr,
                                                  reinterpret_cast<IP_ADAPTER_ADDRESSES*> (buffer.data()), &size);
        if (result == ERROR_BUFFER_OVERFLOW)
        {
            buffer.resize ((size_t) size + 4096);
            continue;
        }

        if (result != NO_ERROR)
            return found;

        for (auto* a = reinterpret_cast<IP_ADAPTER_ADDRESSES*> (buffer.data()); a != nullptr; a = a->Next)
        {
            const juce::String name (a->FriendlyName), description (a->Description);

            for (auto* u = a->FirstUnicastAddress; u != nullptr; u = u->Next)
            {
                if (u->Address.lpSockaddr == nullptr || u->Address.lpSockaddr->sa_family != AF_INET)
                    continue;

                char text[INET_ADDRSTRLEN] = {};
                inet_ntop (AF_INET, &reinterpret_cast<sockaddr_in*> (u->Address.lpSockaddr)->sin_addr, text, sizeof (text));

                Candidate c { juce::String (text), name, description, {}, 0 };
                const auto& ip = c.address;
                const auto second = ip.fromFirstOccurrenceOf (".", false, false).getIntValue();

                if (a->OperStatus != IfOperStatusUp)
                    c.passedOver = "not connected";
                else if (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK || ip.startsWith ("127."))
                    c.passedOver = "this computer only";
                else if (a->IfType == IF_TYPE_TUNNEL)
                    c.passedOver = "a tunnel";
                else if (ip.startsWith ("169.254."))
                    c.passedOver = "made up by Windows (no network gave it an address)";
                else if (containsAnyOf (name + " " + description,
                                        { "vEthernet", "Hyper-V", "WSL", "VirtualBox", "VMware", "Virtual", "VPN", "TAP-",
                                          "Tailscale", "ZeroTier", "Hamachi", "Radmin", "WireGuard", "OpenVPN", "Docker",
                                          "Npcap", "Loopback", "Bluetooth" }))
                    c.passedOver = "a virtual adapter, VPN or Bluetooth by its name";
                else
                {
                    const auto isPrivate = ip.startsWith ("10.") || ip.startsWith ("192.168.")
                                        || (ip.startsWith ("172.") && second >= 16 && second <= 31);

                    c.rank = (a->FirstGatewayAddress != nullptr ? 8 : 0)
                           + (a->IfType == IF_TYPE_IEEE80211 || a->IfType == IF_TYPE_ETHERNET_CSMACD ? 4 : 0)
                           + (isPrivate ? 2 : 0)
                           + (ip.startsWith ("192.168.") ? 1 : 0);
                }

                found.push_back (c);
            }
        }

        break;
    }

    return found;
}
}

namespace platform
{
// WRITTEN (step W4; Tests/remote_quiet_phone.py). Windows' SO_SNDTIMEO takes a DWORD of milliseconds where the Mac's
// takes a timeval. What it does in practice is small on both systems: JUCE's read (Remote.cpp's readRequest) makes
// the connection non-blocking, and from then on it is sendAll's own limits that end a reply to a phone that has
// stopped reading. This holds the first moments, before the request is read, the same as on the Mac.
void sendPatience (int socket, int milliseconds)
{
    const DWORD patience = (DWORD) juce::jmax (1, milliseconds);
    setsockopt ((SOCKET) socket, SOL_SOCKET, SO_SNDTIMEO, reinterpret_cast<const char*> (&patience), (int) sizeof (patience));
}

// WRITTEN (step W4; Tests/remote_quiet_phone.py sees the phone hang up at once, not after the two seconds' wait).
void noMoreToSend (int socket)
{
    ::shutdown ((SOCKET) socket, SD_SEND);
}

// WRITTEN (step W4; Tests/remote_quiet_phone.py, step 5: ten phones that reset mid-page held four cores for the
// whole fifteen seconds before this).
bool sendWouldWait()
{
    return WSAGetLastError() == WSAEWOULDBLOCK;
}

// WRITTEN (step W4; Tests/remote_quiet_phone.py holds it against ipconfig). Windows' own adapter list, asked each time
// (the phone panel asks when it opens). Which adapter is virtual Windows says only through WMI (MSFT_NetAdapter's
// Virtual), too dear for this; the names say it for the common ones, and the rank puts a real Wi-Fi or wired port
// with a way out ahead of anything else that is left.
juce::StringArray phoneAddresses()
{
    auto found = everyAddress();
    std::stable_sort (found.begin(), found.end(), [] (const Candidate& a, const Candidate& b) { return a.rank > b.rank; });

    juce::StringArray best;

    for (const auto& c : found)
        if (c.passedOver.isEmpty())
            best.addIfNotAlreadyThere (c.address);

    return best;
}

juce::String describeAddresses()
{
    juce::StringArray lines;

    for (const auto& c : everyAddress())
        lines.add (c.address + "  " + c.adapter + "  (" + c.description + ")  "
                   + (c.passedOver.isEmpty() ? "taken, rank " + juce::String (c.rank) : "passed over: " + c.passedOver));

    return lines.joinIntoString ("\n");
}
} // namespace platform

//==============================================================================
// (4) the rooms' memory figures for the test aids (docs/windows-port-plan.md 2.3.1, point 5; step W6). Written and run
// in W6: Tests/stage_rooms.py and Tests/stage_still.py print them.
namespace platform
{
static bool processMemory (PROCESS_MEMORY_COUNTERS_EX& counters)
{
    counters = {};
    counters.cb = (DWORD) sizeof (counters);
    return GetProcessMemoryInfo (GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*> (&counters), (DWORD) sizeof (counters)) != 0;
}

juce::int64 privateCommit()
{
    PROCESS_MEMORY_COUNTERS_EX counters;
    return processMemory (counters) ? (juce::int64) counters.PrivateUsage : -1;
}

juce::int64 peakPrivateCommit()
{
    PROCESS_MEMORY_COUNTERS_EX counters;   // (PeakPagefileUsage: the highest private commit, by Windows' own older name for it)
    return processMemory (counters) ? (juce::int64) counters.PeakPagefileUsage : -1;
}

// What DXGI says this process holds on each graphics adapter (QueryVideoMemoryInfo is of the calling process): the
// card's own memory and the shared system memory it uses, added, over every adapter.
juce::int64 graphicsMemory()
{
    IDXGIFactory1* factory = nullptr;

    if (FAILED (CreateDXGIFactory1 (__uuidof (IDXGIFactory1), (void**) &factory)) || factory == nullptr)
        return -1;

    juce::int64 total = 0;
    auto any = false;
    IDXGIAdapter1* adapter = nullptr;

    for (UINT i = 0; factory->EnumAdapters1 (i, &adapter) != DXGI_ERROR_NOT_FOUND; ++i)
    {
        IDXGIAdapter3* three = nullptr;

        if (SUCCEEDED (adapter->QueryInterface (__uuidof (IDXGIAdapter3), (void**) &three)) && three != nullptr)
        {
            for (auto group : { DXGI_MEMORY_SEGMENT_GROUP_LOCAL, DXGI_MEMORY_SEGMENT_GROUP_NON_LOCAL })
            {
                DXGI_QUERY_VIDEO_MEMORY_INFO info {};

                if (SUCCEEDED (three->QueryVideoMemoryInfo (0, group, &info)))
                {
                    total += (juce::int64) info.CurrentUsage;
                    any = true;
                }
            }

            three->Release();
        }

        adapter->Release();
    }

    factory->Release();
    return any ? total : -1;
}
} // namespace platform

namespace platform
{
//  WRITTEN (step W7). Each phrase is replaced where it stands as a whole word: no letter or digit just before it,
//  none just after (so "MacBook", "Commander" or "returns" are left as they are). Longest first, so "this Mac" is
//  not taken by "the Mac", nor "Option" by "Opt".
juce::String windowsWords (const juce::String& s)
{
    struct Swap { const char* from; const char* to; bool sign; };
    static const Swap swaps[] {
        { "this Mac",  "this computer", false }, { "This Mac", "This computer", false },
        { "the Mac",   "the computer", false },  { "The Mac",  "The computer", false },
        { "Finder",    "File Explorer", false },
        { "Option",    "Alt", false },  { "Opt", "Alt", false },
        { "Cmd",       "Ctrl", false }, { "Return", "Enter", false },
        { "\xe2\x8c\x98", "Ctrl", true }, { "\xe2\x8c\xa5", "Alt", true }, { "\xe2\x87\xa7", "Shift", true },
    };

    if (s.isEmpty())
        return s;

    const auto letter = [] (juce::juce_wchar c) { return juce::CharacterFunctions::isLetterOrDigit (c); };
    juce::String out;
    const auto length = s.length();
    int i = 0, copiedTo = 0;

    while (i < length)
    {
        bool swapped = false;

        if (i == 0 || ! letter (s[i - 1]))
        {
            for (const auto& w : swaps)
            {
                const auto from = juce::String::fromUTF8 (w.from);

                if (s.substring (i, i + from.length()) != from)
                    continue;

                const auto end = i + from.length();

                if (! w.sign && end < length && letter (s[end]))
                    continue;

                out << s.substring (copiedTo, i) << w.to;
                i = copiedTo = end;
                swapped = true;
                break;
            }
        }

        if (! swapped)
            ++i;
    }

    return copiedTo == 0 ? s : out + s.substring (copiedTo);
}
} // namespace platform
