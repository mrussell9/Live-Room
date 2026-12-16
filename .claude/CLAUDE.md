# Live Room

A beginner-friendly, band-first DAW. A whole band plays through one computer: each instrument goes into the audio interface (currently a Behringer UMC1820), through Live Room (amp sims, Superior Drummer 3, mixing), and back out to each member's headphones. Each member has their own headphone mix; the Main Mix is what gets recorded for full-band takes. The Studio tab is a full DAW for per-track recording and editing. Companion phone apps send control only (mixes, instrument settings, record/stop, playback), never audio.

## Goals
- A beginner can add the band, hear themselves, record a take and play it back without a lesson.
- A professional finds what they expect from Pro Tools or Logic and is not slowed down.
- It looks and feels like professional audio software. Where the established DAWs agree, follow them; where Live Room is different (the band as the unit, the room, one-press band recording, every take kept wet, dry and as MIDI, a mix and a phone per player), protect and extend that.
- Read `docs/product-direction.md` before designing or building anything a person will see, and `docs/redesign-status.md` for what is being worked on now.

## Stack and commands
- macOS desktop app in C++20 with JUCE (in `third_party/JUCE`), built with CMake and Ninja. Sources in `Source/`; the Studio (DAW) is `Source/Studio/`.
- Member instruments host VST3 plugins; Studio track effects host VST3 and macOS Audio Units. No CLAP.
- The phone remote is a web page, `Assets/remote.html`, served by the desktop app over the room's Wi-Fi. `Companion/ios/` is a thin iOS wrapper around it.
- Test build: `cmake --build build-drums` (run `cmake -S . -B build-drums` first after adding a source file to `CMakeLists.txt`).
- Tests: `python3 Tests/<name>.py`, one at a time. Each starts and stops its own silent test copy through `Tests/lr.py`. Tests live in `Tests/` in the repo, never in a scratch folder.
- No test reads the band's data folder (`~/Library/Application Support/LiveRoom`): `Tests/lr.py` refuses any path under it, and `lr.fresh_band()` is refused (owner, 2026-12-14). Tests use made-up bands (`own_band`, `fixture_band` with `NO_PLUGINS`); tests that need real plugins skip unless `python3 Tests/lr.py scan-plugins` has filled the tests' own plugin cache.
- How much to test (owner, 2026-12-13): a builder runs only the tests for what it changed, once, plus any test it adds. A reviewer reads the change and the builder's figures and reruns nothing unless a result looks wrong. Run a test several times only to set its pass mark or chase a flaky result. The full set (every test of the area, thread sanitizer, hold, heap) runs once, by qa-tester, at milestones: before a deploy, before updating `main` for a release, and after an audio-thread change lands.
- Screenshots of a test copy: set `LIVEROOM_STUDIO_TEST=<folder>` and drive `Source/Studio/StudioTest.cpp` (see `docs/architecture.md`).
- Installed app: `./deploy.sh` builds `build/`, installs the signed `dist/Live Room.app` and starts it on port 8750 with data in `~/Library/Application Support/LiveRoom`.

## Rules that protect the band's working app
The band rehearses with the installed app. These are not negotiable.
- Run `./deploy.sh` only when the owner has said yes to restarting, each time. Never touch `dist/` any other way.
- Never send anything but a read-only GET to port 8750.
- Never `pkill -f "MacOS/Live Room"` (it kills the real app too). Stop a test copy by its PID or through `Tests/lr.py`.
- Never `open` a Live Room app bundle by name.
- Experiment only in a test copy built in `build-drums`, with its own data folder. Never run two test copies at once.
- Test copies share the band's audio interface. Tests that make sound need the owner's OK while they may be playing; the helpers mute a test copy's output by default.
- After any run, check that only `dist/Live Room.app` is running: `ps -axo pid,command | grep "MacOS/Live Room" | grep -v grep`.
- If the real app starts but does not answer on 8750, suspect a macOS microphone prompt waiting on screen; only the owner can answer it.

## Working rules
- Other sessions edit this repo. Run `git status` before committing and commit only your own files.
- Commit with `git -c user.name="Live Room" -c user.email="liveroom@localhost" commit`. Push only when the owner asks: `git push origin devel` (SSH).
- Branches (owner, 2026-12-14): all work lives on `devel` (the local branch `devel`, tracking `origin/devel`; the old local `redesign` branch is stale, do not use it). `main` holds only what is needed to build and run Live Room, as its own history: `Source`, `CMakeLists.txt`, `cmake`, `Companion`, `Assets` without `Assets/models` and `Assets/room`, `docs/images`, `.gitignore`, and a README for people downloading it. Never merge `devel` into `main`. `main` changes only at a release the owner asks for: one new commit carrying those paths from `devel`, built from scratch before it is pushed, tagged, and the built app attached to a GitHub Release. The old `main` is kept as the tag `main-before-devel`.
- Visible text uses the words in `docs/glossary.md` ("player", "Record take", "song"); code identifiers keep their old names (`Member`, `Project`).
- Do not draw a control the engine cannot back. Build the engine part first or leave it out.
- Report what was checked and what was not. A screenshot you did not look at is not a check.
- Out of scope, do not propose: control from outside the room's Wi-Fi, player accounts, more than one band on one computer or one band over several rehearsal spaces (the Big/Small/Solo room picker is in scope), automatic tone setting.

## Team and routing
Delegate work to these agents in `.claude/agents/`:

| Agent | Send it |
|---|---|
| architect | Anything spanning several areas; threading, mix model, data model, project format, control protocol; real-time safety reviews of engine and plugin code |
| audio-engine | Monitoring latency, audio devices, buffer sizes, mix buses, Main Mix, recording, transport, clicks/dropouts |
| plugin-host | VST3/AU/CLAP hosting, Neural DSP, Superior Drummer 3, plugin state, plugin parameters for phones, plugin latency |
| companion-sync | Desktop-phone discovery, pairing, protocol, state sync, permissions, reconnects |
| studio-features | Studio tab: arrange, editing, comping, mixing, automation, undo/redo, export |
| ux-designer | Layouts, flows, setup experience, design system, labels, desktop UI components |
| mobile-app | Companion app screens and client code |
| beginner-advocate | Review of any user-facing design or feature (read-only) |
| qa-tester | Tests, regression tests, simulated band sessions, latency/CPU benchmarks |

- Do not override these agents' models when delegating.
- For a feature that spans areas: architect plans it -> ux-designer designs it -> beginner-advocate reviews -> owning agents build -> qa-tester tests -> beginner-advocate does a final pass.
- Have architect review real-time changes from audio-engine and plugin-host.

## Shared docs
Read these before working in their areas:
- `docs/architecture.md`: system design and the mix model
- `docs/protocol.md`: desktop-phone control protocol and who can change what
- `docs/realtime-rules.md`: rules for code that runs on the audio thread
- `docs/glossary.md`: the plain-language terms the app uses
- `docs/product-direction.md`: goals, what the research found, what we borrow from other DAWs and what sets Live Room apart
- `docs/redesign-status.md`: the redesign's branches, what is built, decisions made and open, what is next
- `Design/02-direction.md` and the spec for the part you are touching (`Design/03-stage.md`, `04-mixer-and-phone.md`, `05-studio.md`, `06-studio-lower.md`), with its mockup in `Design/mockups/`: binding for all interface work

## On the Windows desktop
These rules apply only to a session running on the owner's Windows desktop (from docs/windows-port-plan.md section 5; added 2026-12-14 at the owner's go-ahead to start the port). The Mac rules above stay as they are; where they speak of `deploy.sh`, `dist/`, `pkill` and `~/Library`, these are their Windows forms.
- Standing yes (owner, 2026-12-14): push the `windows` branch only (`git push origin windows`). The Mac merges it into `devel` after building it and checking the Mac is unaffected. Never push `devel` or `main`.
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

