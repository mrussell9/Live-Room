# Live Room on Windows: the plan

Planned by the architect, 2026-12-14, on the owner's decision of the same day. **Nothing is built.** No file in `Source/`, `Assets/` or `Tests/` was changed for this plan, nothing was compiled for Windows, no test copy was started, nothing was installed or downloaded. Everything said about the code was read from the tree at `f82f813` plus that day's uncommitted work; everything said about Windows itself is from JUCE 9.0.5's own sources in `third_party/JUCE`, from the public pages listed in section 14, or from memory, and is marked where it is the last.

**The owner's decisions (2026-12-14).** Live Room gets a Windows build, for friends who have only Windows PCs. They will use the built-in amp (Neural Amp Modeler), not other makers' plugins. The port is done by a Claude Code session running on the owner's Windows desktop (installed with the owner's OK), which clones `devel` from GitHub, works on a branch `windows` cut from `devel`, and is merged into `devel` often. `main` changes only at a release the owner asks for (`.claude/CLAUDE.md`: never merge `devel` into `main`). The Mac can reach the desktop over SSH for compiling, but cannot see its screen or hear its audio interface. **The Mac app must be unaffected.**

**Changed on `devel`, 2026-12-15 (architect; for the Windows session at its next merge of `origin/devel`).** The old Stage was taken out on the Mac (`docs/cleanup-old-stage.md`, steps 1 to 5). What that changes here, corrected in sections 1, 2.1, 2.3, 2.4 and 6.2:

- **"Plain" now means one thing:** with no room pictures the Stage shows a dark room with a title and one line (`docs/architecture.md` 4.2), never the first room. On Windows the words are "The room's picture is not in the Windows version yet" / "The band still plays, hears and records as normal." (`RoomComponent::plainTitle`, `plainText`, inside `#if JUCE_WINDOWS`), until W6. The first room (`Assets/room.jpg`, the cut-outs, `Source/Art.h`) is gone (`666f758`, `29d940f`), so a Windows build can no longer show it. `Source/win/StageArtWin.cpp`'s header still says "the Stage its older room": the Windows session corrects it.
- **The live 3D room is gone, not left out** (`85c396e`): its files, `LIVEROOM_STAGE_LIVE` and its block in `CMakeLists.txt`, and `Tests/stage_live*` (all but `Tests/stage_live_instruments.py`, which tests the still live room and stays). Nothing about it is left to make Apple-only.
- **`Source/PluginPedals.*` and `Tests/stage_pedals.py`, `plugin_pedals.py` are gone** (`762ffcf`). `CMakeLists.txt` lost that source line: expect it in the merge.
- **Not yet done, and they will reach `windows`:** the embed trial (`Source/PluginEmbedTrial.*`, with `Source/win/PluginEmbedTrialWin.cpp`), cleanup step 6; and the first room's position fields (`pickSpot` in `Engine.cpp`, next to Windows lines), step 7. Both wait until `windows` has next been merged into `devel`, and the Windows session is told the day they land (`docs/cleanup-old-stage.md` section 6).

## 1. The plan in one page

1. **Do it in two milestones.** Milestone 1, for the owner alone: *it compiles and opens, the built-in amp plays through ASIO, a phone connects by its address.* The rooms are drawn plain (no room picture yet), other makers' plugins open in their own window, there is no QR code. Milestone 2, what a friend can be handed: the room pictures, the first-run audio setup in plain words, the QR code, a take recorded and played back in time, a zip with a README.
2. **Cut the seams on the Mac first, add Windows in new files.** The handful of places where Mac-only code sits inside shared files (section 2) are separated on the Mac, in small commits, where the Mac's own tests can show that nothing changed. After that the Windows session mostly adds files under `Source/win/` and touches shared files only inside `#if JUCE_WINDOWS`. This is what keeps the Mac unaffected and the merges small.
3. **Audio is ASIO first, Windows Audio (WASAPI) as the fallback.** The band model (a pair of outputs per player) needs ASIO on a multi-output interface: through Windows' own audio a UMC1820 is offered one stereo pair at a time (not verified on the device; section 3). WASAPI is for one person on a PC's own sound, with more delay.
4. **Licence: release Live Room under the AGPLv3.** JUCE is then used under its AGPLv3 option and Steinberg's ASIO SDK under its GPLv3 option (offered since October 2025, and already inside JUCE 9.0.5). Both are free, need no signature from anybody, and fit a public repository and a free release. It needs a licence file in the repository and the owner's yes (section 4; I am not a lawyer).
5. **Leave out on Windows, at first:** other makers' plugins standing inside the Stage (they open in their own window), pictures of plugin windows for phones, Neural DSP presets and Superior Drummer's kit lists, the second input device, Bonjour for the iPhone wrapper, the embed trial. None of it is needed for the built-in amp. (The dropped live 3D room was on this list; its code was removed on 2026-12-15, so there is nothing to leave out.)
6. **Compiler: Clang with Microsoft's libraries (`clang-cl`), not Microsoft's own compiler, unless step W1 shows otherwise.** It is the Mac compiler's front end, so far fewer lines of shared source need touching, and Neural Amp Modeler's quick path was tuned for Clang. It comes with Visual Studio Build Tools as an optional part. Microsoft's own compiler is the fallback.
7. **The largest unknowns:** how many errors the first Windows compile gives over about 99 000 lines never built anywhere but on a Mac; the room pictures, which are written against CoreGraphics (about 500 lines, section 2.3); what Neural Amp Modeler costs on a PC's processor; the Windows Firewall question, which only a person can answer and which silently keeps phones out if it is dismissed.
8. **Effort (section 8):** milestone 1 about 8 to 12 working sessions including the Mac's part; milestone 2 about 10 to 14 more. A guess: nobody has compiled this for Windows yet.
9. **Before anything starts:** today's uncommitted work on `devel` is committed and pushed, with the owner's yes (section 12). Two things found there need care: the push command in `CLAUDE.md` no longer pushes the branch the work is on, and `main` on GitHub holds a link to a folder on the owner's Mac where `third_party` should be (section 13).

## 2. What is Mac-only, file by file

"W" numbers are the steps of section 8. "Stub" means a few lines that say "not here" so the rest links; "port" means a Windows version that does the job; "leave out" means not compiled on Windows.

### 2.1 The Objective-C++ files (three since 2026-12-15; the live 3D room's is gone)

| File | What it does | On Windows |
|---|---|---|
| `Source/PluginScreen.mm` (303 lines) with `PluginScreen.cpp` (1241) | A player's real plugin window standing inside Live Room's window: who has the keyboard (`pluginScreenHasKeyboard`, `pluginScreenKeyboardTo`), a picture of the plugin's view (`pluginScreenPicture`), whether the display sleeps, and the test driver's keys and clicks | **Leave out at first.** The line between the two already exists: `PlayerScreen.cpp:838` asks the place `canShowPlugins()` and, when the answer is no, offers the plugin's own window instead (the stand-in in `PluginPlace.cpp` answers no outside a test copy). On Windows `PluginPlace::make` (`PluginPlace.cpp:157`) gives a place that answers no, and likewise for the Studio's effects (`canShowEffects`). `pluginScreenAnyHasKeyboard` and `pluginScreenHandingOn` (asked by `MainComponent.cpp:2804`) answer false. The built-in amp is not touched by this: its page (`AmpPage.cpp`) is Live Room's own drawing. **Port later** (W10) if friends ask for other makers' plugins: a child window of the main window, `GetFocus`/`SetFocus`, `PrintWindow` for the picture (from memory: plugins that draw with the graphics card need its "full content" flag and may still come back black) |
| `Source/Snapshot.mm` (132 lines), four functions | `captureNativeView`: the picture of a plugin window that `/shot` sends to phones (`PluginEditors.cpp:348`) | **Stub** (an empty picture; the callers already check for a blank one). Port with the row above |
| | `clickNativeView`: clicks inside a Neural DSP window to change its page (`PluginEditors.cpp:379`) | **Stub** (does nothing). Neural DSP is not in this work |
| | `makeQrCode`: the QR code of the room's address (`MainComponent.cpp:1121`), made by CoreImage | **Stub for milestone 1**: the address is shown as text, and `RemotePanel` already lays itself out for no code (`code.isValid()`, `MainComponent.cpp:1156` and 1219; read, not seen drawn). **Port in W7** with a small QR library, for instance Nayuki's QR Code generator (MIT, one source file; a download, so the owner's yes) |
| | `systemReducesMotion` (four callers: `MainComponent.cpp:140`, `StageRoom.cpp:175`, `GearRoom.cpp:73`, `PlayerScreen.cpp:633`) | **Port**, one line (`SystemParametersInfo` asking whether window animations are on; from memory). Until then false |
| `Source/PluginEmbedTrial.mm` (284) with `.cpp` (890) and `.h` | An experiment, test copies only (`LIVEROOM_EMBED_TRIAL=1`), that answered whether a plugin window can stand in the Stage. Its header says how to take it out | **Leave out.** `PluginEmbedTrial::wanted()` is false on Windows and the lines marked "EMBED TRIAL" in `MainComponent.cpp` (11, 2186 to 2190, 2937) and `StagePanel.cpp` (4, 2213) stay behind it. Since the real thing is built (`PluginScreen`), plugin-host may prefer to delete the trial on the Mac instead, as its header describes: fewer conditions for everybody. Their call, not part of this plan |
| ~~`Source/StageLive.mm` (2121), `StageLiveView.cpp`, `StageLive.h`, `StageLivePath.h`~~ | The live 3D room with Filament: dropped (owner, 2026-12-10). **Removed on 2026-12-15 (`85c396e`)** with `LIVEROOM_STAGE_LIVE` and its tests | **Nothing to do.** No option to make Apple-only, no `Tests/stage_live*` to keep Mac-only (`Tests/stage_live_instruments.py` is the still room's and is an ordinary Stage test) |

### 2.2 Inside shared files

| Where | What | On Windows |
|---|---|---|
| `Engine.cpp:870` to 872, `Engine.h:1211` and 1213, `Engine.cpp:959` and 3570 to 3600 | `AudioUnitPluginFormat`, `queueAudioUnits` | Behind `#if JUCE_PLUGINHOST_AU` (the class does not exist off Apple). `JUCE_PLUGINHOST_AU=1` becomes Apple-only in `CMakeLists.txt`. Studio track effects are VST3 only on Windows; "Built into macOS" (`StudioBrowser.cpp`, `TrackHeader.cpp:1264`) is then never reached |
| `Engine.cpp:800` to 803 | The data folder: `userApplicationDataDirectory` + `Application Support/LiveRoom`. On Windows that would be `%APPDATA%\Application Support\LiveRoom` | One function by platform: `%APPDATA%\LiveRoom`. The "Band Room" carry-over stays Mac-only |
| **`Main.cpp:590`** | `testBuildWithoutItsOwnData`: `exe.contains ("/build-drums/")`. **On Windows the path has backslashes, so this guard is never true and does nothing**: a test build started without `LIVEROOM_DATA_DIR` would open the real data folder | Compare folder names, not text with a slash. To be right before the first test copy runs on Windows (W2) |
| `Engine.cpp:897` to 905 | First run: `deviceManager.initialise (256, 256, nullptr, true)` opens the default device of the first device type. On Windows the first type is Windows Audio (shared), so a first run would open the PC's own microphone and speakers | The Windows first-run rule of section 3.3 |
| `SecondInput.h:170` | `setCurrentAudioDeviceType ("CoreAudio", false)` | A name by platform. On Windows the second device would be "Windows Audio" beside an ASIO main device (W10). Until then `available()` gives nothing on Windows and the screen offers no second input (no control the engine cannot back) |
| `MainComponent.cpp:2174` to 2183 and 2208 to 2210 | `MenuBarModel::setMacMainMenu` with the app menu's four items (Credits, Settings, Audio settings, Appearance) | The menu bar goes inside the window (`DocumentWindow::setMenuBar` in `Main.cpp`'s `MainWindow`), and the four items need a home in a menu: ux-designer says where (W2) |
| `MainComponent.h:75` and 82 (`ui::font`) | `.AppleSystemUIFont`, `Helvetica Neue` | Windows names in the same one function: Segoe UI, or Inter on both if the owner says yes to the download (`docs/redesign-status.md` already holds that question). Text widths change with the font: `Tests/studio_text_fit.py` and the strip tests will show where |
| `Remote.cpp:1042` to 1071 (and 914, in the destructor) | Bonjour through `dns_sd.h`: `DNSServiceRegister` of `_liveroom._tcp`, which the iPhone wrapper's room finder browses for | **Leave out at first.** A phone's browser needs only the address or the QR code. Later (W10), if the iPhone wrapper matters to friends: Windows' own `DnsServiceRegister` (`windns.h`, Windows 10 and later, no extra install). Not Apple's Bonjour SDK: it needs Apple's service installed on every PC and has its own redistribution terms. The room-to-room list (`NetworkServiceDiscovery`, UDP 8749) is JUCE's and should work as it is (not verified) |
| `Remote.cpp:888` | `std::signal (SIGPIPE, SIG_IGN)` | Not on Windows: there is no such signal, a send to a closed connection returns an error |
| `Remote.cpp:1137` to 1142, 1154 | `SO_NOSIGPIPE` (Apple only); `SO_SNDTIMEO` given a `timeval` (Windows wants a count of milliseconds); `::shutdown (..., SHUT_WR)` (`SD_SEND` on Windows); `<sys/socket.h>`, `<arpa/inet.h>` | Two small functions in the platform file ("never wait long on a quiet phone", "say we have no more to send"). The server itself is JUCE's `StreamingSocket` and stays |
| `Remote.cpp:27`, `Amp.cpp:79` | SHA-256 by CommonCrypto (the room's password; the fingerprint that names every amp sound and pedal file) | One function. Windows: `juce::SHA256` (the `juce_cryptography` module) or Windows' own. Any correct SHA-256 gives the same fingerprints, so a library copied from a Mac stays valid; a known answer goes into a test |
| `Amp.cpp:411` and 487 | `pthread_override_qos_class_start_np`: a sound's cost is measured "as the audio thread would run it, on the fast cores" | Windows equivalent (raise the thread, switch off power throttling for it). Without it a PC with fast and slow cores counts every sound too dear |
| `Amp.cpp:3069` (`Library::macModel`) | `sysctlbyname ("hw.model")`: which computer the costs in `index.xml` were measured on | The processor's name from `SystemStats`. The attribute's name in the file stays |
| `Amp.cpp:271` | `std::filesystem::path (file.getFullPathName().toStdString())` | **A real fault waiting on Windows:** a narrow string is read there in the PC's own code page, so a data folder under a user name with an accent or non-Latin letters would not load its sounds. Pass the wide form |
| `AmpTest.cpp:3` to 25 and 380 to 383 | Heap calls counted through macOS's `malloc_logger`; `pthread` | Section 6.3 |
| `SuperiorState.cpp:2`, 261, 596, 1242, 684, 730 | `sqlite3.h` (macOS's own library); Toontrack's folders under `~/Library` and `/Library`; `ssize_t` | It must compile; it need not find anything. Link Windows' own SQLite (`winsqlite3`, part of Windows 10 and its SDK; from memory, to be verified) or SQLite's single public-domain source file in `third_party`. The folders are simply not there, so no kit lists. `ssize_t` becomes a standard type |
| `Presets.cpp:175` | Neural DSP's preset folders under `/Library/Audio/Presets` | Not there on Windows, so no Neural DSP presets are listed. The built-in amp's presets (`amp::presetFiles`) are in the data folder and are not affected |
| `Engine.cpp:1984` (`toneKingPluginColour`) | A Neural DSP settings file under `Application Support` | Nothing: it already answers -1 when the file is not there |
| `StageArt.cpp:788`, `AmpPage.cpp:927` | Pictures read from `Contents/Resources/...` inside the app bundle | One function, "where the app's pictures are": on Windows a `Resources` folder beside `Live Room.exe` (section 7.3) |
| About 25 visible sentences in `Source/` and 10 in `Assets/remote.html` | "this Mac", "at the Mac", "Show in Finder", "the Mac's own speakers" | Section 8, W7. The newer glossary entries already say "this computer" |
| `StudioSheets.cpp:274` to 282 | A folder shown with `~` for the home folder | The whole path on Windows. Small |

### 2.3 The room pictures: the largest piece the brief did not name

`Source/StageArt.cpp` (1965 lines) decodes and composes the two rooms' pictures with CoreGraphics and ImageIO: about 110 lines that call them, in three stretches (806 to 1263, 1570 to 1605, 1666 to 1732). It also includes two of JUCE's private Mac headers (`juce_CFHelpers_mac.h`, `juce_ImagePixelDataNativeExtensions.h`, lines 14 to 19) so that a picture kept in memory of its own (`mmap`, line 945) is drawn without a copy, and reads the app's memory use through `mach` (`footprint`, line 793). None of this compiles on Windows. `docs/architecture.md` section 4.2 says why it is built that way: the rooms' memory budget.

- **Seam (on the Mac, S3):** split the file in two. `StageCatalogue.cpp`: `stage.json`, the layouts, `artFolder`; no system calls. `StageArt.cpp`: the `Art` class, decoding and composing; stays CoreGraphics, Mac only. Checked on the Mac by `Tests/stage_rooms.py`, `stage_still.py` and `stage_equipment.py`, whose figures must not move.
- **Milestone 1:** no Windows `Art` at all. The app already draws a room plain when its picture set is not there ("a set that is not there leaves its room plain", `CMakeLists.txt`), so on Windows `artFolder` answers "none" and a short `Source/win/StageArtWin.cpp` gives the class its empty form. That a plain room draws and works for a player with the built-in amp is to be seen in W2. **What plain is, since 2026-12-15:** the live room is a dark ground with a title and one line, which on Windows says the picture is not in the Windows version yet (`docs/architecture.md` 4.2; `Tests/stage_plain.py` is its test on the Mac). Before that, "plain" on Windows came out as the first room, a white-walled room with cut-out instruments; that room is deleted. The equipment room's plain form (named blocks on a dark ground) and the amp page's are unchanged.
- **Milestone 2 (W6):** a Windows `Art`: decoding with JUCE's own PNG and JPEG readers into ordinary images, composing with JUCE's drawing. Simple first; then measured against the Mac's budget (180 MB at 1440 x 900, `docs/architecture.md` 4.2) and for how long a visit to a room takes. If it is too heavy or too slow: Windows' own picture reader, which can decode smaller than the file (from memory). JUCE draws through Direct2D on Windows; how large software pictures behave there is not known to me and is the first thing to measure.
- **Not for friends before W6.** The owner's rule is to finish before showing (no placeholder pictures): milestone 1 with plain rooms is for the owner's desk only.

`AmpPage.cpp` is not in this: it reads its pictures with `ImageFileFormat::loadFrom` (line 104), which is JUCE's and works everywhere.

### 2.4 CMakeLists.txt

| Line or part | Change |
|---|---|
| `project (... LANGUAGES C CXX OBJCXX)` | `OBJCXX` only on Apple (`enable_language` inside `if(APPLE)`) |
| `CMAKE_OSX_DEPLOYMENT_TARGET` | Stays; ignored off Apple |
| `juce_add_gui_app` | Works on Windows as it is. The bundle id and the microphone text are ignored there; the icon becomes the exe's (JUCE's CMake does this; not tried) |
| The three `.mm` sources, `PluginScreen.cpp`, `PluginEmbedTrial.cpp`, `StageArt.cpp` | Apple only. Windows: `Source/win/PlatformWin.cpp`, `Source/win/StageArtWin.cpp` |
| The asset mirror (`POST_BUILD`, `cmake/mirror_folder.cmake`) | `$<TARGET_BUNDLE_CONTENT_DIR>` is Apple's. On Windows: `$<TARGET_FILE_DIR:LiveRoom>/Resources/stage` and so on. The script's guard accepts only `.../(build-drums|build)/....app/Contents/Resources/<name>`: add the Windows shape, still only under those two build folders |
| `juce_add_binary_data` | Nothing. Since 2026-12-15 it holds four files only (`appicon.png`, `remote.html`, `stage/credits.json`, `software_credits.json`): the first room's pictures left it (`29d940f`) |
| `LiveRoomNam`: `-w`; `Amp.cpp`'s `-isystem` options | The Windows spellings. The rule that only `Amp.cpp` sees Core's and Eigen's headers stays |
| ~~`LIVEROOM_STAGE_LIVE`~~ | Removed from `CMakeLists.txt` on 2026-12-15 (`85c396e`): nothing to do |
| `JUCE_PLUGINHOST_AU=1` | Apple only. Windows adds `JUCE_ASIO=1` and `JUCE_DIRECTSOUND=0` |
| `"-framework CoreImage"`, `"-framework ImageIO"`, `sqlite3` | Apple only; Windows links what section 2.2 says |
| New, Windows only | Source files read as UTF-8 (about twenty files hold non-ASCII letters inside quoted text, such as "·"; without the switch Microsoft's compiler reads them in the PC's code page); the C++ runtime linked in (so a friend needs no Microsoft runtime installer); `NOMINMAX` |

### 2.5 Neural Amp Modeler's Core and Eigen on a PC

- **It should compile:** Core has its own Windows lines (`NOMINMAX`, and `NAM/compiler.h` picks `__restrict` for Microsoft's compiler). Not tried.
- **Speed is the question.** Every cost in `docs/nam-plan.md` was measured on Apple silicon with Clang; the comments in `NAM/wavenet/a2_fast.cpp` speak of NEON. On x86-64 Eigen uses SSE2 unless told more. Telling the compiler AVX2 can be much quicker, and then the app will not start on a processor without AVX2 (roughly: before 2013 for Intel, before 2015 for AMD).
- **A rule if AVX2 is used (as first written; replaced on 2026-12-15 by 2.5.1):** the switch goes on `LiveRoomNam` and on `Amp.cpp` together, or on neither. Eigen's types are laid out differently with and without it, and those are the only files that see Eigen. It is the same kind of rule as `NAM_SAMPLE_FLOAT` today.
- **Order:** build plain first (W3), run `Tests/amp_bench.py` and `amp_cost.py` on the owner's desktop, then decide. The owner's point 7 (how old the friends' PCs are) feeds this. **Done and decided (2026-12-15, section 11): AVX2, yes.** How it is built: 2.5.1.
- **Denormals.** On Intel and AMD processors very small numbers can make a block take many times longer; on Apple silicon this hardly shows. Before the port only the amp's own `processBlock` switched them off (`Amp.cpp:2057`, `amp::Processor::processBlock`). The gain ramps, the mixes, the Studio's tracks and every hosted plugin ran without. **One line at the top of `Timeline::audioDeviceIOCallbackWithContext`, on Windows only, so the Mac's arithmetic is not touched.** This is a change on the audio thread: architect's review, `docs/realtime-rules.md` section 8. **In since `c6fa585` and reviewed 2026-12-15: safe, nothing to change in it** (`docs/realtime-rules.md` 9.1; `Tests/denormal_blocks.py`). **Asked for by the review, not yet built:** the same line, Windows only, as the first line of `Timeline::renderOffline`, so that an export is made in the arithmetic the song is played in (audio-engine; not the audio thread, no second review).
- **"No heap call" is not carried over from the Mac.** It was measured there. Microsoft's standard library and Eigen's Windows paths are other code. It is measured again on Windows (section 6.3) before a friend plays through it. It is counted on the build friends get, the one with AVX2: under it Eigen works in other sizes and asks for memory lined up to 32 bytes, by other calls.

#### 2.5.1 AVX2: how it is built (architect, 2026-12-15; built by plugin-host 2026-12-16 in ae2904a, as written but for the deviations at the end of this section)

The owner's yes is in section 11. Measured in W3 with the switch on `LiveRoomNam` and `Amp.cpp`: six A2 Full amps with cabs at 64 samples, 50 % of the block plain, 36 % with AVX2. What follows was decided by reading (`CMakeLists.txt`, `Amp.cpp`'s includes, Core's sources, JUCE 9.0.5's `juce_dsp`) and by asking the desktop's compiler what the switch means; nothing was built or run for it.

**1. The whole program gets the switch, not two files of it.** `/arch:AVX2` goes on the target `LiveRoom` (our sources and JUCE's modules, which are compiled inside it) and on the target `LiveRoomNam`: one CMake variable, set once inside `if(MSVC)`, given to those two targets with `target_compile_options`. Not `add_compile_options` (it would reach the start check, point 2) and never on a single file. Debug and Release alike. Why the whole program, where the first rule said `LiveRoomNam` and `Amp.cpp`:
- **Nothing is gained by leaving the rest plain.** There is no second way through the program for an older processor: without AVX2 the amp cannot run, and the amp is why a friend has Live Room. A program that picks its code by processor keeps files plain; this one does not pick.
- **Files built two ways in one program share code without saying so.** Every inline function and template in a header that both kinds of file read (the standard library's, JUCE's, `Amp.h`'s) is compiled once for each kind under one name, and the linker keeps one of them, not of our choosing. Where the two differ in layout that is a silent fault: Eigen's types (lined up to 16 bytes plain, 32 with the switch), JUCE's `dsp::SIMDRegister` (4 floats or 8: `juce_dsp.h` picks by `__AVX2__`) and `dsp::AudioBlock`'s default alignment, which follows it. Where they differ only in arithmetic (point 6: a multiply and an add become one instruction), which form the mixer's ramps get would depend on the order of the link.
- **The cab is JUCE's `dsp::Convolution`**, whose own code is in JUCE's module file. With the switch on `Amp.cpp` alone, the header and its own code would be built two ways; they agree today (nothing `Amp.cpp` names holds a `SIMDRegister`: read, `juce_Convolution.h`, `juce_AudioBlock.h`), and nothing would say so when they stop.
- **x86 arithmetic comes nearer the Mac's.** Clang fuses a multiply and an add wherever the processor can (`-ffp-contract=on`, its default on both systems); arm64 always can, x86 only with the switch.
- **The cost:** every figure and print taken on Windows so far is of the plain build (W2's and W3's block costs, `denormal_blocks.py`'s, the amp's bench). They are taken again on the build with the switch; the Windows prints of `--test-amp` are made from it and from nothing else. **Not measured:** the whole program with the switch. The 36 % is of the trial with it on `LiveRoomNam` and `Amp.cpp` (the same files have the same switch here, so the amp's figure is expected no worse); plugin-host takes it again with the build, and what a device block costs with it (`denormal_blocks.py`'s first place) beside the plain build's 69 us or so.

**2. One file is never built with it: the start check.** `Source/win/StartCheck.c`, in a target of its own (`LiveRoomStart`, an OBJECT library, linked into `LiveRoom` as `LiveRoomNam` is), so that the two targets' switch cannot reach it. It is **C, not C++**, and includes `<windows.h>` and `<intrin.h>` only: a C file has no inline functions or templates to share with the files that have the switch (point 1's second reason, turned round). Built with `/GS-` (it runs before the runtime has set up the stack check). `LiveRoomAssets` (data) has no switch either, which matters to nothing.

**3. The start check is the program's entry point.** Core registers its kinds of amp sound from static objects (`static ConfigParserHelper _register_...` in six of its files; `activations.cpp` builds a map), JUCE has statics of its own, and all of them run before `WinMain`: on a processor without AVX2 the program would die there, before any line of `Main.cpp`. So the check is not in `main`, not in a static object and not in the application's `initialise`:
- `target_link_options (LiveRoom PRIVATE /ENTRY:LiveRoomStart)`. `LiveRoomStart` (in `StartCheck.c`) asks the processor, and then either calls the runtime's own entry, `WinMainCRTStartup` (JUCE's `START_JUCE_APPLICATION` gives `WinMain`, not `wWinMain`: read), or tells the person and ends. Nothing of ours, of JUCE's or of Core's has run when it asks: the runtime is not set up yet, so it may call only `kernel32` and `user32`, keep nothing on the heap and use no runtime function.
- **What it asks**, with `__cpuid` and `__cpuidex`, bit by bit, each named in the code: leaf 0 reaches 7; leaf 1 ECX has SSE3 (0), SSSE3 (9), FMA (12), CMPXCHG16B (13), SSE4.1 (19), SSE4.2 (20), MOVBE (22), POPCNT (23), OSXSAVE (27), AVX (28), F16C (29); leaf 7 subleaf 0 EBX has BMI1 (3), AVX2 (5), BMI2 (8); leaf 0x80000000 reaches 0x80000001, whose ECX has LAHF (0) and LZCNT (5); and Windows keeps the wide registers for a thread: `GetEnabledXStateFeatures() & XSTATE_MASK_AVX` (Windows' own answer; `_xgetbv (0) & 6` asks the processor the same). That is every instruction set the compiler may use by itself under the switch (point 6). **Not** `IsProcessorFeaturePresent (PF_AVX2_INSTRUCTIONS_AVAILABLE)` alone: it speaks for AVX2 and not for FMA, BMI, LZCNT or MOVBE, and (from memory, not checked) an older Windows 10 does not know the number and answers no.
- **Without them:** one plain box, `MessageBoxW (NULL, ..., L"Live Room", MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND)`, then `ExitProcess` with a code of its own (64). The sentence, until W7's review words it: "Live Room cannot run on this computer. Its processor does not have AVX2, which Live Room's built-in amp needs. Most PCs sold since about 2015 have it; some low-cost ones (Intel Celeron, Pentium and Atom) did not until about 2021. Nothing is wrong with this copy of Live Room, and installing it again will not help." beginner-advocate reads it in W7.
- **A test copy has nobody to press OK.** With `LIVEROOM_DATA_DIR` set (asked with `GetEnvironmentVariableW`) there is no box: the code alone. And with `LIVEROOM_OLD_PROCESSOR` set as well, the check answers "without them" on any processor: the one door a test has, since the desktop has AVX2. Without `LIVEROOM_DATA_DIR` that second name does nothing, so the installed app has no such door.

**4. What keeps it from drifting** (each is a line that stops the build, not a habit):
- `StartCheck.c` begins `#if defined (__AVX__)` / `#error`: it can never be built with the switch.
- `Amp.cpp`, inside `#if JUCE_WINDOWS`: `#ifndef __AVX2__` / `#error`, and after Core's headers `static_assert (EIGEN_MAX_ALIGN_BYTES == 32)`. Since a file's own options only add to its target's, this speaks for every file of `LiveRoom`, JUCE's included.
- `LiveRoomNam` gets one small file of ours, Windows only (`Source/win/NamBuiltAs.cpp`), with the same two lines (it sees Eigen through the target's own include folders): Core's sources stay unchanged, and the target says from inside how it was built. 32 on both sides is what "Eigen laid out one way" means; 64 (AVX-512 on one side) would stop it too.
- Only `Amp.cpp` and `LiveRoomNam` are given Core's and Eigen's folders, as today: no other file can see an Eigen type at all.
- CMake's Visual Studio generator writes `/arch:AVX2` into the project as `<EnableEnhancedInstructionSet>AdvancedVectorExtensions2</EnableEnhancedInstructionSet>`, not as the words `/arch:` (its flag table on the desktop, `v143_CL.json`: read; the project it writes: not looked at). **`Tests/amp_hold.py` looks for the words `/arch:` in `LiveRoom.vcxproj` and would find none:** it would build its copy of `Amp.cpp` plain and link it to `LiveRoomNam`'s objects built with the switch, the very fault of point 1, with no word said. It reads that setting before the switch goes in. `Tests/win_tools.py`'s `APP_RELEASE` gains the switch, and `amp_bench.py`'s `--avx2` becomes what it builds unasked (`--plain` for the comparison).
- No link-time optimisation over the start check, ever (none is on today: `juce_recommended_lto_flags` is not linked), and no address sanitizer in it (W5): both would put other code before the question.

**5. A check of the start, kept in `Tests/`** (plugin-host writes it with the build; no window, no sound, no test copy left running; the sketch of `StartCheck.c` in the architect's report was read by the desktop's compiler for its syntax, with and without the switch, and not built): the built program's entry point is `LiveRoomStart` (the linker's map, or the file's own header read with `llvm-readobj`); `StartCheck.obj` holds no instruction that names a `ymm` register or is coded the AVX way (`llvm-objdump -d`); started with `LIVEROOM_DATA_DIR` at an empty folder under `%TEMP%\liveroom-tests` and `LIVEROOM_OLD_PROCESSOR` set, the program ends inside two seconds with the chosen code and the folder is still empty (nothing of the app ran); started with neither, on the desktop, it starts as before. The box itself is looked at once by hand, by starting a build whose check was turned round for that one run, not by a door in the program.

**6. What the switch means with the compiler in use** (clang-cl 19.1.5 with Visual Studio's Build Tools; asked on the desktop with an empty file, which builds nothing): `/arch:AVX2` is `-target-cpu haswell`. It defines `__AVX__`, `__AVX2__`, `__FMA__`, `__BMI__`, `__BMI2__`, `__LZCNT__`, `__MOVBE__`, `__POPCNT__`, `__F16C__`, `__SSE3__` to `__SSE4_2__`, and five that only a hand-written call could use (`__PCLMUL__`, `__RDRND__`, `__FSGSBASE__`, `__INVPCID__`, `__XSAVE__` with `__XSAVEOPT__`: not asked for at start, and never to be used; INVPCID is missing on AMD before Zen 3). So the switch is not "AVX2" alone: it is a processor of 2013's kind, whole, and the start check asks for all of it. Microsoft's own compiler means something else by the same switch (from memory: it defines no `__FMA__`, so Eigen would build another way): every file with the switch is built by one compiler, as today.

**7. Risks, named.**
- **Arithmetic moves.** With FMA a product and a sum are rounded once, not twice: the amp's filters and gains, the mixer's ramps and the limiter give last bits other than the plain build's. Where a test asks for the same bytes on two ways through the code (`--test-mix` at the centre, the amp's left side with the Doubler on, Transpose at 0), it has passed on the Mac, whose compiler fuses the same expressions; it is run again on Windows with the switch before anything is concluded from it.
- **Denormals are still off.** The control register `ScopedNoDenormals` sets governs the AVX instructions as it does the SSE ones: `c6fa585` covers this build unchanged.
- **Microsoft's runtime is not rebuilt.** It is linked in as Microsoft built it and picks its own fast paths by the processor at run time (copying, and from memory its `exp`, `pow` and the like, which use FMA where the processor has it): safe on any processor, and its results were never the Mac's. What is ours to watch is the other half: the standard library's templates, which are compiled by us inside whichever file uses them and so take that file's switch. Under point 1 they are built one way everywhere.
- **JUCE built this way is less trodden than JUCE built plain.** Named, not met: `juce_dsp`'s 8-wide `SIMDRegister` (we use none) and the cab's FFT under the wider instructions. The cab is in `--test-amp`'s prints and in `amp_engine.py`; if JUCE's code misbehaves under the switch, the fall-back is the first rule (the switch on `LiveRoomNam` and `Amp.cpp` together, the start check as it is), and then `Amp.cpp` may name no `dsp::SIMDRegister`, make no `dsp::AudioBlock` that allocates, and the architect is asked first.
- **Hosted plugins and the driver are built plain.** Code that used the wide registers and calls code that did not can slow the callee unless the registers' upper halves are cleared first; Clang does that by itself (`vzeroupper`) and must be left to: never `-mno-vzeroupper`.
- **Who is turned away.** Not only PCs from before 2013 to 2015: Intel's Celeron, Pentium and Atom lines had no AVX2 until about 2021 (from memory, not checked against Intel's lists). A friend with a low-cost laptop of 2019 may meet the sentence. The owner knows the measured gain; this is the price beside it.
- **As built (plugin-host, 2026-12-16; ae2904a, 6133783, 4f9fab4).** JUCE did not misbehave under the whole-program switch; `Tests/start_check.py` passes (entry point, no wide instruction in the check's object, a pretended old processor exits 64 in 0.03 s with its data folder empty, a normal test copy starts). Where it differs from the above: the entry point is shown by the exe's header and the code at that address, not a linker map (lld-link made none); the XState check asks `XSTATE_MASK_LEGACY_SSE | XSTATE_MASK_AVX`, as `_xgetbv (0) & 6`; the "normal run" is a test copy with its own data folder. Six A2 Full with cabs at 64 samples: 49 % of the block plain, 36 to 39 % built this way. Open for the architect, measured once each: the cab alone and a 480-sample device block with 16 tracks cost a few microseconds more than plain, not less.

### 2.6 Looked for and not found, or not a problem

- `JUCE_MAC` appears only in the two places in `MainComponent.cpp`. There is no `__APPLE__`, no `fork`, no child process, no file permissions set, no Keychain use in the app today (the TONE3000 plan, on hold, would use it; on Windows that would be the Credential Manager, when that plan returns). `deploy.sh` and its signing keychain are the Mac's and have no Windows twin in this plan.
- Tracked file names: none differ only by case, none has a character Windows refuses, none is a reserved name, none is longer than 180 characters. Every text file in git has LF line ends, and there is no `.gitattributes`: on Windows git may rewrite them as CRLF on checkout, which would change `remote.html` as built into the app and the fixtures. The Windows clone sets `core.autocrlf false` (section 5); a `.gitattributes` on `devel` would make it sure for everyone and is the architect's to add after the checkpoint.
- Paths written with `/` inside `File::getChildFile` are fine: JUCE turns them. Environment variables, MIDI (JUCE uses Windows' own), file choosers, "show in folder" are JUCE's.
- `Companion/ios` and the phone page are not built for Windows and are unaffected, but for the words in W7.

## 3. Audio on Windows

### 3.1 What JUCE offers

With `JUCE_ASIO=1` JUCE lists, in this order (`juce_AudioDeviceManager.cpp:338`): "Windows Audio", "Windows Audio (Exclusive Mode)", "Windows Audio (Low Latency Mode)", "DirectSound", "ASIO". DirectSound is switched off (`JUCE_DIRECTSOUND=0`): it is slow and one more thing to choose wrongly.

| | ASIO | Windows Audio (WASAPI) |
|---|---|---|
| Needs | The interface maker's driver, installed by the PC's owner | Nothing |
| Delay | Small: the driver's buffer, 64 to 256 samples | Shared: tens of milliseconds. Low Latency and Exclusive modes are better; how much on a given PC is not known until tried |
| Outputs | Every output of the interface as one device, so a pair for each player | One Windows device at a time. Makers' drivers usually show a many-output interface to Windows as several stereo devices, so only one pair can be opened: one mix (not verified for the UMC1820's driver) |
| Sample rate | Asked of the driver | Shared modes run at the rate set in Windows' sound settings and cannot change it |
| Other programs | Many drivers give the interface to one program at a time | Shared modes mix with everything else |

So: **ASIO is the band's way and the recommended way; Windows Audio is "one person, one pair of headphones, more delay".** The mix model does not change: inputs, the players' mixes and the Main mix are counted in channels of whatever one device is open (`docs/architecture.md` section 3, "Outputs"), and there is still no fixed assignment of outputs to people.

### 3.2 The UMC1820

Behringer has a Windows driver with ASIO for it, got from Behringer's own download pages. **Not verified here:** its present version, whether it shows all 18 inputs and 20 outputs to ASIO with the names one expects, whether its buffer can be set from the program or only in its own panel, and how it shows itself to Windows Audio. First job of W3 on the desktop, if the owner's Windows desktop has a UMC or another interface (owner's point 3).

### 3.3 Choosing the device

- **First run (no `audio.xml`).** Today: open the default device, ask for 128 samples. On Windows: if any ASIO driver is installed, choose the ASIO type and open nothing until the person picks their interface (a PC can hold several ASIO drivers, some of them stand-ins like ASIO4ALL that open the PC's own sound). If none is installed: say so in plain words and offer Windows Audio with its cost. The words and the flow are a design (ux-designer, then beginner-advocate), W7; for milestone 1 the owner picks ASIO in Audio settings by hand, which the existing `AudioDeviceSelectorComponent` allows.
- **48 kHz.** The built-in amp is silent at any other rate and says so (`Amp.cpp:2248`; no resampler yet). On a Mac the band's interface simply stays at 48 kHz. On Windows a first run must ask the driver for 48 kHz, and in the shared Windows Audio modes the rate is whatever Windows' sound settings say (often 48, sometimes 44.1), which the app cannot change. For a friend on a PC's own sound this is the likeliest "no sound" of all. Either the message tells them where the setting is in Windows, or the resampler of `docs/nam-plan.md` is brought forward (owner's point 8).
- **Buffer size.** 128 on first run, as now. JUCE takes the sizes from the driver (`getBufferSize`); many drivers offer exactly one, the one set in their own panel. JUCE's settings component shows a button for the driver's panel on ASIO. The plain-language line ("If you hear crackles, make this larger; if you feel a delay, smaller") must then point at that button.
- **The interface going away and coming back** (`Engine::watchDevice`, every 2 s: reopen the chosen interface, close stand-ins, notice a stall). It compares device names and counts blocks, which is not Mac-specific, but ASIO has no "device arrived" notice: whether a USB interface pulled and put back is found again is to be tried by hand in W3. "The band's own interface or nothing" (no falling back to the PC's microphone beside its speakers) holds on Windows too.
- **The second input device** (`SecondInput.h`): left out at first; later a Windows Audio device beside the ASIO one. Two ASIO drivers at once is not something to lean on.
- **Latency figures for takes.** `Take::shift` trusts what the device reports (`docs/realtime-rules.md` section 5). ASIO drivers differ in honesty. One cable from an output to an input and a recorded click says how many samples a take is off (W8).

## 4. Licences

Read on 2026-12-14. I am not a lawyer; the owner decides.

**Steinberg's ASIO SDK.** Since October 2025 it is offered under two licences, at the user's choice: Steinberg's own ASIO licence, or the GPL version 3. JUCE 9.0.5 carries the SDK's headers itself (`third_party/JUCE/modules/juce_audio_devices/native/asio/`), and their `LICENSE.txt` says so in these words: "licensed under the terms of the Steinberg ASIO License, or alternatively under the terms of the General Public License (GPL) Version 3". JUCE's own list of what it contains (`JUCE.spdx.json`) records it as "LicenseRef-Steinberg-ASIO OR GPL-3.0-only", and JUCE's change list says "Included the ASIO SDK source files directly (GPLv3 license)". So `JUCE_ASIO=1` needs no download and no account.

- *Under the GPLv3:* no agreement to sign, no fee. The program that contains it must be given out under terms the GPLv3 allows, with its source. The SDK's licence file adds, as a recommendation, to follow Steinberg's usage guidelines for the ASIO name and logos.
- *Under Steinberg's own licence:* royalty-free by Steinberg's FAQ, but a signed agreement with Steinberg is needed before publishing, with their rules for the name and logo. It leaves Live Room's own licence open.

**JUCE 9.** Either the AGPLv3, or JUCE's own licence, whose free tier ("Starter") allows a closed program while the revenue or funding behind it stays under 20 000 US dollars in twelve months (JUCE 9 End User Licence Agreement, section 1.2, as read today). `third_party/JUCE/LICENSE.md` says the same two ways.

**What follows.**

| Way | JUCE under | ASIO under | Live Room's own code | Paperwork |
|---|---|---|---|---|
| **A (recommended)** | AGPLv3 | GPLv3 | AGPLv3, source public | A licence file in the repository; the source offered with each release |
| B | JUCE Starter | Steinberg's licence | The owner's choice, may stay unlicensed or closed | A signed agreement with Steinberg; the 20 000 dollar limit |
| C | Either | Not used | Either | None, and no ASIO: one stereo pair, more delay (section 3.1). Not a band's Live Room |

A mix of "JUCE Starter" with "ASIO under the GPLv3" does not work: the GPL asks that the whole program can be passed on under its terms, and JUCE's own licence does not allow that. AGPLv3 and GPLv3 are written to be combined (section 13 of each).

Way A fits what is already true (the repository is public, the release is free). What it asks:

- A `LICENSE` file (AGPLv3) in the repository, on `devel` and on `main`. **Today there is none on either branch**, so as it stands nobody else has any rights in the code, and which of JUCE's two licences the 0.1.0 Mac release rests on is written nowhere I could find. The decision covers the Mac app too.
- Each release points at its source: the tag on GitHub, and the pinned versions of JUCE, NeuralAmpModelerCore and Eigen that the README already names.
- Because phones use the app over the network, the AGPL's section 13 is best met by a line with the source's address in the Credits window and on the phone page.
- Everything else in the program is compatible: NeuralAmpModelerCore and nlohmann's JSON (MIT), Eigen (MPL 2.0), the VST3 SDK inside JUCE (MIT since 3.8.0, per `JUCE.spdx.json`), SQLite (public domain). The room's pictures are data beside the program under CC0, CC BY 4.0 and Apache 2.0, credited as now. The look-alike amp pictures are their own question (`docs/amp-looks-plan.md`) and this changes nothing there.
- The Credits window gains the ASIO line ("ASIO is a trademark and software of Steinberg Media Technologies GmbH") in `Assets/software_credits.json`.

## 5. Rules for the session on the Windows desktop

To be put before that session as it starts: proposed here as a section for `.claude/CLAUDE.md`, "On the Windows desktop", which the owner adds or asks a session to add (this plan does not touch `CLAUDE.md`). The Mac's rules stay as they are; where they speak of `deploy.sh`, `dist/`, `pkill` and `~/Library`, these are their Windows forms.

**This machine and the band's.**
- This is the owner's Windows desktop. The band's Mac, its installed app and its data are not here and are never reached from here: no SSH to the Mac, no copy of its data folder, no band recordings (owner's rule: made-up sources only).
- Once Live Room is installed on this desktop for the owner's own use, that copy is "the real app" here: its data is `%APPDATA%\LiveRoom`, its port is 8750. Never write there, never send port 8750 anything but a read-only GET, never stop it. Install or replace it only when the owner says yes, each time.

**Test copies.**
- Built in `build-drums` in the clone (the same folder name as on the Mac: the guards know it). Started only through `Tests/lr.py`, with `LIVEROOM_DATA_DIR` set to a folder under `%TEMP%\liveroom-tests`. Never start a build with no data folder of its own.
- One at a time. Stopped by process id or through `Tests/lr.py`. Never `taskkill /IM "Live Room.exe"` or any stop by name: it would take the real one too.
- After any run, check that no test copy is left: list the processes whose program is under `build-drums` and stop those by id.
- Test copies answer on 127.0.0.1 only, from port 8751, so Windows Firewall is never asked about them. If a Firewall question ever appears, do not answer it: only the owner does.

**Sound.**
- A test copy is muted by default (`LIVEROOM_STUDIO_SILENT`). Anything that makes sound, or that opens an ASIO driver (many give the interface to one program and cut off whatever else was playing), needs the owner's OK at that moment.
- Never change Windows' sound settings, the default device, a driver's panel, the power plan or the microphone privacy setting. Say what is needed and let the owner do it.

**Installing.** Nothing is installed, updated or removed without the owner's yes, item by item, with the name, the source and the size said first:
- Git for Windows; Python 3 (the tests; one test uses numpy).
- Visual Studio Build Tools 2022 with the C++ workload, a Windows SDK and "C++ Clang tools for Windows" (several GB).
- CMake 3.22 or later. Ninja only if wanted: the Visual Studio generator needs neither Ninja nor a prepared command prompt.
- The audio interface's ASIO driver, from its maker's own site, installed by the owner (it asks for administrator rights). Never ASIO4ALL or another stand-in unless the owner asks for it.
- `third_party/`: JUCE 9.0.5, NeuralAmpModelerCore v0.6.2 and the Eigen commit it pins, by the commands in the README on `main`. Later, with their own yes: a QR library, SQLite's source if Windows' own will not do.
- No administrator rights taken, no registry edits, no Firewall rules, no antivirus exclusions, no OpenSSH server switched on, no accounts or keys made. If the owner wants SSH from the Mac for compiling, the owner switches it on; over SSH only `cmake --build` and the aids that have no window are run (a program started that way has no screen and may have no audio devices).

**Git.**
- `git config core.autocrlf false` in the clone, before the first checkout of files (or clone with `-c core.autocrlf=false`).
- Work on `windows`, cut from `devel`. Commit as on the Mac: `git -c user.name="Live Room" -c user.email="liveroom@localhost" commit`. Run `git status` first and commit only your own files.
- Bring `devel` in often: `git fetch origin`, then `git merge origin/devel` into `windows`, at least at the start of every session and before every push.
- Push `windows` only (`git push origin windows`), when the owner has said so (owner's point 5: a standing yes for this one branch would save many questions). **Never push `devel` or `main`, never force a push, never rewrite pushed history.** How `windows` reaches `devel` is section 9.
- In a file the Mac also builds, change nothing the Mac would compile differently: Windows lines go inside `#if JUCE_WINDOWS`, or better into a file under `Source/win/`. Where a shared line must change for both, say so in the commit message so the Mac side tests it at the merge.

**As everywhere:** read `docs/architecture.md`, `docs/realtime-rules.md`, `docs/protocol.md` and this plan first; visible words follow `docs/glossary.md`; no control the engine cannot back; report what was checked and what was not; a picture not looked at is not a check; anything on the audio thread goes to the architect for review.

## 6. Tests

### 6.1 What `Tests/lr.py` assumes, and what changes

| Line | Assumes | Change |
|---|---|---|
| 7 `APP` | `.../Release/Live Room.app/Contents/MacOS/Live Room` | By platform: `...\LiveRoom_artefacts\Release\Live Room.exe` |
| 8 `WORK` | `$TMPDIR` or `/tmp` | `tempfile.gettempdir()` |
| 10 `REAL` | (gone, 2026-12-14: no test reads the band's folder; `lr.py` keeps only a guard that refuses it) | `fresh_band()` refuses on every system (exit 77). `fixture_band()` and `once()` write `NO_PLUGINS`; real plugins come only from the tests' own scan (`lr.need_real_plugins()`) |
| 85 to 95, 194 to 203 | `os.kill (pid, SIGTERM)`, `os.kill (pid, 0)` to see if it has gone, `SIGKILL` | **On Windows these do other things:** `os.kill` with 0 sends a Ctrl-C event, with anything else ends the process at once (no time to save), and `SIGKILL` does not exist. Keep the `Popen` objects instead of bare ids: ask the copy to close (`taskkill /PID <id>` without `/F` posts the window a close, which goes the road of the close button; that it then saves as the Mac's does on SIGTERM is to be checked), wait with `p.wait (timeout)`, then `p.kill()` |
| 100 to 105 `running_test_copies` | `ps -axo`, looking for `/build-drums/` and `MacOS/Live Room` | Windows' process list with each program's path (PowerShell `Get-CimInstance Win32_Process`), the same two-part test with `\build-drums\` |
| 142 | `lsof` to find which port this process listens on | `netstat -ano` and the process id (or PowerShell `Get-NetTCPConnection -OwningProcess`). No change to the app |
| 123, 182 | Environment variables | The same |
| 135, 185 | The copy's output caught in a file or a pipe | To be checked first: `Live Room.exe` is a windowed program, and whether what `--test-mix` and the others print reaches a pipe on Windows is not known. If not, those aids write to a file named on the command line |

Other tests call Mac programs themselves: `lsof` (`hat_window.py`), `ps` (`mixer_shots.py`, `mixer_tab.py`, `one_home.py`: these move into `lr.py` helpers), `sips` (`mixer_shots.py`), `sample` (`amp_page.py`, only when the copy hangs), `clang++ -mmacosx-version-min` (`amp_heap.py`, `amp_bench.py`), `swiftc` (`wk.swift`, which draws the phone page in WebKit for `phone_page.py`, `page.py`, `hat_record.py`). Tests are run as `py -3 Tests\<name>.py` or `python Tests/<name>.py`.

One helper file, changed once, on the Mac side of the seam: `lr.py` keeps working on the Mac exactly as it does (qa-tester runs two or three Mac tests after the change), and the Windows forms sit behind `sys.platform == 'win32'`.

### 6.2 Which tests matter first

1. **No device, no window** (W2): `--test-mix` (the pan law, bit for bit), `--test-limiter`, `--test-click`, `--test-midi-log`, `--test-places` through `lr.once`: `Tests/mixer_pan.py`'s first part, `stage_places.py`'s table. They show that another compiler did the engine's arithmetic the same.
2. **The amp alone** (W3, W5): `--test-amp` (`AmpTest.cpp`), `amp_models.py`, `amp_bench.py`, `amp_cost.py`, `amp_doubler.py`, `amp_transpose.py`, `amp_hold.py`, `amp_heap.py`. These build small programs from Core and Eigen, so their compiler lines get a Windows form.
3. **The amp in the engine, with a band of its own** (W5): `amp_engine.py`, `amp_band.py`, `mix_doubler.py`, `mixer_pan.py`, `phone_pedals.py`, `phone_pan.py` (the last two speak the protocol over HTTP and need no WebKit).
4. **A take with made-up sources** (W8): `studio_take.py`, `recordings.py`, `track_kept_level.py`, as far as they need no real band.
5. **The screens' own dumps** (`amp_page.py`, `stage_tab.py`, `mixer_tab.py`, the Studio's): later. Many of their figures are pixels, and the font is another.

Not on Windows: anything that needs Neural DSP or Superior Drummer (`drum_*`, `kit_*`, `my_kit*`, `hat_*`, `ndsp_*`, `plugin_*` on real plugins), `plugin_embed.py`, `plugin_screen.py`, the WebKit page tests, `umc_*` (they are written for the band's own interface on the Mac), the thread sanitizer builds (Windows has none; the shared code goes on being checked by the Mac's). Windows has an address sanitizer: one build with it at W5. (`stage_pedals.py`, `plugin_pedals.py` and the 3D room's `stage_live*` tests were on this list; they were removed on 2026-12-15. `Tests/stage_plain.py`, new that day, is one that should run on Windows once the screens' dumps do: with no pictures there it is the room a Windows build shows. The test holds the Mac's two sentences, so it needs the Windows ones beside them.)

### 6.3 The heap count, and the real-time review

`AmpTest.cpp` and `Tests/amp_heap.cpp` count every heap call on the processing thread through a hook only macOS has. **Done in step W5 (2026-12-16, qa-tester): 0 on Windows, for every kind `kindPlaysLive` allows, on the AVX2 build.** The way chosen is neither of the two named but the second taken a layer lower: `Source/win/HeapCount.h` replaces the program's three imports from KERNEL32 (`HeapAlloc`, `HeapReAlloc`, `HeapFree`, which every malloc, aligned form, new and delete of an `/MT` program ends in) for the length of a count; the debug runtime's hook was not usable (another build of the standard library, Eigen and JUCE, and not available inside the Release app where `--test-amp` counts). Controls prove the count sees each way of asking for memory before any 0 is believed; `ConvNet` counts 22 in its first piece, as on the Mac. All of it, with the figures: `docs/realtime-rules.md` 9.3. `AmpTest.cpp`'s counts (71 figures, cabs and the Transposer and Doubler in the engine included), `amp_transpose.py`, `amp_doubler.py` and `amp_bench.py` count the same way and read 0. The Mac's way is as it was.

Architect's real-time review for Windows, once, before milestone 1 is called done: the denormal line (2.5); that ASIO's callback reaches `Timeline::audioDeviceIOCallbackWithContext` with nothing of ours added; `Timeline::lateBlocks`, `slowestBlockMicros` and `underruns` from a test copy on the ASIO device at 64, 128 and 256 samples with six amps (the room check of `docs/room-check-d8-p7.md` in small); the heap count above. **As of 2026-12-15 (`docs/realtime-rules.md` section 9):** the denormal line is reviewed (safe); ASIO's way to the callback is read in JUCE's source and nothing of ours stands in it, with no driver opened yet; the figures at 64, 128 and 256 samples were taken in W3 (section 11), and the heap count in W5 (above): 0, on the build with AVX2 (2.5.1).

### 6.4 What only the owner can check, by ear and by hand

- A guitar through the built-in amp on ASIO at 48 kHz: the delay feels as on the Mac at the same buffer; ten minutes with no crackle at 128, then at 64.
- Each player's mix comes out of the sockets it was given; the Main mix out of its own.
- The Doubler: two takes, left and right; on one output, the played take alone. Transpose up and down.
- A take recorded and played back sits in time with a click (and with a cable from an output to an input, by how many samples it does not).
- A phone on the same Wi-Fi opens the address, picks a player, moves a level: no click, no lag worth the name. The Firewall question, as a friend would meet it.
- The interface pulled out and put back; the PC put to sleep and woken; another program playing sound when Live Room opens.
- On Windows Audio with no interface: that the delay is said honestly, and what a PC at 44.1 kHz says.

## 7. Building, checking, packaging

### 7.1 On the desktop

```
git clone -c core.autocrlf=false -b devel https://github.com/<owner>/<repository>.git
(third_party as in the README on main)
cmake -S . -B build-drums -G "Visual Studio 17 2022" -A x64 -T ClangCL
cmake --build build-drums --config Release
```

`-T ClangCL` is the compiler choice of section 1 point 6; without it the same lines use Microsoft's own. The program lands in `build-drums\LiveRoom_artefacts\Release\Live Room.exe`, with `Resources\` beside it.

### 7.2 A check on GitHub at every push (optional; the owner decides)

A workflow file (`.github/workflows/windows.yml`) on the `windows` branch: on `windows-latest`, fetch the three pinned libraries, configure, build, and keep the built folder as a download for a few days. GitHub's standard runners cost nothing for a public repository (GitHub's billing pages, read today). A second job on `macos-latest` that only compiles would say at every push whether the Mac still builds, which is exactly the worry of section 9; it cannot run the Mac's tests (no interface, no plugins).

- It is a standing piece of configuration in a public repository, so it is the owner's yes. It needs no secrets; it should be given read-only rights and run on pushes to `windows` and by hand, nothing else.
- It checks that it compiles. It cannot open a window that anyone sees, and it has no audio.
- It makes the Mac's SSH to the desktop unnecessary for the compile phase, without a door open on the desktop.
- `main` holds only what builds and runs Live Room (`CLAUDE.md`); whether `.github` belongs there is decided at the first release that has it.

### 7.3 What a friend gets

- **A folder:** `Live Room.exe` and `Resources\` (`stage`, `stage-equipment`, `amp`: about 170 MB of pictures today, which a zip hardly shrinks). The C++ runtime is linked in, so there is nothing else to install but the interface's driver.
- **A zip first.** Unzip anywhere, open `Live Room.exe`. Simple, needs no administrator rights, leaves nothing behind but the data folder. **An installer** (Inno Setup, free) when it is worth it: a Start menu entry, an uninstaller, and above all it can add the Firewall rule with one administrator question, which a zip cannot.
- **Data:** `%APPDATA%\LiveRoom` (the band, amp sounds, pedals, presets, songs). The old recorder's files go to the Music folder, as on the Mac. Songs can grow large there; that folder follows a user between PCs only in offices, not at home, so it stays simple.
- **Amp sounds:** none are in the app (`docs/nam-plan.md` section 4: nothing may be bundled from the libraries as they stand). A friend adds their own `.nam` and `.wav` files on the amp's page, as on the Mac. What they start with is the owner's open point there, not a Windows matter.
- **SmartScreen.** An unsigned download is met with "Windows protected your PC"; "More info", then "Run anyway" opens it. The README says so, as it does for the Mac's "Open Anyway". For a handful of friends that is enough.
- **Signing, if it goes wider** (Microsoft's own comparison, updated 2026-11-10): Azure Artifact Signing about 10 dollars a month, for individuals only in the USA and Canada; an ordinary certificate 150 to 300 dollars a year, on a hardware key; the dearer "EV" kind 400 and up and no longer any quicker past SmartScreen; SignPath Foundation signs qualifying open-source projects for nothing (which way A of section 4 would make Live Room). None of them removes the warning on the first day: a new signer earns trust as downloads accumulate.
- **The Firewall question.** The first time the real app listens for phones, Windows asks whether to let it through, and wants an administrator. If the person closes it or says no, phones cannot connect and nothing in the app knows why. The phone panel needs one honest line for that case, and the README a picture of the question (W7). Whether a home Wi-Fi set as "Public" in Windows blocks it even after a yes is to be tried.

## 8. Steps, who, in what order

A "session" is one focused working session of an agent with the owner in reach, about half a day of his attention. The figures are guesses.

**Before (Mac).**

| Step | What | Who | Sessions |
|---|---|---|---|
| P0 | The checkpoint (section 12) | The owner's yes; the sessions whose work it is | under 1 |
| P1 | The owner's points 1 to 5 (section 11) answered | The owner | |
| S1 | `CMakeLists.txt` by platform (2.4), no change to what the Mac builds; `.gitattributes` | architect specifies, plugin-host builds | 0.5 |
| S2 | `Source/Platform.h`: the native functions that today are declared here and there (`Engine.h:32` to 36, `Remote.h:6`, `PlayerScreen.cpp:9`, `PluginScreen.h:226` to 244) in one header, with "where the app's pictures are", SHA-256, the measuring priority, the computer's model, the memory figure. The Mac's bodies stay where they are | plugin-host | 0.5 |
| S3 | `StageArt.cpp` split in two (2.3) | ux-designer (the Stage's code) | 1 |
| S4 | The few lines of 2.2 in `Engine.cpp`, `Engine.h`, `SecondInput.h`, `Main.cpp`, `Remote.cpp`, `Amp.cpp` put behind the functions of S2 or `#if JUCE_PLUGINHOST_AU` | audio-engine (engine), companion-sync (`Remote.cpp`), plugin-host (`Amp.cpp`) | 1 |

Each of S1 to S4 is one small commit on `devel`, built in `build-drums` on the Mac, with the tests of what it touched run once (the builder's rule in `CLAUDE.md`). S3 waits for today's uncommitted changes to `StageArt.cpp`. The Windows session can begin W0 and W1 while S3 and S4 are still on their way, and will find what they missed.

**On the desktop.**

| Step | What | Who | Sessions |
|---|---|---|---|
| W0 | Tools installed with the owner's yes, the clone, `third_party`, the rules of section 5 in place, the `windows` branch | The owner, with the session | 0.5 |
| W1 | **It compiles.** The Windows side of `CMakeLists.txt`; `Source/win/PlatformWin.cpp` with stubs; whatever the first compile throws up, fixed without changing what the Mac compiles. The compiler chosen (section 1 point 6). The GitHub check, if the owner wants it | plugin-host leads; architect on call for anything that wants a shared line changed | 2 to 4 |
| W2 | **It opens.** The menu bar in the window and a home for the four app items; the font; the data folder; the test-build guard; pictures beside the exe and the amp's page drawn with them; the rooms plain. `Tests/lr.py` on Windows; the no-device aids pass | ux-designer (menu, font), qa-tester (`lr.py`), audio-engine (the aids) | 2 to 3 |
| W3 | **It plays.** ASIO and Windows Audio; the device picked by hand in Audio settings; 48 kHz; the built-in amp heard; fingerprints, the wide path, the measuring priority; the amp's cost on this PC and the AVX2 decision; the denormal line; pulled and put back. The owner at the desk for sound | audio-engine, plugin-host; architect reviews (6.3) | 2 to 3 |
| W4 | **A phone connects by its address.** `Remote.cpp`'s two socket functions; the address shown; the Firewall question met for the first time | companion-sync; the owner with a phone | 1 |
| | **Milestone 1** | architect signs it off against section 6.3 and the first four lines of 6.4 | |
| W5 | Tests widened (6.2, groups 2 and 3), the heap count, one address-sanitizer build | qa-tester | 2 |
| W6 | The room pictures on Windows (2.3), measured for memory and time | ux-designer builds; architect reviews the memory design; stage-artist looks at the result beside the Mac's | 3 to 5 |
| W7 | The beginner's way in: first-run audio setup in plain words (3.3), "this computer" for "this Mac" and "File Explorer" for "Finder" in the app and on the phone page, the QR code, the driver's panel button, the Firewall line. Designed, reviewed, then built | ux-designer designs, beginner-advocate reviews, ux-designer and mobile-app build, beginner-advocate's last pass | 2 to 3 |
| W8 | A take: recorded, played back, exported, in time (the cable test); the Studio opened and used for ten minutes | studio-features, audio-engine, qa-tester; the owner by ear | 2 |
| W9 | The zip, its README, the licence file and credits (section 4), the full test round once (qa-tester's milestone rule) | architect, qa-tester | 1 to 2 |
| | **Milestone 2: a build a friend can be handed.** `main` only when the owner asks for a release | | |
| W10 | Later, each only if asked for: other makers' plugins inside the Stage and their pictures for phones; Bonjour; the second input; Neural DSP presets and Superior Drummer on Windows; an installer; signing | plugin-host, companion-sync, audio-engine | not estimated |

The "this computer" wording of W7 changes sentences the Mac shows too. That is a visible change to the band's app, small and already the glossary's newer usage, and it is the owner's yes like any other (owner's point 9); the alternative is the word chosen by platform in one place.

Milestone 1: P0 to W4, about 8 to 12 sessions. Milestone 2: W5 to W9, about 10 to 14 more. W1 and W6 are the two that could be far off.

Docs that change as steps land (the architect's, not now): `docs/architecture.md` sections 1 (threads: "CoreMIDI", "one macOS process"), 6, 8 (the data folder) and 10 (build and tests); `docs/realtime-rules.md` gains a short section on Windows (denormals, the heap count, ASIO's thread); `docs/protocol.md` section 1 (Bonjour only on the Mac at first; the Firewall) and section 8 (`SIGPIPE`). The protocol itself does not change: no new route, no new command.

## 9. Keeping the Mac unaffected and the merges small

Other sessions edit `Engine.cpp`, `Remote.cpp`, `CMakeLists.txt`, `StageArt.cpp` and `AmpPage.cpp` on the Mac every day (three of them have uncommitted changes as this is written).

1. **New files over changed files.** Windows code goes to `Source/win/`. A shared file is touched only at a seam, and a seam is cut once.
2. **The seams are cut on the Mac** (S1 to S4), where `build-drums` and the Mac's tests say at once whether anything moved. The Windows session cannot run them.
3. **`devel` flows into `windows` constantly** (every session's start, every push). Conflicts are then met a few lines at a time, on the side that can afford to stop.
4. **`windows` flows into `devel` in small pieces, through a Mac build.** Recommended: the Windows session pushes `windows`; on the Mac a session fetches it, merges it into the working branch, builds `build-drums`, runs once the tests of each shared file the merge touched, and only then is it part of `devel`. A merge that touches nothing the Mac compiles (only `Source/win/`, the Windows half of `CMakeLists.txt`, docs) needs the build and no more. At least once per step W1 to W9, better every day or two that work was done. This differs in one respect from the owner's wording ("merges into `devel` often" by the Windows session itself): the merge is made where the Mac can be checked. If the owner prefers the Windows session to push `devel` directly, the `macos-latest` compile job of 7.2 becomes necessary rather than optional, and the Mac's sessions must fetch before they commit, which they have never had to do (owner's point 5).
5. **The installed app is not involved at all.** Nothing here calls for `./deploy.sh`. The next deploy the owner asks for will be the first that contains the seams; qa-tester's milestone round before a deploy covers them.
6. **`main`:** untouched until a release. At that release, the paths `CLAUDE.md` lists already hold the Windows files (`Source/win/`, `CMakeLists.txt`, `cmake/`); the README gains the Windows download and build lines; the Windows zip is attached to the GitHub Release beside the Mac's.

## 10. Risks

| Risk | What it would cost | What is done about it |
|---|---|---|
| The first Windows compile gives hundreds of errors in shared files | Many touched lines, conflicts with the Mac's sessions | Clang first (same front end as the Mac's); fixes that are right for both compilers go in as their own small commits, merged early |
| A seam changes the Mac's behaviour after all | The band's app | Seams cut on the Mac, each tested once there; nothing deployed without the owner; the milestone round before the next deploy |
| The amp costs much more on a PC | Fewer amps at once, or crackles | Measured in W3 before anything else is built on it; AVX2 as the lever, with its price (old processors) |
| A heap call or a denormal stall on the audio thread that the Mac never had | Dropouts in every player's headphones | 6.3: counted and reviewed before milestone 1 |
| The room pictures are slow or heavy through JUCE's Windows drawing | A sluggish Stage, or W6 doubling | Simple version first, measured; Windows' own decoder as the second try; the plain room keeps everything else moving meanwhile |
| A friend's PC has no interface, or one whose driver is poor | Delay, 44.1 kHz silence | Said honestly in the first-run words; owner's points 2 and 8 |
| The Firewall question dismissed | "The phone cannot find it", with no cause shown | The panel's line, the README's picture, later the installer's rule |
| A test copy on Windows opens the owner's real data | The owner's own band on that PC | The guard at `Main.cpp:590` put right in W2, before the first test copy; section 5 |
| Two machines pushing to one branch | A lost or tangled commit | Point 4 of section 9; no forced pushes anywhere |
| The interface's ASIO driver reports wrong latency | Takes out of time by a fixed amount | The cable test in W8; a correction per device only if it is needed |
| Licence left undecided | A release that Steinberg's or JUCE's terms do not cover | Owner's point 1, before W3 switches ASIO on |
| The owner's attention | W3, W4, W8 and every install wait on him at the desk | Steps ordered so that the long unattended ones (W1, W5, W6) lie between |

## 11. For the owner

1. **The licence.** Release Live Room under the AGPLv3 (way A, section 4), with a `LICENSE` file on `devel` and `main`? It settles JUCE and ASIO for both platforms at no cost. The other way is a signed agreement with Steinberg.
2. **Who the friends are, in equipment.** Do they have audio interfaces, and which? If some have only the PC's own sound, the Windows Audio path and the 48 kHz question weigh far more.
3. **The Windows desktop's interface.** Is the UMC1820 (or any interface with an ASIO driver) going to be plugged into it for W3? Without one, ASIO cannot be tried at all.
4. **Installs.** Yes or no to each of section 5's list as the session asks. The Build Tools are several GB.
5. **How `windows` reaches `devel`.** Through a Mac build (recommended, section 9 point 4), or pushed by the Windows session itself? And a standing yes for that session to push the `windows` branch only?
6. **The GitHub check** (7.2): yes or no. Free; a workflow file in the public repository.
7. **How old a PC must still work.** If AVX2 turns out to be needed for the amp, PCs older than about 2013 to 2015 are out.
8. **A PC at 44.1 kHz:** a message that says where to change it in Windows, or bring the amp's resampler forward?
9. **"This computer" for "this Mac"** in the sentences the Mac app and the phone page show too, or the word chosen by platform?
10. **The font:** Segoe UI on Windows, or Inter on both (the download already waiting on your yes in `docs/redesign-status.md`)?
11. **Zip now, installer later?** And signing only if it goes beyond friends?
12. **The two things of section 13** (the push command, the link on `main`): fix now, with the checkpoint?


**The owner's answers (2026-12-14).**
- **Licence (point 1):** the GitHub repository is **private** (the owner; checked with `gh`), so way A's premise ("the repository is public") does not hold. Until the owner decides otherwise, plan on **way B**: JUCE's free Starter licence (closed program, revenue under 20 000 dollars) and Steinberg's own ASIO licence, which needs the owner to sign Steinberg's free agreement before any build with ASIO is given to friends. The port starts now; nothing goes to friends until that is signed (or another way is chosen).
- **The desktop's interface (point 3):** a Focusrite Scarlett Solo (it has an ASIO driver), for W3.
- **How `windows` reaches `devel` (point 5):** through the Mac (recommended way). The Windows session has a standing yes to push the `windows` branch only.
- **The friends (point 2):** mostly have audio interfaces: ASIO first.
- `.claude/CLAUDE.md` now has the section "On the Windows desktop" (section 5 of this plan).
- **The font (point 10, 2026-12-15):** Segoe UI on Windows; the Mac keeps its own system font.
- **Network (2026-12-15):** test copies open nothing to the network (`447d671`, for both systems; `Tests/test_copy_offline.py`). The real app's phone support stays as it is until W4.
- **Progress on the desktop (2026-12-15).** W0 done (tools, `third_party`, the clone's line ends). W1 done: it compiles and links with clang-cl. W2 done: the data folder `%APPDATA%\LiveRoom`, the test-build guard (also against Windows' short names), `Tests/lr.py` on Windows, the no-device aids pass, Segoe UI, the menu bar in the window (Settings, Audio settings and Appearance at the foot of Edit, Credits at the foot of Help, File > Exit, shortcuts written the Windows way), the plain Stage seen, `Tests/menu_bar_shots.py`, `Tests/studio_text_fit.py` passes. **Handed to W7** from beginner-advocate's W2 review: every visible "this Mac", "the Mac", "Finder", "Cmd", "Option", "Return" (one helper for key words, "this computer", "File Explorer"); the device warning's Windows advice (the interface's own driver, ASIO, rather than "round trip" and "buffer"; the device name shortened so the ms always shows); Edit > Delete on the Delete key; the Export sheet's path showing its end; "Built into macOS" never shown on Windows.
- **AVX2 (point 7, 2026-12-15):** yes. Windows builds are made with AVX2 on `LiveRoomNam` and `Amp.cpp` together ("it has been the standard for 14 years"). Measured in W3 on a Ryzen 5 3600X: six A2 Full amps with cabs at 64 samples, 50 % of the block plain, 36 % with AVX2. A processor without AVX2 is told so in a sentence at start, not met with a crash. How it is built is 2.5.1 (architect, the same day): the switch goes on the whole program, those two included, and the sentence is shown by the program's entry point, before anything built with AVX2 has run.
- **Smart App Control (found in W0, 2026-12-15):** it was on in enforce mode on the desktop and refused every program built there, starting with JUCE's `juceaide`. The owner turned it off on that PC. A friend's PC with it on will refuse an unsigned Live Room outright ("Run anyway" is SmartScreen's, not this), which weighs on signing at milestone 2 (7.3). The Microsoft Store, which signs for free, is ruled out by the owner: a public listing would expose the rendered gear to brand and licence claims.
- **W3 at the desk (2026-12-16), the owner's Scarlett Solo through Focusrite USB ASIO, 48 kHz, picked by hand in Audio settings:** a guitar through Neural DSP's Archetype Nolly X (from the tests' own scan, `python Tests/lr.py scan-plugins`: Nolly X and Mantra, neither crashed) heard by the owner, "immediate", 0 late blocks in four minutes at 128. Six built-in amps (made-up A2 with a made-up cab, each on a tone, muted), 20 s at each size: 64 samples 42 % of the block, slowest 1082 of 1333 us; 128, 42 %, 2205 of 2667; 256, 41 %, 3158 of 5333; no late block, underrun or driver overrun at any. The driver's own latency in + out: 188 + 188 samples at 64, 300 + 396 at 128, 572 + 668 at 256. Pulled and put back: the device closed 6 s after the cable came out and was running again at 48 kHz / 128 about 6 s after it went back, with nothing done by hand. The off-and-on the owner saw while picking the device is the Audio settings window reopening it at each change; opened from its saved settings it stayed on. `lr.start(sound=True)` opens a copy unmuted, for a listening test with the owner's OK at that moment. Not checked: Windows Audio (WASAPI), the built-in amp heard with a real capture (none on this PC; only made-up sounds, muted), the plugin's own window (W10).
- **W4, the code part (2026-12-16, companion-sync; test copies only).** `Remote.cpp`'s two socket calls are Windows' own through `Platform.h` part (4): `platform::sendPatience` (SO_SNDTIMEO, 3000 ms as a DWORD) and `platform::noMoreToSend` (SD_SEND). Found and fixed on the way: a phone that resets in the middle of the page left its server thread spinning for sendAll's whole 15 s (ten of them held four cores), because Windows still calls a reset connection writable; `platform::sendWouldWait` now ends the reply at once on any error but a full buffer (Windows only; whether the Mac's `poll` does the same is not known: the Mac side may look at it). The address shown comes from `platform::phoneAddresses` (Windows' adapter list, virtual adapters and VPNs passed over by name). On the desktop: Wi-Fi 192.168.1.190 is shown; Radmin VPN 26.163.17.211 (it has a gateway too), the Wi-Fi Direct adapters, Bluetooth and the unplugged Ethernet are passed over. The Wi-Fi's network profile is **Public**. `Tests/remote_quiet_phone.py` passes; `Tests/test_copy_offline.py` passes. **Left for the owner, with a phone:** the real app's first start, the Firewall question, a phone on the Wi-Fi at `http://192.168.1.190:8750`.
- **W4 with the owner's phone (2026-12-16).** Live Room installed for the owner's own use, at his yes, by copying the Release folder (229 MB) to `C:\Users\mtrus\Live Room`; started there from the Terminal panel (so `%APPDATA%\LiveRoom` is the real folder, not this app's private copy), it listens on 0.0.0.0:8750 and shows `http://192.168.1.190:8750`. The owner's phone on the same Wi-Fi (a network Windows calls Public) opened the page, picked the player and moved its level; the desktop followed and the phone followed the desktop, with no delay he noticed (a read-only GET saw the mix at +1.0 dB). That copy is now "the real app" on this PC (section 5). Not recorded: whether the Firewall question appeared and which boxes were ticked (W7's line and the README picture still need it seen once, on a PC where it has not been answered).
- **W5 (2026-12-16, qa-tester; test copies and small programs only, no sound, no ASIO).** *Heap count:* 0 on Windows for every allowed kind (27 files, pieces of 64 and 1 to 64 from the first piece), through the app's own `--test-amp` (71 figures, 0), the Transposer (186,555 pieces), the Doubler (475 runs) and the bench; controls count 2 to 4 each; `ConvNet` counts 22 in its first piece. Method and limits: `docs/realtime-rules.md` 9.3. *Tests widened:* `amp_models`, `amp_band` (223 ok; the one native window picture it asks for is Mac-only and is said, not checked), `mix_doubler` (92), `phone_pedals` (35), `phone_pan` (94), `amp_engine` (433), `amp_heap`, `amp_transpose`, `amp_doubler`, `amp_bench --quick` pass. *Windows bars, set from runs:* `amp_transpose.py`'s worst piece under 100 us (40 on the Mac; the old bar failed in 5 of 6 full runs, a worst of 17 us at the median and 65 at most over 72 rows, the same with the thread raised, the 99.9th percentile and the average untouched: the odd piece of 15,000 meets Windows); `amp_doubler.py`'s "off" also met by an average under 30 ns (the plain copy it is held to moved from 6.7 to 18.8 ns between four runs, the off path from 15.3 to 20.0). *Address sanitizer:* one build in `build-drums/asan` with clang-cl's static runtime; nothing of Live Room's is reported; the toolchain cannot run past a C++ exception thrown from a catch block (a nine-line repro), so the amp's loading of junk files and the phone's bad JSON are not covered; `docs/realtime-rules.md` 9.5. Still not run on Windows: part 2 of `amp_cost.py` (by design), the screens' dumps (6.2 item 5), anything with Neural DSP or Superior Drummer. `stage_places.py`'s Stage screen checks (2 fail, with and without the sanitizer) are a Windows-words matter for W7, not looked at here.

## 12. The checkpoint before starting

The Windows session clones `devel` from GitHub. What is not pushed does not exist for it, and what is half-committed on the Mac will collide with it. As this plan was written (2026-12-14):

- **Three commits are on the Mac and not on GitHub** (`d1492c1`, `0219630`, `f82f813`).
- **About 460 changed and 170 new files are uncommitted**, growing while I looked (renders were being written): the two rooms' picture sets (`Assets/stage/catalogue`, `Assets/stage/equipment`, with the new `nam_*` cutouts and layers), the gear-room code for the built-in amp (`Source/AmpPage.cpp`, `GearRoom.cpp`, `GearSidebar.cpp`, `StageArt.cpp`, `StageArt.h`), `Tests/amp_page.py`, the art scripts (`art/`), design specs and mockups (`Design/`), and docs (`docs/amp-looks-plan.md`, `phone-plugin-controls-plan.md`, `glossary.md`, `protocol.md`, `competitive-research.md`, `redesign-status.md`). This plan's two files are among them.
- **So, with the owner's yes:** each session commits its own finished work (the builders' tests run once, as the rule says; pictures looked at); what is unfinished is either finished or left out on purpose and named; then one push. The Windows session starts from that commit, and `windows` is cut from it.
- **The push command.** `CLAUDE.md` says `git push origin redesign:devel`. But the work is on a local branch called `devel` (three commits ahead of `origin/devel`); the local `redesign` still stands at `origin/devel`. That command would push nothing new. Either `git push origin devel:devel`, or `redesign` is first brought up to `devel`. The owner or the session that set the branches up should say which is meant, and `CLAUDE.md` then says the same.
- Nothing is deployed for this. The installed app is not part of the checkpoint.

## 13. Found while planning (not acted on)

- **`main` on GitHub holds `third_party` as a symbolic link to a folder on the owner's Mac, by its full path** (`git ls-tree origin/main`: mode 120000). `.gitignore`'s `third_party/` matches only a folder, and in the checkout the release was made from it was a link, so it was committed. For anyone else the link points nowhere, the README's `git clone ... third_party/JUCE` then fails through it, and it shows a path on the owner's Mac. On Windows a link like that is checked out as a small text file. It should go at the next change to `main` (the owner's ask), and `.gitignore` should name `third_party` without the slash.
- **The repository has no licence file** (section 4).
- **The test-build guard is text with a slash** (`Main.cpp:590`), and `cmake/mirror_folder.cmake`'s guard likewise: right on a Mac, empty on Windows.
- **`CLAUDE.md`'s push line and the branches no longer match** (section 12).
- `PluginEmbedTrial` is still compiled into the Mac app though the thing it tried is built; its header describes its own removal.
- `Tests/lr.py` on the Mac relies on SIGTERM to let a copy save (already noted in `docs/redesign-status.md`: whether a quit saves first is not checked). The Windows way of stopping a copy will meet the same question.

## 14. Sources, and what was and was not checked

**Read in the tree:** `.claude/CLAUDE.md`; `docs/architecture.md` (sections 1 to 3, 4.2's head, 6, 8, 9, 10), `docs/realtime-rules.md` (sections 1, 2, 5 to 8), `docs/protocol.md` (sections 1 to 4, 8, 9), `docs/redesign-status.md` (in part), `docs/nam-plan.md` (by search only); `CMakeLists.txt`, `cmake/mirror_folder.cmake`, `deploy.sh` (by search); the Objective-C++ files' function lists and their callers; every system header included anywhere in `Source/`; searches of all of `Source/` for platform conditions, POSIX and Apple calls, fixed paths, fonts and Mac words; `Tests/lr.py` and searches of `Tests/`; in `third_party/JUCE` (9.0.5): `LICENSE.md`, `JUCE.spdx.json`, `CHANGE_LIST.md`, `BREAKING_CHANGES.md`, `modules/juce_audio_devices` (the device types, the ASIO file, the vendored SDK's `LICENSE.txt`), `docs/CMake API.md`, `README.md`; in `third_party/NeuralAmpModelerCore`: `CMakeLists.txt`, `tools/CMakeLists.txt`, `NAM/compiler.h`; git's branches, status, the tree of `main` and `origin/main`, tracked names and line ends.

**Read on the web, 2026-12-14:**
- Steinberg, ASIO SDK proprietary licensing FAQ: https://forums.steinberg.net/t/asio-sdk-proprietary-licensing-faq/1044024
- Steinberg's press release of 2025-10-15 on ASIO's open-source licence (through a search's summary, not opened): https://ocl-steinberg-live.steinberg.net/_storage/asset/808575/storage/master/Press%20Release%20-%202025-10-15%20-%20OBS%20Partnership-%20EN.pdf
- Libre Arts on the two relicensings: https://librearts.org/2025/11/steinberg-relicenses-vst3-and-asio/ (it says "GPLv3+"; JUCE's own record and the SDK's licence file say version 3, which is what this plan goes by)
- JUCE 9 End User Licence Agreement: https://juce.com/legal/juce-9-licence/
- Microsoft, code signing options for Windows app developers (updated 2026-11-10): https://learn.microsoft.com/en-us/windows/apps/package-and-deploy/code-signing-options
- Microsoft, `DnsServiceRegister` (through a search's summary): https://learn.microsoft.com/en-us/windows/win32/api/windns/nf-windns-dnsserviceregister
- GitHub, how Actions use is billed (through a search's summary): https://docs.github.com/en/billing/concepts/product-billing/github-actions

**Not checked:**
- Nothing was compiled for Windows. Every "should compile", every count of errors to come, and every effort figure is a guess.
- No Windows machine was seen. The UMC1820's Windows driver (version, channel names, buffer, how it shows to Windows Audio), the Firewall's behaviour on a "Public" network, whether a windowed program's printed lines reach a pipe, `taskkill` reaching a clean quit and save, Windows' own SQLite, the animation setting, `PrintWindow`: all from memory or not known, and marked so above.
- How JUCE 9's Direct2D drawing handles the rooms' large pictures; what Neural Amp Modeler costs on x86-64 with and without AVX2; whether its processing is free of heap calls with Microsoft's libraries.
- The whole text of the AGPLv3 and GPLv3 against this program: the reading in section 4 is a developer's, not a lawyer's. Steinberg's "ASIO usage guidelines" were not read. The JUCE licence page was read through a summarising fetch, not line by line.
- `Source/PluginScreen.cpp`, `PluginEditors.cpp`, `StagePanel.cpp`, `GearRoom.cpp`, `StageRoom.cpp`, `MainComponent.cpp` and the Studio's files were searched, not read through. That a room with no picture set is usable for a player with the built-in amp was not looked at; that `RemotePanel` copes with no QR code was read in two lines, not seen.
- `docs/architecture.md`, `docs/realtime-rules.md` and `docs/protocol.md` were read in the sections listed, not whole.
- The Mac app was not built, started or tested for this plan, and no test was run.
