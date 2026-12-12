# Real-time rules

Rules for any code that runs on the audio thread, taken from what the code already does and from standard practice. Written 2026-12-07 against `Source/Engine.*`, `Source/SecondInput.h` and `Source/Studio/Timeline.*`, `Studio.cpp`; section 3 brought up to date 2026-12-08 for pan, mute in a mix and the new meters (commit `c391ae0`, reviewed: section 3.1). A band plays live through this app: a dropout is heard by everyone in their headphones, so these rules come before convenience.

## 1. What runs on the audio thread

Everything called from `studio::Timeline::audioDeviceIOCallbackWithContext` (`Timeline.cpp`):

- `Timeline::makeBlocks`, `takeCommands`, `apply`
- the `AudioProcessorPlayer` and the whole `AudioProcessorGraph`, so every node's `processBlock`: `studio::MemberFeed`, each member's hosted plugin, `GainProcessor`, `OutputTap`, `studio::StudioMix` (and the Studio track effect plugins it calls), `MasterProcessor`, `SecondInputNode` (calls `SecondInput::read`)
- Neural Amp Modeler, built in (`amp::Processor::processBlock` in `Amp.cpp`, a member's plugin like any other, but ours to keep to these rules): `Impl::takeArrivals`, `Impl::piece`, `Model::process` (which calls NeuralAmpModelerCore's `nam::DSP::process`: measured, no heap call), `juce::dsp::Convolution::process` and `loadImpulseResponse` (the buffer moved in; measured, no heap call). Not on the audio thread: reading, building, sizing and freeing a model or a cab's response, all on the "Live Room amp loader" thread (`amp::Loader`), and JUCE's own convolution thread. `docs/nam-plan.md` section 5a has the design and what was measured; the architect's review is owed
- `Transport::getPosition` (plugins call it as their play head)
- `CaptureSink::push`, `MidiSink::push`, `Source::fetch`, `renderClips`, `RecorderTap::write`

Also real-time, on other threads: the second device's callback (`SecondInput`'s `AudioIODeviceCallback`), and the MIDI input callbacks (`DrumHits::add`, `HatTrace::add`, `MidiLog`, `MidiRouter::from`), which should be quick but are not the audio thread. During export the same graph code runs on the "Live Room studio export" thread through `Timeline::renderOffline`; the rules still apply because the code is shared.

## 2. The rules

In anything listed in section 1:

1. **No allocation or freeing.** No `new`/`delete`, no growing `std::vector`/`Array`/`String`/`AudioBuffer`/`MidiBuffer`, no `std::function` that allocates, no `shared_ptr` whose last reference could drop here. Size buffers in `prepareToPlay` (see `StudioMix::prepareToPlay`: `jmax (8192, blockSize)`; `MemberFeed::prepareToPlay`: `outgoing.ensureSize (16384)`).
2. **No blocking locks.** No `CriticalSection`/`std::mutex` that another thread can hold for long. A try-lock that skips the work when it fails is acceptable (`StudioMix::renderTrack`: `ScopedTryLock` on `plugin.getCallbackLock()`; `RecorderTap::write`: `SpinLock::ScopedTryLockType`).
3. **No file, network, or console I/O.** No `File`, no reading WAVs, no logging with `std::cerr`/`DBG` in the block. Disk work belongs to the loader, recorder and export threads.
4. **No message-thread calls.** No `MessageManager::callAsync`, `sendChangeMessage`, `triggerAsyncUpdate`, `Component` calls, `ValueTree` access, or `Engine`/`Member`/`Project` access. The audio thread reads only `Timeline::now.snapshot` and atomics.
5. **No waiting.** No `sleep`, no `wait`, no spinning on another thread.
6. **Bounded work.** Loops are bounded by the block size or fixed tables (`maxSlots`, `maxMixes`, `OutputTap::mostPairs`, `StudioMix::mostBuses`, 16 MIDI channels x 128 notes).
7. **Never pass bad numbers to the speakers.** Non-finite samples become silence and everything goes through a limiter at `MasterProcessor::ceiling` (main mix and each monitor mix, `MasterProcessor::processBlock`). Keep both.
8. **Smooth every change you can hear.** Gains ramp across the block (a `SmoothedValue` for each side in `GainProcessor`, `addFromWithRamp` for each side of a send, `mixGainNow` for mix levels, `Timeline` fades of `jumpFadeSeconds` on stop/jump, `gate` on armed tracks). A pan is never applied on the audio thread as a pan: the message thread turns it into a gain for each side (`panSides` in `Source/PanLaw.h`) and the audio thread ramps those like any level. A mute is a gain of 0 reached by the same ramp, never a branch that cuts the signal.

## 3. How data crosses threads today

| Mechanism | Example | Direction |
|---|---|---|
| Plain atomics for single values | `GainProcessor::gainL`, `gainR` (the Main mix volume with its pan worked in, one per side), `muted`, `trimL/R`; `MasterProcessor::sendTargets` (`[mix][slot][side]`: a send's level with that mix's pan and mute worked in), `mixGains`, `mixActive`, `mixClick`, `mixMono`, `mainMono`; all of `Transport`; `TrackState::mainGainL`, `mainGainR`, `latency`; `Timeline::graphLatency`, `bandPass` | message -> audio |
| Peak meters read with `exchange(0)`, limiter read-outs with `exchange(1)` | `GainProcessor::readPeak` (after the Main mix volume and pan), `readSendPeak` (`sendPeak`: the send copy, before them); `MasterProcessor::readPeak/readMixPeak`, `readReduction`, `readMixReduction` (`mixReductions`, one per mix); `TrackState::peak`; `OutputTap::loudest` | audio -> message (`Engine::updateMeters`, 30 Hz, the only reader) |
| Atomic pointer to a sink, `memory_order_acquire` on load | `GainProcessor::wetSink`, `stemSink`; `MemberFeed::drySink`, `midiSink`; `OutputTap::sinks[]`; `MasterProcessor::mixSink`, `monitorSink` (a test copy's ear in one player's mix, with `monitorSinkMix` stored before it); `TrackState::stem` | message attaches, audio pushes |
| Lock-free SPSC queue (`AbstractFifo` over preallocated storage) | `CaptureSink` (audio pushes, recorder/export thread pulls); `MidiSink`; `Timeline::commandFifo` (64 `Command`s) | both ways |
| Immutable snapshot swapped by pointer | `Timeline::setSnapshot`: builds `Snapshot` on the message thread, stores the raw pointer in `liveSnapshot` (release), keeps the `shared_ptr` in `heldSnapshot`, `retire`s the old one | message -> audio |
| Immutable tables swapped the same way | `MemberFeed::setVelocityTable`, `setHatPedalTable`, `setTestNotes` (atomic raw pointer + held `shared_ptr` + `retire`) | message -> audio |
| Chunked file data with atomic chunk pointers | `Source::table` (loader stores with release, `fetch` loads with acquire); unloaded chunks are `retire`d | loader -> audio |
| Three slots: an atomic `incoming`, the audio thread's own pointer, an atomic `outgoing` | `amp::Slot<Model>` and `amp::Slot<CabResponse>` (`Amp.cpp`, in an `Exchange` shared by the amp and the loader's jobs): the loader `exchange`s a finished one into `incoming` (deleting one nobody took); the audio thread takes it at the start of a block only when `outgoing` is empty, and stores what it stops using in `outgoing`; the loader empties `outgoing` (every 20 ms for 4 s after a request, then every second) and frees it. A request overtaken by a later one is dropped under a mutex that only the loader and the message thread take. Kept apart from `Timeline::retire`: the amp also runs with no timeline (the offline check) | loader -> audio -> loader frees |
| Deferred free (`retire` + `collect`) | `Timeline::retire` stamps an object with `blockCount`; `collect` (loader thread, every 20 ms) frees it once `passed(stamp)`: no block that could have seen it is still running | any -> loader frees |
| Block counter | `Timeline::blockCount`: incremented at start (odd) and end (even) of each device block and each offline block | audio -> others |
| Wait for the audio thread | `Timeline::waitForAudioThread`: sleeps 1 ms steps until the block running at the call has finished, at most 2 s | message thread only |
| Lock-free packed ring | `DrumHits::add` (MIDI thread, one `uint64` per hit, no lock), `DrumHits::since` (any thread) | MIDI -> any |
| Drift-corrected ring | `SecondInput`: device thread writes and publishes `written` (release); main audio thread reads with its own `readPos` | second device -> audio |
| Packed atomic request | `MemberFeed::audition` stores note/velocity in one `uint32`; `processBlock` `exchange(0)`s it | message -> audio |

### 3.1 What is accepted about these, and why (review of `c391ae0`, 2026-12-08)

- **Values that belong together but are separate atomics** (`gainL`/`gainR`, the two sides of a `sendTargets` entry, `mainGainL`/`mainGainR`, like `trimL`/`trimR` and the four values of `setMix` before them). The audio thread can read a new left with an old right for one block. Both are ramped and the next block brings the other, so the worst case is one block of a pan that is part way there. Accepted. Do not add a lock, a sequence counter or a packed 64-bit value for it: nothing audible is gained and the code gets harder to check. This is only acceptable because every such value is ramped; a pair that must switch on the same sample (a routing change, a mono fold together with its gains) may not be done this way.
- **Meters: load, compare, store on the audio thread; `exchange` on the message thread** (`peak`, `sendPeak`, `mixPeaks`, `mixReductions`, `reduction`). Not atomic as a whole: if the read lands between the audio thread's load and its store, one block's peak can be lost or shown one tick late. Accepted for a meter. Never use this pattern for anything that is not a display value, and keep one reader per value (`Engine::updateMeters`): a second reader would steal peaks from the first.
- **Storing a value the audio thread already has** (`Engine::updateMixer` stores all `sendTargets` and every member's `gainL`/`gainR` on each call, so on every send-fader move) is harmless: the ramps start only when a target actually changes. The cost is on the message thread (at most 8 mixes x 24 slots and 23 members of arithmetic per call) and has not been a problem; if it ever shows up, store only what changed rather than adding state to the audio thread.
- **A test-only tap in the shipping path** (`MasterProcessor::monitorSink`). Allowed under these conditions, all of which it meets: it is an atomic sink pointer following section 4; in the installed app it is always null and costs one load per block; the only code that sets it is reachable only in a test copy (`Studio::Impl::command` "capture", reached only through the phone server's `studio` action, which `Remote.cpp` refuses unless `LIVEROOM_DATA_DIR` is set); its node is never removed while it is set (the master node lives until `Engine::~Engine`, which destroys the Studio, and with it the capture, first). The reason to allow it rather than compile it out: the tests then measure the binary the band runs. No other test-only work may be added to a `processBlock`.

### 3.2 Places in the room (review of `e25343d`, 2026-12-08)

No code in section 1 changed and nothing new crosses to the audio thread. `Member::station`, `Source/StagePlaces.*` and `Engine::seatEveryone` are message-thread only and must stay so: where a player stands is a picture and no `processBlock` may ever read it. `Engine::touch()` now seats the band first (a few short lists on the message thread, before the `updateMixer` it always did); `Engine::setStation` deliberately skips `touch()`, so a move stores nothing the audio thread reads. Details: `docs/architecture.md` 4.1.

Commands to the timeline: `Timeline::go` puts a `Start` on `waitingStarts` (under `startLock`, never touched by the audio thread); the loader thread loads the audio at the new position (`ensureLoaded`) and then `send`s it into `commandFifo` (`commandLock` is only between sending threads). `Timeline::stop` sends a `halt` directly. The audio thread drains the FIFO in `takeCommands` at the start of each device block.

### 3.3 The live room (planned 2026-12-09; `docs/stage-photoreal-plan.md` section 9; phase L0, the prototype, built behind a switch in test copies only)

**Superseded on 2026-12-10.** The owner stopped the live room; the Stage's room is a still picture drawn by `stage::Art` (`docs/stage-photoreal-plan.md` section 10). The rules below are kept as the record until the engine's code is removed (plan 10.7) and bind nothing new. The still room adds no rule: its one low-priority thread decodes pictures and builds a composite, reads no `Engine`, `Member` or plugin state, and nothing in `processBlock` reads what it holds. Still to be measured before it is called safe: late blocks with six plugins loaded while composites are built (plan 10.6, step 5).

The Stage is to be drawn by a real-time 3D engine. Rules it must keep, to be checked when it is reviewed:

- **Nothing in section 1 changes.** No `processBlock` reads anything the engine holds, and the engine's threads read no `Engine`, `Member` or plugin state. The message thread hands the render thread a plain description of the scene; the latest wins.
- **One render thread, never real-time priority and never in the audio workgroup.** The engine's own worker threads are limited so that a frame cannot occupy every performance core.
- **The engine draws only when something changes** (the band, a view, a lamp, a knob, the pointer's outline, a camera move of under a second). Never continuously: on a fanless Mac, steady GPU work is heat, and heat is lost headroom for the plugins. At rest the count of frames drawn must not advance.
- **Plugin parameters for the pedal close-up are read and set on the message thread only**, as `Engine::followPluginAmps` reads them: `getValue()`/`getText()` to read, `setValueNotifyingHost` inside a gesture to write (the phone's `param` command already does this). **No `AudioProcessorParameter::Listener`:** a hosted plugin may call it on the audio thread. Poll instead.
- **Audio first:** if `Timeline::lateBlocks` rises during a camera move, the move ends as a cut and the Stage draws more cheaply for the rest of the session. While a take is recorded, moves are drawn at the cheaper tier.
- **While any player is in the band, a camera move is drawn at tier 1, and the full tier only for the still it ends on** (added 2026-12-10; `Live::setMovesCheaply`, set by `StageLiveView` on the message thread from `engine.members`). Reason: with six amp plugins running, moves held at the full tier made the slowest audio block up to half as long again (10,422 against 6,751 us), without a late block. The still's extras fade in over 18 frames. Whether those 18 frames leave the slowest block alone is not yet measured (plan 9.3).
- **The full tier is not shown to be safe while players' sound is running.** With it held for the stills, the six-plugin test had 21 late blocks in three minutes of moving and none at rest (2026-12-10, on a Mac that was not idle; plan 9.11). The cause was not found. Until it is, a view shown while players' sound is running stays at tier 1.
- **The camera's path and lens are plain arithmetic** (`Source/StageLivePath.h`: no engine, no locks, no allocation beyond small lists made when a move starts), called on the render thread. It reads nothing of the audio engine.
- **The test:** `Tests/stage_live_audio.py` (plan 9.3, item 5): no more late blocks, underruns or dropped samples with a camera move every 2 s for ten minutes than with the camera still; `slowestBlockMicros` within 20%.

## 4. Attaching and detaching sinks safely

The pattern used everywhere (`Studio::Impl::record`, `detachTaps`, `bandChanging`, `exportMix`/`finishExport`, `command` "capture" and `releaseTestCapture` for `mixSink` and `monitorSink`):

1. Create the sink fully on the message thread (`std::make_unique<CaptureSink> (channels, frames)`: all memory allocated here). Set `skip`, `remaining`, `gate` before publishing.
2. Publish with `atomicPointer.store (sink)`. The audio thread starts pushing at its next block.
3. To stop: `atomicPointer.store (nullptr)` on every place it was stored.
4. Call `timeline.waitForAudioThread()` before reading out the last samples or deleting the sink. `detachTaps` does exactly this; `finishRecording` calls it before `Recording::finish`.
5. Only then drain (`CaptureSink::pull`), write owed silence (`takeOwed`), and destroy.

`CaptureSink::push` never blocks: when the queue is full it counts `dropped`, keeps a `debt` and writes that much silence later, so the file keeps its length and timing. The recorder thread must keep up (it wakes every 20 ms; the queue holds 10 s).

`CaptureSink::gate` points at `Timeline::now.capturing` (a plain `bool` written by the audio thread itself before each graph block), so the taps take exactly the samples of the recorded stretch.

Before a node goes away: `Engine::onBandChanging(memberId)` is called by `removeMember`, `clearPlugin` and device changes; `Studio::Impl::bandChanging` nulls that member's sink pointers (and ends a recording that involves them) before `graph.removeNode`. Any new tap on a member's node must be cleared there too.

Graph topology changes (`addNode`, `removeNode`, `addConnection` in `Engine::rewire`, `updateMixer`) happen on the message thread and rely on JUCE's `AudioProcessorGraph` to rebuild and swap its render sequence safely; Live Room adds nothing around them.

## 5. Plugin latency

- **Live graph**: JUCE's `AudioProcessorGraph` compensates plugin latency across paths and reports the total as `getLatencySamples()`. Consequence (per JUCE graph behaviour, not measured here): one member's high-latency plugin can delay everyone's live sound.
- `Studio::Impl::timerCallback` copies `engine.audioGraph().getLatencySamples()` into `Timeline::graphLatency` every 50 ms (not during export), and `record`/`exportMix` set it fresh. The audio thread never asks the graph.
- `Timeline::makeBlocks` writes it to `Transport::clickDelay`; `MasterProcessor` delays the click through `clickLine` (32768 samples, power of two mask) so the click lines up with the delayed timeline.
- **Track effects**: `Studio::Impl::effectLatencyOf` sums `getLatencySamples()` of the track's enabled effects, its output bus's and the master bus's; stored in `TrackState::latency`; `StudioMix::renderTrack` reads clips that many samples ahead. Refreshed every 50 ms because plugins can change their latency.
- **Recording**: each `Take::shift` = graph latency + output latency + one device buffer (+ input latency for anything that came through an input, + the member's plugin latency for wet). The file is longer at the front by `shift` and the clip's `offset` skips it. The taps run on for `captureTail = longestShift` after stop.
- **Export**: each output `CaptureSink::skip` = the latency of its path (graph latency for the mix, the plugin's for a member stem).
- When adding a processing stage, report its latency honestly through `getLatencySamples()`/`setLatencySamples()`; never hide a delay.

## 6. Known exceptions in the current code (review these, do not copy them)

- `MasterProcessor::processBlock` calls `sends.setSize` and `clickSignal.assign` when a block is larger than prepared: allocation on the audio thread (commented "rare").
- `MemberFeed::shapeVelocities`, `endNotes` and the audition path call `MidiBuffer::addEvent`. `outgoing` is reserved at 16384 bytes; the graph's own `midi` buffer capacity is set by JUCE. Whether these can ever reallocate under the worst case (all 16 channels x 128 notes sounding) is not verified.
- `MemberFeed::processBlock` calls `MidiMessageCollector::removeNextBlockOfMessages`, and `AudioProcessorPlayer`'s callback uses JUCE's own locks: short locks shared with the MIDI thread, inherited from JUCE (not verified for the bundled JUCE version).
- `RecorderTap::write` uses a try-lock and `AudioFormatWriter::ThreadedWriter::write`, which drops samples if its FIFO is full.
- `Timeline::audioDeviceIOCallbackWithContext` skips the graph (silence) if the device has more than 256 input or output channels (`inputPointers`/`outputPointers` sized once in the constructor).
- `HatTrace::add` and `MidiLog` take a `CriticalSection` and grow containers on the MIDI thread (not the audio thread).
- `Timeline::Stopwatch` and block timing call `Time::getHighResolutionTicks()`: cheap, allowed.

## 7. What to review when touching Engine.cpp or Timeline.cpp

- Any new state read in `processBlock`: is it an atomic, part of the immutable `Snapshot`, or owned only by the audio thread? Never a `Member` field read directly.
- Any new buffer: sized in `prepareToPlay`, with a guard for larger blocks that does not allocate (return silence or skip like `StudioMix::processBlock` does when `n > scratch.getNumSamples()`).
- Any new pointer handed to the audio thread: published atomically, cleared before the owner is destroyed, followed by `waitForAudioThread()` or `retire()` before freeing.
- Any new object swapped in: built on the message thread, published by atomic pointer, old one `retire`d, never deleted directly.
- Any plugin call from Studio code on the audio thread: only `processBlock`, under a try-lock on its callback lock, skipped if suspended or not prepared for this block size.
- Graph changes: call `onBandChanging` before removing a node a sink might be attached to; call `rewire` after changing a member's plugin or inputs.
- Splitting blocks: anything that must happen at an exact sample goes through `Timeline::makeBlocks`, so each graph block is continuous.
- Device changes: `Engine::changeListenerCallback` ends recordings and rewires; `Studio::Impl::readyEffectsFor` takes effects out of the snapshot, `waitForAudioThread`, re-prepares, and puts them back. Follow the same order for anything else that must be re-prepared.
- Gains and mixes: keep the order in `MasterProcessor::processBlock` (sends copied first, master gain, click, NaN guard, limiter, taps, mono fold, then monitor mixes each with their own limiter) and in `GainProcessor::processBlock` (`wetSink`, track trim, the send copy and its peak, then the Main mix volume and pan, its peak, `tap`, `stemSink`: `docs/architecture.md` section 2). The `wetSink` tap and the send copy must stay before the volume and pan: takes are recorded without them, and a player's mix must not follow the Main mix.
- Pan: add no pan arithmetic to a `processBlock` for the live mixes. Change `panSides` or the message-thread helpers (`Engine::mainSides`, `sendSides`) instead; at the centre both sides must stay exactly the level's own gain (`--test-mix` checks it bit for bit). In the mix loop of `MasterProcessor::processBlock`, the skip test must look at both sides, old and new, and an inactive mix must zero all `maxSlots * 2` of its `sendNow`.
- Test with a test copy: `Timeline::lateBlocks`, `slowestBlockMicros`, `underruns` and `CaptureSink::dropped` are the counters to watch (reported by the Studio test describe in `/state.studio`, test copies only). Thread sanitizer build folders exist (`build-review-tsan`, `build-studio-tsan`); how they are configured is not verified.

## 8. Checklist for an audio-thread change

- [ ] No `new`, `delete`, `make_shared`, `push_back`, `resize`, `setSize`, `String` building, `var`, or `std::function` copy in the block.
- [ ] No lock other than a try-lock that skips work; no `sleep`, `wait`, file or socket call; no logging.
- [ ] No access to `Engine`, `Member`, `Project`/`ValueTree`, `Component`, or `MessageManager`.
- [ ] Every value shared with another thread is atomic, in an immutable snapshot, or in a lock-free FIFO; memory order is acquire/release for pointers.
- [ ] Every pointer published to the audio thread is cleared and followed by `waitForAudioThread()` or `retire()` before the object is freed.
- [ ] Audible changes are ramped; non-finite output cannot reach the limiter's output.
- [ ] Loops are bounded by the block size or fixed constants.
- [ ] Latency added is reported and accounted for (graph, `TrackState::latency`, `Take::shift`, export `skip`).
- [ ] Buffers are sized in `prepareToPlay` and the code survives a block larger than prepared without allocating.
- [ ] Recording/export taps cleared in `Studio::Impl::bandChanging`, `detachTaps` and `finishExport` if you added one.
- [ ] Reviewed by the architect agent (see `.claude/CLAUDE.md`), and checked in a test copy for late blocks, underruns and dropped samples.
