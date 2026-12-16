#pragma once

#include <JuceHeader.h>

/*  WHAT ONLY THE COMPUTER'S OWN SYSTEM CAN SAY OR DO: every such function Live Room has, declared in this one place
    (docs/windows-port-plan.md, step S2). Shared code asks through these and should hold no system call of its own;
    each function has one body for each system Live Room is built for:

      Mac      Source/Snapshot.mm, Source/PluginScreen.mm and PluginScreen.cpp, Source/mac/PlatformMac.cpp
      Windows  Source/win/PlatformWin.cpp (the plan's step W1: some are stubs yet, and each says which step writes it)

    Three parts: (1) what the shared code calls, so every system answers it; (2) platform::, the same, gathered here
    from lines that today still stand in Amp.cpp, Remote.cpp, StageArt.cpp and AmpPage.cpp (the plan's step S4 puts
    those lines behind these); (3) what only the Mac's own files call. And a part (4), which only a Windows build
    sees: what the shared code asks inside its own `#if JUCE_WINDOWS`.

    Written with juce:: in full and with nothing but JuceHeader.h, so that an Objective-C++ file, where JUCE's
    namespace stays closed, can include it too. Message thread unless a function says otherwise; none of these is for
    the audio thread (docs/realtime-rules.md): they call into the system, and some wait on it.
*/

//==============================================================================
// (1) Asked by the shared code

/** Captures the pixels of a native view (used to grab a plugin's own UI as a member's picture). An empty or a blank
    picture where it cannot be done (a plugin that draws with the graphics card): the callers check. */
juce::Image captureNativeView (void* nsView);

/** Clicks inside a native view at a fraction of its size from the top left (a developer aid). */
void clickNativeView (void* nsView, float xFraction, float yFraction);

/** Draws text (here, the remote's web address) as a QR code, one pixel per square. An empty picture where there is
    no way to make one: the phone panel then shows the address alone. */
juce::Image makeQrCode (const juce::String& text);

/** The system's "reduce motion" (the Mac's Accessibility > Display > Reduce motion): no crossfades, no moving marks. */
bool systemReducesMotion();

/** True only inside the call that hands a plain key from a plugin on to the main window (PluginScreen::keyFromPlugin).
    The main window's keyPressed takes nothing while a plugin's view has the keyboard, except then.
    False where no plugin stands inside Live Room's window. */
bool pluginScreenHandingOn();

/** Whether a plugin's view in any PluginScreen (the Stage's, the Studio's) has the keyboard. For the main window's
    keyPressed, which then takes nothing but the key handed on (pluginScreenHandingOn).
    False where no plugin stands inside Live Room's window. */
bool pluginScreenAnyHasKeyboard();

//==============================================================================
// (2) Asked by the shared code, once the lines that do the same by themselves are put behind them (step S4)

namespace platform
{
/** Where the app's pictures are: the folder that holds "stage", "stage-equipment" and "amp" as the build put them
    there (CMakeLists.txt, cmake/mirror_folder.cmake). Mac: Contents/Resources in the app's bundle. Windows: a
    Resources folder beside Live Room.exe. Whether a set is in it is for the caller to see (stage::artFolder,
    amp::pageArtFolder: a set that is not there leaves its room plain). */
juce::File resourcesFolder();

/** SHA-256 of those bytes, as 64 small hex letters. The room's password is kept as this (Remote.cpp), and every amp
    sound, cab and pedal file is named by it (Amp.cpp), so every system must give the standard's own answer: a
    library copied from a Mac to a PC stays valid. Any thread. Tests/platform_seam.py holds the known answers. */
juce::String sha256Hex (const void* data, size_t bytes);

/** While one of these lives, the thread that made it is run as the audio thread is run, so that what a sound costs
    is measured as the audio thread would pay for it whatever thread asks (the amp's loader is a low priority thread,
    which a Mac keeps on its slow cores, where the same sound costs twice as much). Ended, on the same thread, when
    it goes. For measuring only (amp::costPercentOf): never made on the audio thread, which is already so and must
    not call the system for it. */
class MeasuringPriority final
{
public:
    MeasuringPriority();
    ~MeasuringPriority();

private:
    void* token = nullptr;   // (what the system gave to end it with, or what the thread was before)

    JUCE_DECLARE_NON_COPYABLE (MeasuringPriority)
};

/** Which computer this is, as its maker names the model ("Mac14,9"; on Windows the processor's name): the costs kept
    in an amp library's index were measured on it, and are measured again on another. "unknown" if it cannot be
    said. Any thread. */
juce::String computerModel();

/** The memory this process holds, in bytes, as the system's own monitor counts it (the Mac's Activity Monitor:
    Memory). 0 if it cannot be said. For the tests' figures (the rooms' memory budget); any thread. */
juce::int64 memoryFootprint();

/** For a test copy (`--test-platform <file> <report.json>`, Tests/platform_seam.py): asks each function of this part
    once and writes what it answered, with no window, no band and no audio device. Returns what went wrong, or
    nothing. */
juce::String runTests (const juce::File& bytes, const juce::File& report);
} // namespace platform

//==============================================================================
// (3) Asked only by the Mac's own PluginScreen.cpp: a player's real plugin window standing inside Live Room's
//     window, which only Cocoa can do. Elsewhere a plugin opens in its own window (PluginPlace::canShowPlugins
//     answers no) and none of this is built.
#if JUCE_MAC

bool pluginScreenHasKeyboard (void* hostView);      // the window's first responder is that view or inside it
void pluginScreenKeyboardTo (void* windowView);     // that view becomes the window's first responder; the window's place among windows is left alone

juce::String pluginScreenTestViews (void* hostView);
bool pluginScreenDisplayAsleep();
juce::Image pluginScreenPicture (void* nsView, int x, int y, int w, int h);   // that part of the view as it is drawn now (points from its top left), at the screen's pixels

// (for a test copy: what a person does with the keyboard, through the app's own event queue)
void pluginScreenTestActivate (void* windowView);
bool pluginScreenTestKeyboardInto (void* hostView, float xFraction, float yFraction);
void pluginScreenTestKey (void* windowView, int keyCode, const juce::String& characters, bool command);
juce::String pluginScreenTestResponder (void* windowView, void* hostView);
juce::String pluginScreenTestChildViews (void* windowView);   // "2 views, 1 not hidden": the main view's own children, as the system has them

#endif

//==============================================================================
// (4) Asked only on Windows, from inside a `#if JUCE_WINDOWS` of the shared code (docs/windows-port-plan.md, step
//     W2, "it opens"). The Mac keeps the lines it has for both (the data folder in Engine's constructor, the
//     test-build guard in Main.cpp) and builds none of this. Bodies in Source/win/PlatformWin.cpp.
#if JUCE_WINDOWS

namespace platform
{
/** Where the installed Live Room keeps the band, its amp sounds, pedals, presets and songs on Windows:
    %APPDATA%\LiveRoom (the plan's 2.2 and 7.3). It only names the folder: nothing is made or opened. A test copy
    is never given it: LIVEROOM_DATA_DIR names a test copy's folder (Engine's constructor), and Main.cpp's guard
    stops a test build that has none before an Engine is made. */
juce::File dataFolder();

/** Whether that program (its full path, as the system gave it) stands in a folder of that name, at any depth:
    by whole folder names and without regard to capitals, in the path as given and in the file's real path, which
    undoes Windows' short names ("BUILD-~1" for build-drums) and any link or junction on the way. For Main.cpp's
    test-build guard. If the real path cannot be asked, the path as given decides. */
bool standsInFolderNamed (const juce::String& program, const juce::String& folder);

/** For `--test-platform` alone (Tests/platform_seam.py): how the asking thread stands now, as "<priority>
    <throttling>": the priority as Windows says it (0 normal, -1 below normal, 2 highest), and what Windows last
    took from this thread about throttling it: "never", "system" (Windows decides: also a thread that never asked),
    or "refused". Windows has no call that says the second back. What a MeasuringPriority did and undid is read
    from it. Any thread. */
juce::String threadStanding();

/** "Never wait long on a quiet phone" (Remote::run, on the server's thread, for each connection as it is taken):
    a send on that connection gives up after that many milliseconds, so a phone that has stopped reading cannot hold
    a server thread. Windows' SO_SNDTIMEO, a count of milliseconds (the Mac gives it a timeval, in Remote.cpp). A
    send to a connection the phone has closed returns an error on Windows, with no signal: nothing more is needed
    for the Mac's SO_NOSIGPIPE. Any thread. */
void sendPatience (int socket, int milliseconds);

/** "We have no more to send" (Remote::serve, on a server thread, once the reply is out): the phone sees the end of
    the reply at once and hangs up, and the wait that follows ends then. Windows' shutdown with SD_SEND (the Mac's
    SHUT_WR, in Remote.cpp). Any thread. */
void noMoreToSend (int socket);

/** Asked straight after a send on this thread returned an error (Remote.cpp's sendAll): whether it was only "the
    outgoing buffer is full, try again" (WSAEWOULDBLOCK), the one error worth waiting out. Any other (the phone
    reset the connection, it is gone) ends the reply at once: Windows then still says the connection may be written
    to, so waiting for room would turn into a loop that spins for the whole patience. Any thread. */
bool sendWouldWait();

/** The PC's addresses on the room's network, as phones would type them ("192.168.1.190"), best first; empty with
    no network a phone could reach. For Remote::address, which shows the first. IPv4 only, from adapters that are
    up; never a loopback or a self-made (169.254) address, never a tunnel, and never an adapter that by its name is
    a virtual one (Hyper-V's and WSL's vEthernet, VirtualBox, VMware, VPNs and the like: phones on the Wi-Fi cannot
    reach those). Ahead: an adapter with a way out (a default gateway), Wi-Fi or a wired port, a private address,
    192.168 first as on the Mac. Any thread; it asks Windows each time. */
juce::StringArray phoneAddresses();

/** For `--test-platform` alone (Tests/remote_quiet_phone.py): every IPv4 address of every adapter, one per line,
    as "<address>  <adapter's name>  (<its description>)  <taken, with its rank | passed over, and why>". */
juce::String describeAddresses();

/** For the rooms' memory figures in the test aids alone (docs/windows-port-plan.md 2.3.1, point 5; stage::measureRooms
    and the Stage's dump): beside memoryFootprint, which is the private working set and may fall whenever Windows
    takes pages out of it, this process's private commit (Task Manager's "Commit size": all it holds, in memory or
    not), the highest that has been, and the graphics card memory it holds (DXGI, every adapter, the card's own and
    the shared added), where a painted picture's second copy is. -1 when it cannot be said. Any thread. */
juce::int64 privateCommit();
juce::int64 peakPrivateCommit();
juce::int64 graphicsMemory();

/** The Mac's words in a sentence the app shows, written the Windows way (docs/windows-port-plan.md, step W7):
    "this Mac" -> "this computer", "the Mac" -> "the computer", "Finder" -> "File Explorer", and the keys: "Cmd" and
    the command sign -> "Ctrl", "Option"/"Opt" and the option sign -> "Alt", the shift sign -> "Shift", "Return" ->
    "Enter". Whole words only, capitals as written ("MacBook" and "returns" are left alone). Asked through
    platform::shownWords below. Message thread or any; it touches nothing but the string. */
juce::String windowsWords (const juce::String&);
} // namespace platform

#endif

//==============================================================================
// (5) The words a sentence is shown in, for both systems: as written on the Mac, through windowsWords on Windows.
//     Wrapped around a sentence where it is said (the help line, the floating tips and the few sentences drawn by
//     themselves), so the Mac's own words stay exactly as they are.
namespace platform
{
inline juce::String shownWords (const juce::String& s)
{
   #if JUCE_WINDOWS
    return windowsWords (s);
   #else
    return s;
   #endif
}
} // namespace platform
