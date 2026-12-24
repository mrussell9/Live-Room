# First-run walkthrough: plan

Architect, 2026-12-23. A plan only: nothing here is built. The owner (2026-12-23): "A big thing that I want is a walkthrough the first time the app is open." It serves the first goal in `.claude/CLAUDE.md`: a beginner can add the band, hear themselves, record a take and play it back without a lesson.

Read from the code at `d379645` (`devel`). Line numbers are of that commit and will drift; the function names are what to search for. What was **not** verified is said where it matters.

## 0. The short version

- **Shape: a guide strip docked in the main window, over the real screens.** It says one step at a time, takes the person to the control's own home (the same jumps the orange "to fix" line already makes), and ticks the step when the engine's state says it is done. It sets nothing itself, so every setting keeps its one home.
- **Steps are worked out from the band as it is**, the way `PlayerNeeds` works out warnings: no saved step number, so quitting half way, a phone adding a player, or reopening it on a finished band all come out right.
- **Nearly everything is backed today.** `docs/stage3-plan.md` cut the guide because there was no input meter and no test tone. The input meter before the plugin now exists (`Member::inputLevel`, 2026-12-17) and so does a meter per interface input (`Studio::inputLevel`). There is still no test tone; the click and the count-in do that job.
- **To build first (all small, none on the audio thread):** a "may Live Room hear the inputs" answer from macOS, a count of band takes, a light on each input socket of the Stage's Input window, the "done" flag's home. Optional, the owner's call: a plain interface list in Audio settings, and picking the one connected interface by itself on a first run.

## 1. What "first time" means

**Where it is kept.** `hints.xml` in the data folder (`MixerPanel::hintsFile`, `hintSeen`, `markHintSeen`, MixerPanel.cpp:1679): already "one-time lines shown on this computer, not the band's session". One new attribute, `firstRun` = `finished` | `skipped` | `notNeeded`. Not in `session.xml`: that is the band, and emptying or replacing a band must not bring the guide back. The two functions move out of `MixerPanel` into a shared place (`ui::hints`, same file, same format) so the window can read them.

**The rule, at launch, once the band is loaded (`Engine::load`) and the window exists:**

| `firstRun` | Band | What happens |
|---|---|---|
| absent | no members (`engine.members.isEmpty()`) and `Engine::unreadableSession` not set | The guide opens |
| absent | has members | Nothing shows; `notNeeded` is written. The band's Mac never sees the guide after the update |
| absent | empty because `session.xml` could not be read (`unreadableSession`) | Nothing shows, nothing written: that is a fault, not a first run |
| any value | any | Nothing shows |

**Finished or skipped.** "Skip setup" is on the strip at every step; it writes `skipped`, closes the strip and says once in the help line "Help > Set up the room... brings this back." The last step's "Done" writes `finished`. Neither ever opens it again by itself.

**Quitting half way** writes nothing, so the guide is there at the next launch, at the first step not yet done (the band was saved as usual). Recommended; owner's point 2.

**Help > Set up the room...** (new command `cmdSetUpRoom` in `MainComponent`'s Help menu, MainComponent.cpp:3237, which today holds only Hover help; `Design/02-direction.md` 1.2 already lists it). It opens the same strip on the Stage, whatever the flag says, and changes the flag only if it was absent. **With a band already there it walks that band**: every step is listed, the done ones ticked, and it starts at the first one not done. All done: it opens on the last line, "Everything is set up", and each step can still be clicked to be shown where it lives. Refused while a take is recorded ("Not while recording: press Stop first.").

**Test copies.** `Tests/lr.py`'s `own_band` and `fixture_band` write `hints.xml` with `firstRun="notNeeded"`, so no existing test meets the guide; the guide's own tests ask for a band without it (`first_run=True`).

## 2. Step by step: what is backed, what is not

"Done when" is read from the engine every time the strip is refreshed (4 times a second, message thread). Words for anything missing come from `needs::` and `Studio::notChosen`, never written a second time.

| Step | Its one home (where the guide takes the person) | Backed today by | Done when | Can honestly show | Missing |
|---|---|---|---|---|---|
| **1. Audio interface** | Audio settings (`MainComponent::showAudioSettings`, a stock JUCE `AudioDeviceSelectorComponent`; also the engine read-out in the shell) | First run opens the Mac's default device at 128 samples (Engine.cpp:918-929). `deviceManager.getCurrentAudioDevice()`: name, rate, buffer, latency; `Engine::inputChannelNames()`, `outputChoices()` (counts); `needs::isInterface (name)`; `Engine::deviceRunning()`, `deviceSummary()`; `watchDevice` reopens a lost one | A device is running and `needs::isInterface` says it is one | "UMC1820 · 18 inputs · 20 outputs · 48 kHz", judged like the shell's light; "Sound is going through MacBook Pro Speakers: that is not an audio interface" | (a) Whether macOS lets Live Room hear inputs: **no function**. Build `platform::microphoneAccess()` (2.1). (b) Audio settings is the stock JUCE panel, not beginner words: optional E1 (2.2). (c) A connected interface is not picked by itself: optional E2 (2.2) |
| **2. Add players** | The Stage's **+ Add player** tab (`StageTabs::AddPage`: six tiles, saved players) | `Engine::addPlayer`, `addSavedMember`; `StageTabs::added` opens the new tab on Input; the empty Band tab already says "No players yet" with Add player | `engine.playerCount() > 0`; the strip then offers "Add another player" and "That's everyone" | The players so far, by name and instrument | Nothing |
| **3. Each player's input** | The player's tab, **INPUT** block (`StageTabs::InputPage`: the socket strip, `Engine::setInput`, `setInputPair`; MIDI: `setMidiInput`, "Notes arriving", `setModuleSound`) | `Studio::notChosen (member)` (the one rule for "No input chosen", "Electronic kit not chosen"); `Member::inputLevel`, `inputClipped` (before the plugin, before any mute); `drumHits` for MIDI | `notChosen` is empty for each live instrument, and sound or notes have been seen coming in once (level above about -50 dB, or a note) | The big meter with AIM and CLIP on the chosen input; "Notes arriving" for a kit or keys | A light on **every** socket, so "play: the socket that lights is yours" works before one is chosen. The engine has it (`Studio::inputLevel (input)`, `inputClipped`, used only by the Studio's track input chooser, `TrackInput.cpp:639`); the Stage's strip does not draw it. Build U1 (section 6) |
| **3b. The instrument's sound** (inside step 3, not its own step) | The **AMP** block / Plugins (`Engine::choosePlugin`, `pluginChoices`; `needs::Why::plugin`, `loading`, `missing`) | As today | A guitar, bass or voice: nothing needed (it is heard **Direct**). Keys and a kit played over MIDI: a plugin loaded, or the kit heard as its module's own sound | "Looking for plugins..." while `Engine::isScanning()` (a first run scans by itself, Engine.cpp:980) | Nothing |
| **4. Each player's headphones (Hears through)** | The player's tab, ***NAME*'S OUTPUT** block (`OutputPage` / `HeadphonesPanel`: `Engine::setMixOutput`, `setMixLevelDb`) | `needs::ears()` (`fine`, `notChosen`, `noOutputs`) and its words; `Engine::sharersOf`; `Member::mixMeter`, `mixLimiterDb`; at most `maxMixes` = 8 personal mixes | `needs::ears (player) == fine` | Which outputs the device has and who is on each; "Shared with Sam's mix" | Nothing. See 4.3 for a device with one pair |
| **5. Hear yourself** | Nowhere new: the same tab; the chain is the picture | `Member::inputLevel` (coming in), `sendLevel` (after the plugin, after mute), `mixMeter` (leaving on the player's outputs), `muted`, `sendMuted`, `mixLevelDb`. Headphones alone can be checked first with the click: K then Space (`Engine::setClick`, `setPlaying`; each mix with `mixClick` on gets it, Engine.cpp:761) | The three meters have moved, **and the person presses "Yes, I hear it"**: the engine cannot know what reaches ears | Three lights, each a real reading: "Coming in · Through the amp · Going out on Outputs 3-4". On "Not yet": the causes the engine can see (Muted for everyone, Muted in this mix, Mix level at the bottom, outputs not connected, plugin missing) with their links, then the two it cannot see, in words (the headphone knob on the interface, which socket the headphones are in) | **No test tone.** `studio::TestSignal` and `Engine::playTestNote` are test-copy aids. Not proposed: it would be new audio-thread code, and the click does the job (owner's point 5) |
| **6. Record take** | **Record take** in the Stage's top bar (`RecordBandControl::press` -> `Studio::recordBand`; key R) | `Studio::recordTarget().leftOut`, `wouldRecordInBandTake`, `needs::sign`; refusals arrive as `Studio::message()` (Studio.cpp:3041: device not running, rate, `nothingToRecord()`, disk). The count-in is always heard | A band take has been recorded and stopped | "Recording take 1 · press Stop when you are done"; before it, who a take would leave out and why, in `notChosen`'s words | A way to ask "is there a take": add `int Studio::bandTakeCount() const` (reads the project's `BANDTAKE` children; message thread). Small |
| **7. Play it back** | **Play** in the top bar (`MainComponent::playButton`, Space, `Studio::play`); Stop has already put the playhead at the take's start | `Studio::isPlaying()`, `position()`; the Song strip's meter in each mix | It has played for two seconds after a take exists | "Take 1 is playing"; then "Your take is in the Studio tab" with a link (`showStudio`) | Nothing |
| **8. Phones (last, optional)** | Window > Room and phones (`MainComponent::showPhones`, `RemotePanel` with the QR code) | `StageTabs::phonesSeen` | A phone has connected, or "Not now" | The count of phones | Nothing. Control only; no protocol change |

### 2.1 Must be built before the guide (small)

| | What | Owner | Thread |
|---|---|---|---|
| B1 | `platform::microphoneAccess()` -> `allowed`, `refused`, `notAsked`, `unknown` (macOS: the system's answer for audio capture; Windows: `unknown` at first). **Not verified:** that the system asks at launch, when `deviceManager.initialise` opens inputs (CLAUDE.md's note about a prompt waiting on screen suggests so), and which framework call answers it; audio-engine to confirm | audio-engine | message |
| B2 | `Studio::bandTakeCount()` | studio-features | message |
| B3 | `ui::hints` (the two functions moved out of `MixerPanel`) and the `firstRun` rule of section 1 | ux-designer (code) | message |
| U1 | A level light on each socket of the Stage's input strip, from `Studio::inputLevel` (asking switches every input's meter on; it goes off two seconds after the last asking: existing behaviour, `docs/realtime-rules.md` 3.12) | ux-designer (code) | message; see section 5 |

### 2.2 Optional engine work (owner's points 3 and 4)

- **E1. A plain interface list at the top of Audio settings.** `Engine::listedDevices()` and `Engine::useDevice (name)`: that device for input and output, all channels, 48 kHz where offered, 128 samples, under `choosingDevice` so `watchDevice` takes it as the band's. Audio settings stays the one home; the stock panel stays below as "More". Without E1 the guide's step 1 opens today's panel and can only say which menu to use. This is also the Windows port's step W7 (`docs/windows-port-plan.md` 3.3): build it once for both.
- **E2. On a first run (no `audio.xml`), open the one connected interface instead of the Mac's default device**, when exactly one listed device passes `needs::isInterface`. Trade-off: one less step for a beginner, against a rule that guesses from a device's name; with two or none it does what it does today.

Both run on the message thread and open a device: no audio-thread code, but they touch `Engine`'s device handling, so the architect reviews them.

## 3. The shape: a docked guide strip, not a setup sheet

**Recommended: a strip docked in the main window** (`FirstRunGuide`, owned by `MainComponent`, laid out like the help line: it takes its own rectangle, it never floats).

- **One home.** A setup sheet would need its own input chooser, output list, meters and Add player: second homes for four settings, each to be kept in step with the Stage for ever. The strip has none: its buttons are "Show me" (`StageView::showTab`, `showPage`, `goToFix`, `showAddSheet`, `showAudioSettings`, `showPhones`), Back, Next, Skip setup. The earlier Add player sheet, which had its own input and Hears through, has already given way to the Add player tab.
- **It teaches where things live**, so the person can change them next week without the guide.
- **Most of it exists.** Add player already opens the new tab on Input with amber dots, and the help line's orange line already links to each fix. The guide is the order, the words and the ticks.
- **It cannot be an overlay.** A plugin's window is a native view above everything Live Room paints (`PluginPlace.h`, `PluginScreen.h`), so nothing can dim or draw over the AMP window. Pointing is done by the Stage itself: `StageTabs` draws a ring on the tab, chain block or button the current step names (a new `StageView::pointAt (target)`), each in its own paint.
- **No step is forced.** Next always works; a step not done stays listed as not done. This matches `Design/10-player-tabs.md` section 6.

**The parts.**
- `Source/FirstRun.h/.cpp`, `namespace firstrun`: no screen. `std::vector<Step> steps (Engine&)`, each `{ kind, playerId, memberId, state (done, toDo, blocked, notNeeded), title, line, target }`, built from the table of section 2. Like `needs::`: message thread only, changes nothing. This is what the tests read.
- `FirstRunGuide` (component): draws the current step, the count ("3 of 8"), the buttons; keeps only which step is shown and each player's "Yes, I hear it" (in memory).
- `StageView::pointAt`; `MainComponent`: the Help command, the launch rule, the layout.

Trade-off, said plainly: the strip costs height on every Stage screen while it is open (the Band cards are already tight at 1240 x 660), and a beginner sees the whole Stage at once rather than one question. The ux-designer sets its size and whether the Stage's own controls dim around the ringed one.

## 4. Edge cases

1. **No interface (the Mac's own speakers and microphone).** Step 1 says so in the shell's own words and offers "Carry on without one": everything works, with more delay. The risk is a howl: a voice on the Mac's microphone into the Mac's speakers. Before step 3 on such a device the strip says "Plug headphones into the Mac first." The engine cannot tell headphones from speakers except by the device's name; the words must not claim more.
2. **The macOS microphone question.** It appears at launch, before the guide can explain it (not verified, B1). The guide does not try to move it: step 1 reads B1. `refused`: "Live Room is not allowed to hear the inputs", where the switch is in System Settings, and a button that opens that page; the step stays not done. Nothing in a test copy can answer the question: only the owner can check this by hand.
3. **Fewer outputs than players.** The Output window already shows who shares what (`sharersOf`). The strip adds the arithmetic from `outputChoices()`: "This interface has 4 outputs. The speakers use 1-2, so one pair is left: two players can take one output each (same sound in both ears) or share the pair." **A device with one pair only** (the Mac, a small interface): everyone hears the Main mix on Outputs 1-2 and step 4 is `notNeeded` for all. Today each player would still show "No headphones chosen" in orange for ever: owner's point 6. A ninth player has no mix of their own (`maxMixes`): step 4 says so in today's words.
4. **A drummer.** Step 3 for a kit is "Played from" (`setMidiInput`) and "Notes arriving", then 3b: Superior Drummer 3 or another drum plugin from `pluginChoices (drums)`. It loads slowly: the step shows "Loading..." (`needs::Why::loading`) and waits. No drum plugin installed: "Kit module's own sound" on two inputs (`setModuleSound`), which is then an audio input with the meter. Nothing is said about how to set the kit's notes: Drum pads... stays where it is.
5. **Quitting half way.** Section 1: back at the next launch, at the first step not done. (A change made in the last few seconds before a forced stop can be lost: an existing limit, `docs/redesign-status.md`.)
6. **Record take refused.** The strip never words a refusal: step 6 is `blocked` while `recordTarget().leftOut` covers every live instrument, showing `notChosen`'s words with the link `goToFix` uses; after a press that fails it shows `Studio::message()` as the help line does. Some left out, not all: "A take now would leave out Mason's vocals (no input chosen)", with Fix and "Record without".
7. **The interface unplugged during the guide.** Step 1 goes back to not done ("... is not connected. Sound comes back by itself when it is connected", the existing words); later steps stay as they were.
8. **Phones.** Last, optional, one line. A phone that adds or changes a player during the guide needs nothing: the steps are read from the band.
9. **Windows.** Same guide. Step 1 carries 3.3's rule (an ASIO driver or the plain words about Windows Audio); the Firewall question is the owner's to answer and is only named.
10. **The guide open while a take records** (started from a phone): it shows step 6's recording line and its "Show me" buttons that would change the band are grey, as the Stage's are.

## 5. Threading

Nothing new runs on the audio thread. Everything above is on the message thread and reads values the message thread already owns (`Member::inputLevel`, `sendLevel`, `mixMeter`, smoothed by `Engine::updateMeters`; `Studio::inputLevel`, filled by `Studio::Impl::readInputMeters`).

One thing for the architect's real-time review, because it changes **how often existing audio-thread work runs**, not what it is: with U1, the Stage's Input window keeps every interface input metered while it is on screen (`StudioMix::setMeteredInputs` with all bits; one peak per channel per block). Today that happens only while the Studio's input chooser is open. To confirm before U1 lands: the cost with 18 inputs and a second device at 64 samples, and that metering stops two seconds after the window is left. E1 and E2 are device handling on the message thread: reviewed as engine changes, not as audio-thread ones.

## 6. Build steps and tests

| # | Step | Owner | Needs |
|---|---|---|---|
| G0 | Owner answers section 7 | owner | - |
| G1 | Design: `Design/11-first-run.md` and a mock-up: the strip, each step's words (from `docs/glossary.md`), the ring, the "Not yet" list, the one-pair and no-interface forms, the Windows form of step 1. Then review | ux-designer, then beginner-advocate | G0 |
| G2 | B1 `platform::microphoneAccess`; E1 and E2 if the owner says yes | audio-engine; architect reviews | G0 |
| G3 | B2 `Studio::bandTakeCount` | studio-features | - |
| G4 | B3 `ui::hints` and the launch rule; `firstrun::steps`; `do guide <open | close | next | back | skip | done | heard <player> | dump <file.json>>` in the test driver (`StudioTest.cpp`, as `do stagetab`) | ux-designer (code) | G2, G3 |
| G5 | `FirstRunGuide`, `StageView::pointAt` and the rings, U1 (socket lights), Help > Set up the room... | ux-designer (code); architect reviews U1 (section 5) | G1, G4 |
| G6 | Phones step: confirm `phonesSeen` counts a phone the moment it connects, and that nothing in `docs/protocol.md` changes | companion-sync | G5 |
| G7 | `Tests/lr.py` seeds `firstRun="notNeeded"`; the tests below; pictures looked at | qa-tester | G4 for the first, G5 for the rest |
| G8 | Final pass on a test copy's pictures | beginner-advocate | G7 |
| G9 | Docs: `docs/architecture.md` sections 8 and 9, `docs/glossary.md`, `Design/02-direction.md` 1.2 and section 5, `docs/redesign-status.md`; `docs/protocol.md` unchanged | architect | G5 |
| G10 | By hand, at the interface, with the owner: a fresh data folder is not possible on the band's Mac, so on the installed app only Help > Set up the room... with the real band; the microphone question and a true first run on another Mac or user account | owner | deploy, with the owner's yes |

### G10's notes: the microphone question (audio-engine, 2026-12-23, with G2)

What G2 built for it: `platform::microphoneAccess()` (`allowed`, `refused`, `notAsked`, `unknown`; `Source/Platform.h`, the Mac's body in `Source/mac/AudioDevicesMac.mm`) and `platform::openMicrophoneSettings()` (the spec's U2: opens System Settings at Privacy & Security > Microphone). Windows: stubs (`allowed`, and no page).

**Established, by reading the code and the builds:**
- Live Room never asks the question itself, and neither does JUCE: nothing in `Source/` or in JUCE's audio device code requests access. The Mac asks by itself, the first time a program starts an audio device that has inputs.
- For Live Room that moment is `deviceManager.initialise (256, 256, ...)` in `Engine`'s constructor. `Engine` is a member of `MainComponent`, which is built inside the main window's constructor before the window is shown. So **the question is asked at launch, before the window and the guide exist**, as the plan's 4.2 supposed. The guide cannot explain it first.
- The Mac can ask: both builds carry the sentence it shows (`NSMicrophoneUsageDescription`, from `MICROPHONE_PERMISSION_ENABLED` in `CMakeLists.txt`: "Live Room needs audio input so your guitar, bass and mics can be routed through your plugins."). Neither build uses the hardened runtime (`deploy.sh` signs without it), so no audio-input entitlement is needed.
- The answer `microphoneAccess` reads is the one the Mac's audio system goes by (the same Privacy switch). While it is not `allowed`, the device still opens and runs, and every input arrives as silence: `deviceRunning()` is true and no meter moves. Nothing else in the engine can tell that case apart, which is why step 1 reads B1.
- `Restricted` (a managed Mac or a child's account, where the switch cannot be changed) is reported as `refused`.

**Established, by trying in a test copy:**
- `microphoneAccess` answers without bringing the question up (`Tests/platform_seam.py`).
- **A test copy cannot stand in for the installed app here.** Started from this session, the test copy read `refused`, on the Mac where the installed app plays. The Mac answers for the program that started the copy (a terminal), or for the unsigned test build: which of the two was not established (the system log gave nothing to this account). Either way the word says nothing about Live Room as installed.
- So that the guide's tests are the same on every Mac, `platform::microphoneAccess()` says `allowed` in a test copy; a test sets `LIVEROOM_TEST_MICROPHONE=refused` (or `notAsked`, `unknown`, or `system` for the Mac's own word) to see the other forms. The installed app always gets the Mac's own answer.

**Not established: only the owner can, by hand (this is G10):**
1. That the question does appear at a true first launch, and whether the app stands still behind it until it is answered (`.claude/CLAUDE.md` says the real app "does not answer on 8750" while one waits, which suggests it does).
2. After **Allow** on the question: that the inputs carry sound at once, with no restart. Expected yes, not seen.
3. **Whether a restart is needed after the switch is turned on in System Settings** (the refused case, the spec's 4.1 sentence "Then quit Live Room and open it again."). Not tried: it needs a hand on System Settings. To check, in this order, watching an input meter: (a) turn the switch on and do nothing: does the meter move within a few seconds? (b) if not, make the device open again without quitting (Audio settings > More, change the buffer size and change it back); (c) if not, quit and open again. Also note whether macOS itself offers "Quit & Reopen" when the switch is turned. If (a): no extra sentence, nothing to build. If (b): the engine can open the device again by itself when `microphoneAccess` turns to `allowed` (a few lines in `Engine::watchDevice`, message thread, architect's review); not built, because it is not known to be needed. If (c): the spec's sentence stays.
4. `openMicrophoneSettings` was compiled and not run: it would have put System Settings on the owner's screen. To check: the button opens Privacy & Security > Microphone with Live Room in the list.
5. Until 3 is known the guide should keep the sentence "Then quit Live Room and open it again." in the refused form: it is true in every case, only sometimes more than is needed.

### G2 as built (audio-engine, 2026-12-23)

- **E1.** `Engine::listedDevices()` and `Engine::useDevice (name)`; Audio settings shows the list first and the full panel under **More** (`AudioSettingsPage` in `MainComponent.cpp`; `showAudioSettings (true)` opens it with More shown). A row is an audio interface, or the computer's own speakers and microphone (one row for the two devices the Mac lists). Nothing else is a row: a device that only plays or only listens, wireless headphones, a screen, and above all a meeting or streaming program's device, which a name cannot tell from an interface (this Mac lists four: NoMachine's and Steam's). What tells them apart is what the Mac says the device is joined by (`platform::audioDeviceKind`: built in, a cable, wireless, a screen, a program); where the Mac does not say, `needs::isInterface (name)` decides as before. `useDevice` asks for 48 kHz and 128 samples (the nearest the device offers), every channel, and is refused while a take is recorded or a song exported. If the device will not open, the one that played before is closed by then: the engine looks for it again by itself (about six seconds; while Audio settings is open, when it is closed).
- **E2.** A first run (no `audio.xml`) opens the only interface in that list; with none or several, and if it will not open, it does what it did before. It keeps the sample rate the device has (a just-connected UMC1820 asked to change rate once stood the app still: `watchDevice`'s note), then 128 samples as before. **Never in a test copy** (`LIVEROOM_DATA_DIR` set): it would open the interface the band plays through. So E2's own opening has been read, not run: G10's "true first run on another Mac or user account" is its first real run. The rule is tested on made-up lists (`Tests/first_device.py`, `--test-devices`).
- **Point 6.** `needs::ears` says `fine` for a player with no headphones chosen when the device that plays has one pair of outputs (or one output) and the Main mix plays from it (`needs::hearsMainMix`, `needs::onePairOnly`). With the Main mix off, or more outputs, it is `notChosen` as before. Not changed, for the ux-designer: the chain's OUTPUT block still reads **Off** in orange there (`StageTabs.cpp` `outputProblem`), and two hover sentences still say "No headphones chosen: ... hears nothing" (`StageTabs.cpp`, `MixerPanel.cpp` `words::mixOff`).
- **After the architect's review** (`docs/realtime-rules.md` 3.16; 2026-12-24). `useDevice` refuses a device listed for less than about six seconds ("... has only just been connected. Try again in a few seconds."; `Engine::DeviceAges`, told the list of names at launch and at every `watchDevice`; what is there at launch is settled), and its row is drawn dim, "Only just connected: ready in a few seconds" (`ListedDevice::ready`). A device that will not open: the one that played before is put back at once. What joins each device is read once for a list of names, not at every reading. The computer's own row, clicked while an interface plays, asks first ("Leave the audio interface?"). **For the guide's step 1:** `Engine::currentDeviceIsInterface()`, the `isInterface` of the row in use, not `needs::isInterface (name)` alone. On Windows (inside `#if JUCE_WINDOWS`, not compiled there): a first run never picks a device, and Audio settings opens with More shown and without the "No audio interface found" lines, until W7.
- **Windows.** Stubs only (`Source/win/PlatformWin.cpp`, written, not compiled there): access `allowed`, no settings page, device kind `unknown`. Under Windows Audio no device is listed for input and output by one name, so the plain list is empty there and a first run is unchanged: the plan's 3.3 remains W7's.

**Tests** (in `Tests/`, made-up bands through `Tests/lr.py`, a silent test copy, driven with `LIVEROOM_STUDIO_TEST` and `do guide ...`; pictures to `Design/build/first-run/`). Three files, each run once by its builder:

- `Tests/first_run_flag.py`: an empty band with no flag opens the guide (pictures at 1440 x 900 and 1240 x 660); Skip writes `skipped` and a second launch shows nothing; a band with players and no flag shows nothing and writes `notNeeded`; an unreadable `session.xml` shows nothing and writes nothing; `do guide open` on the made-up band (`fixture_band`) lists every step, done ones ticked, and opening, stepping through and closing it leaves `session.xml` byte for byte as it was (the proof it is not a second home).
- `Tests/first_run_walk.py`: from empty: add a guitar through the real Add player tab; the step moves to input; choose an input through the Stage; a made-up input signal (`studio signal`, silent) ticks "coming in"; Hears through chosen where the device has a second pair, else the one-pair form is checked; `heard`; R, Stop, Space; Done writes `finished`; relaunch shows nothing. Also: quit after the first player and launch again: the guide is at that player's input step.
- `Tests/first_run_blocked.py`: a band whose only instrument has no input: step 6 shows `notChosen`'s words, R leaves `Studio::message()` and no take, the step does not tick; the device dropped (`testLoseDevice`): step 1 goes back to not done.

Never in a test: choosing a device (`useDevice` could change the interface the band is playing through: tests only read the list), sound, the band's data folder. Not testable in a test copy, so by hand (G10): the microphone question, a real interface appearing in the list, Windows.

## 7. For the owner

**Answered, 2026-12-23:** the owner approved the design (`Design/11-first-run.md`, Revision A) with every recommended answer below: 1 strip, 2 comes back, 3 E1 yes, 4 E2 yes, 5 agreed, 6 yes, 7 "Set up the band...", 8 last and optional. Also: a new band gets one bar of count-in.

1. **Shape:** a guide strip over the real screens (recommended), or a separate setup sheet?
2. **Quit half way:** it comes back at the next launch (recommended), or quitting counts as skipped?
3. **Choosing the interface:** build the plain list into Audio settings first (E1, recommended; it is also the Windows port's W7), or open today's panel?
4. **First run picks the one connected interface by itself** (E2)? Recommended yes.
5. **"Hear yourself"** ends with the person pressing "Yes, I hear it", and headphones are checked with the click. No test tone is built. Agreed?
6. **A device with one pair of outputs:** everyone hears the Main mix. Should "No headphones chosen" stop being an orange warning there? Recommended yes (a change in `needs::ears`, outside the guide).
7. **The name:** Help > "Set up the room..." (as `Design/02` has it), or "Set up the band..." now that the Stage has no rooms?
8. **Phones:** a last, optional step (recommended), or left out of the guide?
