# Track inputs: recording a Studio track with no player

Plan only, written 2026-12-18 by the architect from the code at `662716a`. Nothing here is built. Owner, 2026-12-18: "when no one is in the room we should still be able to record by adding a track in the studio" and "Yes, plan it".

## 0. In short

Today a Studio track records only through a player: its input is the player's (`Member::inputChannel`, `Member::midiInput`), and with nobody in the band the Studio offers only "Go to Stage". The plan gives a track with no player an input of its own, as Pro Tools and Logic do: an interface input (one, or a pair) in phase 1, a MIDI device and an instrument plugin in phase 2. It works with an empty band and beside players.

Three choices carry the whole design:

1. **The input goes to the node that already plays the Studio's tracks** (`StudioMix`), not to a hidden player. The track's own effects, level, pan, buses and the Song master then apply to the live input exactly as they do to its clips, with no second path to keep in step.
2. **The take is kept one way: as it came in.** A player's take is kept wet as well because the amp lives with the player and changes; a track's effects live in the song, so the sound can always be made again from the dry file.
3. **The band's one-press Record take stays "the band".** A track with no player is recorded by the Studio's own Record take when it is armed.

Phones, the protocol and the Stage do not change.

## 1. Data model

New properties on a `TRACK` (`Studio/Project.h`). They mean something only on a track with no player (`member` empty) that is not a bus or folder; on any other track they are ignored and never written.

| Property | On | Meaning |
|---|---|---|
| `input` | audio track | The interface input it records, numbered as `Member::inputChannel` is (from 0; from `Engine::secondInputBase` = 1000 for the second device), so `Engine::inputName` names it. Absent: no input (a track for files, as today). |
| `inputRight` | audio track | Present: a stereo pair, `input` is the left. |
| `monitor` | audio and MIDI track | `on`, `off`; absent = automatic (section 2.2). |
| `midiIn` (phase 2) | MIDI track | The MIDI device that plays it, as `Member::midiInput` (a name, or every device). |

- `source` stays `wet`, as `Project::addTrack` writes it today for an empty audio track: for a track of no one it only means "plays straight into the mix". No dry copy is made beside it.
- Set through `Project` (one undo step each), refused during a take like every edit but level, pan, mute and solo.
- **Old songs** have none of these and behave as they do now. No version number is needed: a missing property is "no input". The released v0.1.0 reading a newer song keeps the properties it does not know (they are plain attributes) and shows the track as an empty track.
- An input the interface does not have (a song opened on another interface): the track says "Input 9 is not on this interface", is not heard and is left out of a take. The number is kept.
- Crash recovery needs nothing new in the file: the journal already goes by track id and re-makes a track with an empty `member` (`Impl::recover`, `trackOf`).

## 2. The audio path

### 2.1 How an input reaches a track

- `StudioMix` gets input channels: every input of the interface (up to 32) and of the second device (8), **wired once** in `Engine` when the device starts, input n to `StudioMix` channel n. Choosing a track's input, arming, switching songs then change nothing in the graph: only a new snapshot. Why: a graph rebuild is the riskiest moment for a click, and a fixed wiring has nothing to get out of step. Cost to measure: block time before and after (the probe), and that `graph.getLatencySamples()` is unchanged.
- `TrackPlan` gains `inL`, `inR` (a `StudioMix` channel or -1; worked out and bounds-checked on the message thread in `Impl::rebuild`) and `monitor` (a bool, the answer to section 2.2 for this snapshot). `TrackState` gains `inputSink` (an `atomic<CaptureSink*>`, beside `stem`) and `inputPeak` (a meter like the others, `docs/realtime-rules.md` 3.8).
- In `StudioMix::renderTrack`, for a track with an input: meter it; push it to `inputSink` (the sink's gate is `Timeline::now.capturing`, as for every tap); if `monitor`, add it to the track's sound **before its effects**, a mono input to both sides. Then effects, level, pan, bus, Song master as now.
- The input is taken before the effects, so what is recorded never depends on them or on their delay.
- Heard where the Studio's tracks are heard: the Main mix, and each player's headphones at their Song level (mixer slot 23). With an empty band that is the Main mix output only (outputs 1-2 unless changed).

### 2.2 Hearing the input

One rule, worked out on the message thread: the input is heard when `monitor` is `on`; never when `off`; when automatic, **while the track is armed**, stopped or rolling. (Not Pro Tools' "auto input", which goes quiet in the run-up to a punch: a player in Live Room always hears themselves, and a track should not be the exception.)

- Automatic is silent while a player who is not on standby uses the same input: that player's own chain is how it is heard, and twice would be louder and hollow. The inspector says so. `on` is taken at its word.
- A change of `monitor` reaches the audio thread as a new snapshot and is ramped over 10 ms by time, never across one chunk (the known short-chunk step, `docs/realtime-rules.md` section 6).

### 2.3 Latency

- Monitoring costs what a player's DI costs: input + buffer + output, plus whatever the graph adds for the slowest player's plugin (true of every player today).
- An effect with a delay on the track, its bus or the Song master makes the monitored input late by that much. Clips are read ahead to hide it; a live input cannot be. Every DAW has this. The inspector should say it in plain words when the figure is above a few ms.
- A take's `shift` is the dry rule already in `Impl::record`: graph delay + output + one buffer + input. No plugin delay.

### 2.4 Shared inputs

- **An input a player also uses**: allowed. The interface channel feeds both the player's feed and `StudioMix`. Both can be recorded at once.
- **The same input on two tracks**: allowed. Each armed track writes its own file; each is heard by its own `monitor`. Heard twice is louder, as in any DAW; nothing is done about it.
- **A player added later on the same input**: nothing breaks and nothing is converted. The track keeps its input and its takes; automatic monitoring goes quiet (2.2). `bandSignature` must include each member's inputs and standby so the snapshot is rebuilt when that changes.

## 3. What is kept

| | A player's track | A track with no player |
|---|---|---|
| Audio | wet (after the amp) + dry | **dry only**: one file, mono or stereo as the input is |
| MIDI (phase 2) | wet + the notes | **the notes only**; the instrument plugin plays them back |
| Where the sound-shaping lives | with the player, on the Stage | on the track, in the song |

"Every take kept wet, dry and as MIDI" exists so the sound can be changed later. For a track with no player that is already true with one file. A printed copy with effects is what Export gives.

## 4. Arming and Record take

- **R** on a track with no player is live once it has an input. One rule, `Studio::canRecord (track)`, behind R, `armedToRecord` and `recordTarget`: a player's track as today; a track of no one when its input is chosen and the interface has it.
- **The Studio's Record take** keeps its rule: armed tracks if any can be recorded, else the band. Armed tracks of both sorts go in one pass. Count-in, record-while-playing and punch (two bars of run-up, 10 ms handles) are `Impl::record`'s and apply unchanged; takes over old clips make take groups as now.
- **Nothing armed and nobody in the band**: Record take refuses with the next step, not "There is nobody in the band to record."
- **A new audio track is made armed, on the first input no live player uses**, so "add a track, press Record" is the whole path.
- **Record take on the Stage, the Mixes tab and a phone** stays `recordBand()`: the band, from the top, into "Full band takes"; it disarms everything else for the pass, as now. A room microphone that belongs in every band take is a player (a microphone), not a track.
- Ending a take: `detachTaps` and `bandChanging` (a device change) must clear every `inputSink` too, then `waitForAudioThread` (`docs/realtime-rules.md` section 4).

## 5. What people see

The ux-designer owns the layout and the final words; the beginner-advocate reviews. What the model needs shown:

- **Empty Studio, nobody in the band**: two ways in, not one. Proposed: title "Record a track, or add the band"; "On your own: add a track, choose the input your instrument is plugged into, and press Record. With the band: add each player on the Stage."; buttons **New track** and **Go to Stage**. `newTrackButton` is always shown.
- **+ menu**: "Record a player" stays. "Audio track" asks for the input (each named with who uses it: "Input 3 · Yash's electric"; pairs; "No input: for files"); Shift Cmd T takes the default without asking.
- **Inspector, "Where it comes from"**: the input chooser, an input meter with the Stage's Aim band and Clip light, "Hear it: when armed / always / never", and when shared "Heard through Yash's electric".
- **Track header**: kind line "audio · Input 3"; the meter shows the input while armed.
- This reverses `Design/05-studio.md` Revision 2 item 4 ("No I anywhere in the Studio") for tracks with no player only: the engine now backs it. Players' tracks still have no I.
- Glossary: new entries for the input of a track and "Hear it"; no new word for the track itself ("Audio track").

## 6. Phones, the Stage

- **Phones**: no change, no protocol change. A phone belongs to a player; a track with no player has none. A phone's Record take is the band's. `/state` is unchanged. A monitored track reaches a player's headphones at their Song level, which only the desktop sets, as for all Studio sound.
- **The Stage**: tracks with no player appear nowhere on it: not as tabs, Band cards or Main mix strips. An input socket used only by a track still reads FREE there (sockets belong to the band, tracks to one song).
- Test aids only (documented in `docs/protocol.md` when built): `studio do=trackInput`, `trackMonitor`, and a made-up signal standing in for an interface input.

## 7. Phase 2: MIDI tracks with their own instrument

Larger than phase 1 and separate from it. Until it is built, a MIDI track with no player stays as it is (silent, and says so).

- The instrument is the first plugin of the track's chain, kept in the song like an effect (`FX` with `instrument`), loaded by the machinery that loads track effects; plugin-host owns loading, state and its window.
- `StudioMix` gives it MIDI: the track's clips while rolling, the live device (`midiIn`, through a `MidiRoute`) when the input is heard. The note bookkeeping `MemberFeed` has (ending held notes at a stop, a jump or a changed snapshot) is moved into one helper both use; it is not written twice.
- Recording: a `MidiSink` on the track; kept as notes only.
- Carries the known exception of `MidiMessageCollector`'s short lock (`docs/realtime-rules.md` section 6), nothing new.

## 8. Real-time risks (for the architect's review of the engine step)

1. **`StudioMix` becomes a live path.** Today a glitch there spoils playback; now it is in someone's headphones while they play. It must stay free of locks and allocation with an input in use: heap count and thread sanitizer with monitoring on.
2. **The gate trap.** `TrackState::gate` fades an armed track out while it is recorded over, and is applied after the effects. For a track with an input it must act on the clips only, or the player hears nothing while recording.
3. **Stopped is no longer idle.** `StudioMix::processBlock` returns early when stopped with nothing ringing; a monitored or armed input must keep it running, and a song with no track inputs must cost what it costs today.
4. **An effect passed over.** A track effect whose lock is held (being set up again) is skipped for that block. On playback that is a blip; on a monitored guitar it is a jump from amp to bare DI. To be heard and judged in review; a 10 ms hold like the instrument chain's (`Engine::holdChain`) is the fix if needed.
5. **Feedback.** Arming a microphone track opens it to the Main mix. If that plays from speakers in the same room it howls. Words at the control, and "never" one click away.
6. **Export.** While rendering offline (`Block::offline`) no input is read, heard or captured.
7. **Device changes.** Input numbers are checked on the message thread at every rebuild and again against the buffer's channel count on the audio thread.
8. **Latency honesty.** Monitoring through effects with delay is late (2.3); the take is not. Confirm with impulses that a take lands within a sample.

Trade-off stated: wiring every input once costs a little work in every block to buy stability (no graph change in use); keeping one file costs nothing a beginner would miss and saves disk; "heard while armed" is simpler than auto-input and costs a pro one habit.

## 9. Windows

All of it is in files both systems build (`Timeline.cpp`, `Studio.cpp`, `Project.cpp`, `Engine.cpp`, the Studio views): no `#if`, nothing under `Source/win/`. Inputs are numbered the same under ASIO. It reaches the `windows` branch by the usual merge of `devel`; the Windows side reruns the tests below, which use made-up signals in a muted test copy and need no driver opened.

## 10. Tests (in `Tests/`, made-up bands, one test copy at a time)

| Test | Checks | Written by |
|---|---|---|
| `track_input_record.py` | Empty band: add a track on input 1, arm, record impulses, stop: one clip, a mono file, each impulse within a sample of where it was played, nothing dropped. A pair: two channels, sides not swapped. One punch with count-in. | audio-engine |
| `track_input_monitor.py` | when armed / always / never, armed or not, stopped, playing, recording: present or absent in a capture of the Main mix; heard during the recorded stretch (the gate trap); a switch is a ramp, not a step. Through a track effect: skipped without the tests' plugin cache. | audio-engine |
| `track_input_shared.py` | A player and a track on one input: both record the same samples; automatic monitoring adds nothing to the Main mix. Two tracks on one input: two files. A player added afterwards. | audio-engine |
| `track_input_song.py` | Save and reopen keeps input, pair and monitor; undo and redo; a song from before (a fixture) opens and behaves as before; an input the device lacks: named, left out, no crash. | studio-features |
| `track_input_target.py` | What Record take says and does: nothing armed and no band (the refusal's words); one armed track ("1 track"); `recordBand` with a track armed records the band only and puts arming back. Recovery after a killed take. | qa-tester |
| `studio_empty.py`, `studio_inspector.py`, `studio_headers.py` (extended) | The nobody state, the input lines, R and the kind line. Pictures looked at. | studio-features |
| Milestone round | Thread sanitizer, heap, block time before and after the wiring, a device lost during a take. Once, after the engine step lands. | qa-tester |

## 11. Steps and owners

| # | Step | Owner | Needs |
|---|---|---|---|
| 0 | The owner's answers (section 12) | owner | |
| 1 | Design: empty state, + menu, inspector, header, words, glossary; a revision of `Design/05-studio.md`. Then review | ux-designer, beginner-advocate | 0 |
| 2 | Song model: the properties and their setters in `Project`, `track_input_song.py` | studio-features | 0 |
| 3 | Engine: inputs wired to `StudioMix`; `TrackPlan` and `TrackState`; capture, meter, monitor ramp; `canRecord`, `armedToRecord`, `recordTarget`, `record`, `detachTaps`, `bandChanging`; the Studio's calls below; test aids; its three tests. First, confirm the Main mix plays with an empty band (not verified) | audio-engine | 2 |
| 4 | Real-time review of step 3 against section 8; `docs/architecture.md`, `docs/realtime-rules.md`, `docs/protocol.md` brought up to date | architect | 3 |
| 5 | Screens on the calls of step 3 | studio-features | 1, 3 |
| 6 | `track_input_target.py`, the milestone round; final pass | qa-tester, beginner-advocate | 4, 5 |
| 7 | Phase 2 (section 7), planned in detail then | plugin-host, audio-engine, studio-features | the owner's go-ahead |

The interface between steps 3 and 5 (`Studio.h`, message thread):

```
bool   setTrackInput (int trackId, int left, int right = -1);   // -1, -1: none. False for a track with a player, a bus, a folder
enum class Monitor { automatic, on, off };
bool   setTrackMonitor (int trackId, Monitor);
bool   canRecord (const ValueTree& track) const;                // the one rule behind R and Record take
String trackInputProblem (int trackId) const;                   // "", "No input chosen", "Input 9 is not on this interface"
String trackInputSharedWith (int trackId) const;                // "Yash's electric", or empty
float  trackInputLevel (int trackId) const;                     // 0..1 peak since last asked, before the effects
```

**Step 3 as built (audio-engine, 2026-12-19).** `docs/architecture.md` section 7, "A track's own input", is the description. Where it differs from the sections above:
- The recording taps are on the node (`StudioMix::inputTaps`, attached by `Impl::record`), not `TrackState::inputSink`: `docs/realtime-rules.md` 3.6 forbids anything that decides what a tap writes from being read from the snapshot. The meters are per input channel on the node too (`inputPeaks`), which is what `inputLevel` (section 12, answer 3) needs anyway.
- Risk 8.4 was not left to be heard and judged: the inputs' hold is built (`holdInputs`), and an effect passed over silences that block of a heard track.
- More calls than listed, for step 5: `armTrack (trackId, armed)` (R on a track of no one), `addAudioTrack (name, left = firstFree, right)` (the new track of answer 4, one undo step), `firstFreeInput()` (the first input no player in use plays; inputs other tracks have are not counted), `trackInputHeard (trackId)`, `inputLevel (input)`, `inputClipped (input)` with `clearInputClips()` (a Clip latch), `trackInputDelay (trackId)` (2.3's figure, in samples). The levels are read by one timer and kept: any number of views may ask (the architect's condition for drawing a meter, `docs/realtime-rules.md` 3.12).
- `recordTake` with nothing armed and nobody in the band says "Nothing to record yet: add a track (+ Track) or add the band on the Stage." (T1's words), or, when a track could be armed, "Nothing to record yet: turn on a track's red button, or add the band on the Stage." (not in the design: for the ux-designer to settle).
- No screen was changed: `StudioView::addTrack` and the header's R still do what they did. Step 5 moves them to `addAudioTrack`, `armTrack` and `canRecord`.

**Step 5 as built (studio-features, 2026-12-19).** The screens of `Design/05-studio.md` Revision T on the calls above; the INPUT block and its panel are `Source/Studio/TrackInput.cpp`, with the shared words (`inputWords`, `chainWords`, `inputMenu`, Hear it's states and tips, `sayArmed`, `sayDisarmed`). Where it differs from the design or adds to it:
- `recordTake`'s refusal with nobody in the band names what to do: one track that can be armed, "Nothing to record yet: turn on Audio 1's record button (R), or add the band on the Stage."; several, "...turn on a track's record button (R)..."; none, but a track whose input is missing or not chosen, that track's problem and "Open Idea's Effects (D) and choose another input" (or "choose one"); otherwise T1's "add a track (+ Track)". `Studio::recordTarget` has `nobody` (no words to name), and `Studio::interfaceInputs()` how many inputs there are.
- One phrasing for armed in what is said: "its record button is lit" (the glossary's Armed); the WHEN ARMED / ALWAYS / NEVER labels stay.
- After New track: "Audio 1 records Input 1: its record button is lit. Play: its meter moves. Not moving? Click the socket whose meter moves. Record take (R) records Audio 1.", with the first-time howl caution (`sayArmed`). R off on the header or the inspector: "Audio 1's record button is off: Record take leaves it out, and Input 1 is not heard now." A choice of input says where it comes in now.
- After a take of armed tracks (not the band's): T7's "Take 1 recorded on Audio 1. Space plays it back. R records another." in the help line (`StudioView::sayAfterTake`); the band's take keeps its "Take 4 kept. Play it back" note.
- The INPUT panel opens only from New track, a click on the INPUT block, a click on a header's chain or Choose input (D): a track with no effects otherwise shows "No effects on Guitar." as before.
- The TAKE card is shown from 1300 px of panel width; at 1240 the panel has three cards. The INST line stays at every width.
- Crash recovery: the journal keeps a track of no one's input (`input`, `inputRight`), so a track made again comes back on its socket, unarmed, and after the recovery the notice says "Your take on Audio 1 was saved when Live Room closed unexpectedly. Turn its record button on to go again." Message thread only.
- The Track menu has Hear the input (Shift I); an audio track's icon is the socket (header, chain, mixer strip).
- Tests: `studio_track_inputs.py` (the screens, pictures in `Design/build/track-inputs/`).

Deploying the result is the owner's yes, as always.

## 12. Open questions for the owner

**Answered (owner, 2026-12-18): all six as recommended** ("Yes, start the build"): 1 no, 2 yes, 3 yes, 4 yes, 5 after phase 1, 6 decide after phase 1. Step 0 is done.

**Added by the design (Design/05-studio.md Revision T, answered yes by the owner 2026-12-18):** the input is chosen in the track's INPUT block in the Effects tab (the inspector only links to it), not in the inspector as section 5 said; Hear it lives on the header and in the INPUT card; the lower zone opens on INPUT after New track; and step 3 adds `float inputLevel (int input) const;` (0..1 peak since last asked, per interface input, for the socket meters).

1. **Does Record take on the Stage and the phones also record armed tracks with no player?** Recommended: **no**. One press means "the band", everywhere, and a band take stays a set of players that change take together. Someone alone uses the Studio's Record take.
2. **Kept dry only?** Recommended: **yes**. The effects are in the song, so nothing is lost; one file per take, half the disk.
3. **Hearing yourself: while armed, by default?** Recommended: **yes**, with "always" and "never" in the inspector. The cost is the feedback risk with a microphone and speakers (section 8.5).
4. **A new track is armed and on the first free input when made?** Recommended: **yes**: two presses to a first recording.
5. **MIDI tracks with their own instrument (phase 2): now or after phase 1 is in your hands?** Recommended: **after**. It is the larger half, and audio covers "record with no one in the room".
6. **The built-in Neural Amp Modeler as a track effect**, so someone alone with a guitar has an amp without owning a plugin? Not checked whether it can be offered today; it is plugin-host's work and not in this plan. Recommended: decide after phase 1.
