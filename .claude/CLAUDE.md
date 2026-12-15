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
- Out of scope, do not propose: control from outside the room's Wi-Fi, player accounts, more than one room, automatic tone setting.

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
