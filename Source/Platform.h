#pragma once

#include <JuceHeader.h>

/*  WHAT ONLY THE COMPUTER'S OWN SYSTEM CAN SAY OR DO: every such function Live Room has, declared in this one place
    (docs/windows-port-plan.md, step S2). Shared code asks through these and should hold no system call of its own;
    each function has one body for each system Live Room is built for:

      Mac      Source/Snapshot.mm, Source/PluginScreen.mm and PluginScreen.cpp, Source/mac/PlatformMac.cpp,
               Source/mac/AudioDevicesMac.mm
      Windows  Source/win/PlatformWin.cpp (the plan's step W1: some are stubs yet, and each says which step writes it)

    Three parts: (1) what the shared code calls, so every system answers it; (2) platform::, the same, gathered here
    from lines that today still stand in Amp.cpp, Remote.cpp and AmpPage.cpp (the plan's step S4 puts those lines
    behind these; StageArt.cpp, once among them, went with the old Stage); (3) what only the Mac's own files call. And a part (4), which only a Windows build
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
/** Where the app's pictures are: the folder that holds "amp" as the build put it there (CMakeLists.txt,
    cmake/mirror_folder.cmake). Mac: Contents/Resources in the app's bundle. Windows: a Resources folder beside
    Live Room.exe. Whether a set is in it is for the caller to see (amp::pageArtFolder). */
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

/** Whether the system lets Live Room hear the audio inputs (docs/first-run-plan.md B1). The Mac keeps one switch for
    it, System Settings > Privacy & Security > Microphone, which stands for every input of every audio device, guitars
    too: while it is off, or not yet answered, the inputs arrive as silence and nothing else says why. `refused` is
    also a Mac whose owner may not change it (a managed or child's account). `unknown`: the system gave no answer.
    Asking never brings the system's question up and changes nothing. Windows: `allowed` (a stub: Windows has such a
    switch for the microphone too, Settings > Privacy > Microphone, not asked yet). */
enum class MicrophoneAccess { allowed, refused, notAsked, unknown };
MicrophoneAccess systemMicrophoneAccess();   // (the system's own answer: one body for each system)
/** It as one word for a test's report and the log. */
inline const char* word (MicrophoneAccess a)
{
    return a == MicrophoneAccess::allowed ? "allowed" : a == MicrophoneAccess::refused ? "refused" : a == MicrophoneAccess::notAsked ? "notAsked" : "unknown";
}

/** What the app goes by (the first-run guide's step 1): the system's answer, except in a test copy (LIVEROOM_DATA_DIR
    is set). A test copy is started by a terminal or another program, and the Mac then answers for that program, not
    for Live Room (on the band's Mac a test copy reads "refused" while the installed app plays): so a test copy says
    `allowed`, unless LIVEROOM_TEST_MICROPHONE names another word for a test to see that form ("refused", "notAsked",
    "unknown"), or "system" for the Mac's own answer. */
inline MicrophoneAccess microphoneAccess()
{
    if (juce::SystemStats::getEnvironmentVariable ("LIVEROOM_DATA_DIR", {}).isEmpty())
        return systemMicrophoneAccess();

    const auto told = juce::SystemStats::getEnvironmentVariable ("LIVEROOM_TEST_MICROPHONE", "allowed");

    if (told == "system")
        return systemMicrophoneAccess();

    for (auto a : { MicrophoneAccess::refused, MicrophoneAccess::notAsked, MicrophoneAccess::unknown })
        if (told == word (a))
            return a;

    return MicrophoneAccess::allowed;
}

/** Opens the system's own page where that switch is (the Mac's Privacy & Security > Microphone), in front of Live
    Room. False if the system would not open it. Windows: false (a stub). */
bool openMicrophoneSettings();

/** What kind of thing an audio device is, as the system knows it and a name cannot say: the computer's own speakers
    and microphone, a box on a cable (USB, Thunderbolt, FireWire, a card), something wireless (Bluetooth, AirPlay), a
    screen's sound (HDMI, DisplayPort), or a program that only looks like a device (a meeting or streaming app's
    "virtual" device). `unknown` where the system does not say, or has no device of exactly that name: the caller
    then has the name alone to go by (needs::isInterface). The name is as JUCE lists it. Windows: `unknown` (a stub).
    Used to say which listed device is the band's audio interface (Engine::listedDevices, firstRunDevice). */
enum class AudioDeviceKind { unknown, builtIn, wired, wireless, screen, software };
AudioDeviceKind audioDeviceKind (const juce::String& deviceName);

inline const char* word (AudioDeviceKind k)
{
    static const char* const words[] { "unknown", "builtIn", "wired", "wireless", "screen", "software" };
    return words[(int) k];
}

/** (for a test's made-up list; anything else is unknown) */
inline AudioDeviceKind audioDeviceKindFromWord (const juce::String& w)
{
    for (auto k : { AudioDeviceKind::builtIn, AudioDeviceKind::wired, AudioDeviceKind::wireless, AudioDeviceKind::screen, AudioDeviceKind::software })
        if (w == word (k))
            return k;

    return AudioDeviceKind::unknown;
}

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
} // namespace platform

#endif
