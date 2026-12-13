# Redesign stage 4 (the Studio): build plan

Written 2026-12-13 by the architect, from `Design/05-studio.md` and `Design/06-studio-lower.md` at revision 2b (`3604784`), the pictures in `Design/previews/stage4/` (song, mixer and takes at 1440 looked at), the owner's answers of 2026-12-13, and the code on `redesign` at `9d0ce0c`. A plan for the builders, not a build: nothing in `Source/` or `Tests/` was changed and no app copy was run. The ux-designer wrote the same answers into the two specs as revision 2c (`fbe4c62`) while this was written; where 2c and this plan differ on the level model, section 1.1 says so and why.

**Changed 2026-12-13 by the owner's answers to section 7** (written in when step M1 was built): K3 stands; there is **no migration** of older songs (section 1.1); Record take on the Stage, the Mixes tab and the phones **always records the band**, and only the Studio's own Record take names a target (section 1.3). Where a section below says otherwise it has been corrected in place.

**What stage 4 is.** The Studio tab rebuilt to the two specs: one toolbar row, track headers in three heights, an inspector, a browser, one lower zone (Song mixer, Editor, Effects), and the engine and song-file work that the specs mark "Needs work".

**What it is not.** No phone page (stage 5), no protocol change, no new audio-thread code. One piece of audio-thread code is taken out (step M1). Nothing is installed: everything is built in `build-drums` and tried in test copies with made-up sources only.

---

## 1. What the plan rests on

The owner's answers, and the rulings they needed. Builders follow these; a builder who finds one cannot be built as written stops and asks the architect.

### 1.1 Wet tracks keep the level and pan they were recorded with

**The model: the track's own level and pan begin at the player's, and are then the Studio's.** There is no second, hidden stage. After stage 4 a recorded audio track plays at its own `gainDb` and `pan` and nothing else; `TrackState::mainGainL/R`, `Studio::Impl::setMainGainOf` and `Engine::mainGains` go.

Why not keep the recorded values apart with the track's own level "on top" (as the specs' revision 2c words it): the fader would say 0 dB while the track plays at -3 dB, and a guitar recorded panned left could not be brought to the centre from the Song mixer at all, because two pans multiplied cannot be undone by the second one. One value that is shown and can be changed is what every DAW does, and it is the owner's answer 3 ("it is one value"). **The ux-designer is asked to change one sentence of 2c** ("the track's own level and pan stay on top, as today") to: the track's level and pan start at the recorded values. The inspector's row "Recorded at Yash's Main mix level, -3.0 dB" stays, as a reading of where the fader started.

Rules (K1 to K8):

- **K1. Made at the player's values.** A wet track, and a track of one output pair of a drum plugin, is made (`Studio::Impl::tracksFor`, `addOutputTracks`) with `gainDb` and `pan` set to its player's Main mix level and stored pan at that moment, and with the same two numbers in `recordedDb` and `recordedPan`. The stored pan is taken, never the centre the engine uses while the Main mix plays from one output or the amp is doubled. As built: a player at the bottom of the Main mix fader (-60 dB and under, which `Engine::mainSides` plays as silence) gives the track the song's lowest level, so what was silent in the room is silent in the song too, and not a faint -60 dB.
- **K2. A dry track is made at 0 dB, centre,** with no `recordedDb`. So is a MIDI track (its level is not used: K6).
- **K3. Taken again at a take, until the Studio touches it. (Decided, owner, 2026-12-13: yes.)** When a take starts, the player's level and pan are read into the take (and into the journal, so a recovered take gets the same). When it stops, inside the take's own undo step, a wet or output track of that take takes them if it is **untouched**: its `gainDb` and `pan` still equal its `recordedDb` and `recordedPan`, and it has no level or pan automation. In a band take that is all; recording armed tracks (`record()`), the track must also have held no clip before this take (an overdub or a punch never moves the level of what is already on the track). A track whose level or pan was changed in the Studio is the Studio's from then on and is never moved by a take.
  - As built (M1): "untouched" is `Project::levelUntouched`, asked before the take's clip is laid (`Studio::Impl::takeLevelFor`), and the four values are set together by `Project::takeLevel`. A track with no `recordedDb` (a song from before, or a track made by hand for no player) has never taken a level and is never moved. A level or pan put back by hand to exactly what was taken counts as untouched again: the rule compares values, it keeps no flag.
  - Why: a band that changes its balance between takes and never opens the Song mixer hears each new take back as it was played, as today. A band that has mixed the song keeps its mix.
  - Cost: one rule to explain, and an older take chosen again plays at the newest take's level. Levels for each take were considered and left out: a level on a clip is before the track's effects, so the sound through a compressor would change.
- **K4. Stops following.** Nothing on a timer copies a player's level into a song any more. A change on the Mixes tab, the Stage or a phone changes the live sound only.
- **K5. A doubled recording's pan is not used** (section 1.4). The stored pan is kept.
- **K6. A MIDI track stays live by nature.** It plays through its player's plugin and that player's volume stage, so it follows the Main mix level and pan as they are now. The inspector says so ("plays through Superior Drummer 3"). This is the one recorded thing that still moves with the room.
- **K7. The level beyond the fader.** The file holds -144 to +24 dB; the strip's fader ends at +12. A value above +12 (a song file can hold one) shows the fader at its top and the true number in the read-out.
- **K8. One reader.** `recordedDb` and `recordedPan` are read by the inspector and by K3 only. No gain is worked out from them.

**Song file.**

| Where | Attribute | Meaning |
|---|---|---|
| `TRACK` (wet, output) | `recordedDb`, `recordedPan` | The player's Main mix level and pan this track last took (K1, K3) |
| `CLIP` | `doubled` | Recorded with the Doubler on (section 1.4). Written only when true |
| `BANDTAKE` | child `LEFTOUT` `member`, `name`, `why` | A live instrument left out of this take and the reason, in `Studio::notChosen`'s words (step M4) |
| `TRACK` | `showCopy` | Its dry or MIDI copy is shown under it (step M4). Absent: folded |
| `recording.xml`, each wet `Take` | `mainDb`, `mainPan` (M1); `doubled` (M3) | What K3 and 1.4 need if the take is recovered after a crash |

`Project`'s reader already carries attributes it does not know (`carryOverUnknown`) and copies a `BANDTAKE` whole, so an older build keeps all of these when it saves.

There is no `format` attribute on `PROJECT`: it was planned as the mark a migration reads, and with no migration nothing would read it.

**No migration (decided, owner, 2026-12-13: "There are no old songs, I don't care").** The plan had a migration here: each older song folded once, when opened, so that it sounded as before (the player's level and pan worked into every audio track's own, a copy of the file kept as `project.xml.before-own-levels`, a `format="2"` mark, a pure function `Project::foldMainMix`). None of it is built.

- An older song opens as its file says: every track at its own stored level and pan, and nothing more. No copy is made, no mark is written, nothing is folded.
- So an older song whose players were not at 0 dB and the centre in the Main mix plays back with a different balance from before stage 4 (each of its tracks is louder or quieter by what its player's fader said on the day). It is put right in the Song mixer.
- An older song's wet tracks have no `recordedDb`: the inspector shows no "Recorded at" row for them, and a take never moves them (K3). An older dry track keeps whatever level and pan its file holds.
- Dry tracks are made at 0 dB and the centre (K2). MIDI tracks stay live (K6).
- Tested in `Tests/track_kept_level.py` on a made-up older song: it opens, plays at its tracks' own level and pan whatever its player's fader says, a band take leaves its tracks where they were, and the saved file has gained no mark, no recorded level and no copy beside it.

**What hears what afterwards** (replaces the row "A recorded audio track playing back" and the export row of `docs/architecture.md` section 3 once M1 lands):

| | Hears a recorded audio track at | Follows the player's live Main mix level and pan |
|---|---|---|
| Playback into the Main mix (`StudioMix` into `MasterProcessor`) | its own level and pan, then bus, Song master, Output master, limiter | No |
| The Main mix tap (`mixSink`: export's mix, the test capture) and the old recorder's `Mix.wav` | the same | No for audio tracks. Yes for live instruments and for MIDI tracks playing through a plugin |
| A stem (`TrackState::stem`) | the track at its own level and pan, before any bus, the Song master, the Output master and the limiter | No |
| A stem of a MIDI track (`GainProcessor::stemSink`) | unchanged: after the player's live level and pan | Yes |
| A player's mix | the song channel (slot 23), one level and mute for each listener, placed by the tracks' own pans | No |
| A take on disk | unchanged: before any level or pan | No |

Two consequences to know:

- **An export no longer depends on which output the Main mix plays from** (open item 2 of the review of `c391ae0`): a recorded track's pan is its own and is in the file. MIDI tracks through a plugin are still centred while the Main mix is on one output.
- **Through a single Main mix output a panned recording is quieter** (up to 6 dB at hard left or right), as a track's own pan already is today: the engine's "centre on one output" rule lived in `mainSides`, which recorded tracks no longer pass through. Left as it is (question 4).

**Going back to an older build:** an older build applies the player's live level and pan on top of every audio track again. A song recorded after M1 has the player's level in its wet tracks already, so there it is applied twice until the build is brought forward again. Nothing in the file is lost or changed by this, and no copy is kept (there is no migration to keep one for).

### 1.2 During a take

Level, pan, M and S stay live. Arming, effects (add, remove, order, on/off), sends and output, tools, clip and take edits, + Track, the band take chooser, tempo, undo and redo, song switching and Export lock, as today.

- **One door.** `Arrange::setTrackMix (trackId, property, value)` for `gainDb`, `pan`, `mute`, `solo` is the only edit that does not ask `Arrange::locked()`. Headers and strips call it; nothing else is let through.
- These are ordinary edits: an undo step each, a new snapshot each, exactly as when they are made during playback. The recording's taps are on the live path and never see them ("Changes what you hear, not what is recorded").
- Already handled by the code as it stands, and to be held by a test: an edit during a band take makes the take an undo step of its own (`preparationStillOpen`); K3 finds the track touched and leaves it.
- To be confirmed by audio-engine by reading and by one test (step M2): a snapshot swapped while taps capture loses no sample and makes no late block; an autosave during a take writes a song the journal can still recover onto.

### 1.3 One Record take, and Stop

- `Studio::recordTarget()` says what the Studio's Record take would record now: the band, or the armed tracks (how many, their names), and who of the band would be left out. `Studio::recordTake()` calls `recordBand()` with nothing armed and `record()` otherwise. Both are message thread only.
- **Outside the Studio, Record take always records the band (decided, owner, 2026-12-13).** The owner's words: "Record from the stage should always record all armed members in the stage as a 'Full Band recording'. Added tracks from the studio should not be recorded with stage recording since they are not part of the band itself."
  - R and the Record take control on the **Stage** and on the **Mixes tab**, and the phone's `bandRecord`, call `recordBand()`, whatever is armed in the Studio. They show no target: it is always the band (with who is left out, as the Stage already says). A track left armed in the Studio is not recorded by them, and its arming is put back at Stop as a band take already does.
  - Only **the Studio's own Record take** (its toolbar button and the empty song's button; R while the Studio tab is showing is that button's key) calls `recordTake()`, names its target and records the armed tracks.
  - No protocol change in stage 4.
- **R.** A band take arms its tracks for the pass and puts arming back at Stop, as today, so their R lights only while the take runs. A track armed by hand stays armed after Stop: that is what "Record take · 1 track" goes on meaning.
- **Stop puts the playhead back where the take began:** 0 for a band take; for armed tracks, where the timeline started rolling for the take (with punch, the start of the run-up). Done in `finishRecording`, also when the take ends by itself (device lost, disk full). The second press of Stop is unchanged.

### 1.4 A take that was doubled

- At the start and at the stop of a take the Studio asks `Engine::isDoubled (member)` (message thread). On at either: the wet clip laid for that player carries `doubled`. Dry, MIDI and output clips never do.
- A track is doubled while any clip heard on it is (`Project::isDoubled (track)`). For such a track `rebuild` gives the snapshot the centre in place of its pan and pan curve. **Message thread only; no `processBlock` learns the word.** The stored pan and its automation are kept and come back when another take is chosen.
- Through one Main mix output a doubled recording's two sides are added (the help line says "thicker, not wider"). The live rule (the played side alone) is not carried into playback: it would need audio-thread work in `StudioMix`. Left out.

### 1.5 Every song has a Song master

Made with the song (`Project::create`); a song opened without one is given one (not an undo step). It cannot be removed. At 0 dB, centre, no effects, the mix must be the same samples as with no master: step M4's test holds that.

### 1.6 Who may touch which files

Sessions share one working tree, so two steps may run together only if their files do not meet.

- **Lane M (model and engine): one step at a time.** `Source/Studio/Project.*`, `Studio.*`, `Timeline.*`, `Arrange.*`, `Source/Engine.*`, `Source/Remote.cpp`. The test driver's `studio do=` words are in `Studio.cpp` (`Impl::command`), so they belong to this lane.
- **Lane V (views): after V0 and V1, one step for each file set.** Everything else under `Source/Studio/`, plus `Source/ChannelStrip.*`, `Source/MainComponent.*`.
- **A view step never edits a lane M file.** If it needs something from `Arrange` or `Studio` that is not there, it asks for it in the lane M step named as its dependency.
- **Every part describes itself.** Each view class has `void describe (DynamicObject&) const` in its own file; `StudioTest.cpp` only calls them (added once, in V1). Each view step has a test file of its own.
- `CMakeLists.txt` is edited once, in V0.

---

## 2. Steps

Each step builds in `build-drums`, runs its own tests once, and is committed on `redesign` (only its own files, `git status` first). "Pictures" means screenshots through `LIVEROOM_STUDIO_TEST`, looked at beside the mockup's picture by whoever built the step.

### Round 1 (three at once)

**V0. Make room.** studio-features. No behaviour change.
- `Arrange.h` keeps `Arrange` and its plain structs; the view classes declared in it move to headers of their own: `Ruler.h`, `Lanes.h`, `TrackHeader.h` (with `MiniSlider`, `HeaderList`).
- New files, each an empty component taking `Arrange&`, with `refresh()`, `tick()` and `describe()`: `StudioInspector.h/.cpp`, `StudioBrowser.h/.cpp`, `LowerZone.h/.cpp`, `StudioEmpty.h/.cpp` (the empty state, moved out of `StudioView.cpp`).
- `CMakeLists.txt`: the new sources.
- Tests: build; `studio_tracks`, `studio_text_fit`, `studio_effects_panel` once (nothing may have changed).

**M1. Wet tracks keep their level and pan.** audio-engine. Section 1.1 whole. **Built 2026-12-13**, without the migration (the owner's answer 2).
- `Project.h/.cpp`: `recordedDb`, `recordedPan`; `takesLevel`, `takeLevel` (level, pan and the two recorded values together, undoable), `hasRecordedLevel`, `recordedDb()`, `recordedPan()`, `levelUntouched`; `set()` refuses the two recorded values and leaves them alone when the level or pan is set. No `format`, no `foldMainMix`.
- `Studio.cpp`: K1 and K2 in `tracksFor` and `addOutputTracks` (`mainLevelOf`, `mainPanOf`); the player's values in `Take` (read in `record`), in the journal and in `recover`; K3 in `finishRecording` and `recover` through `takeLevelFor`; `setMainGainOf` and the 50 ms refresh are gone; the test describe shows each track's `gainDb`, `pan`, `recordedDb`, `recordedPan` and `levelUntouched`. Nothing in `openFolder`.
- `Timeline.h/.cpp`: `TrackState::mainGainL/R` and their two loads and four multiplications in `StudioMix::renderTrack` are gone. Nothing is added.
- `Engine.h/.cpp`: `mainGains` is gone. `StudioTest.cpp`: the lines that read it (`trackGainLeft`, `trackGainRight`) are gone (this step's only lines there; V1 starts in that file after M1 is committed).
- Tests: `Tests/track_main_level.py` became `Tests/track_kept_level.py`, with a band of its own and made-up songs (a track made at the player's level and pan; the player's fader moved afterwards changes the live sound and not the track; a dry track at 0 dB, centre; K3: untouched follows the next band take, touched does not, the pan alone is enough, automation, an overdub never moves; undo of the take puts the level back and redo takes it again; a take put back after a crash takes the journal's level; an older song opens at its own levels, is not moved by a take and gains no mark and no copy). No `Tests/song_migration.py`: there is no migration. `mixer_pan.py` and `mix_doubler.py`: the lines that expected a recorded track to follow are changed.
- **Architect's real-time review** (section 4, R1) before M2 starts.

**UX0. The shared parts the Studio needs.** ux-designer.
- `Source/Studio/StudioLook.h`: the tokens of `Design/02-direction.md` (one type step up, no amber, the 1 px selection line).
- `Source/ChannelStrip.*`: what the Song mixer strip and the header need and the strip lacks: the header's horizontal fader with typed value, the signed scale, the "dB" and "peak" captions, the send row's bright edge, the folder strip (arrow, M, S, thin meter, plate), the "doubled" pan reading as the Mixes tab has it. Nothing the Mixes tab shows may change.
- Tests: `mixer_tab` and `mixer_shots` once (the strip is theirs too); pictures of the new forms.

### Round 2

**M2. A take: what stays live, one Record take, Stop.** audio-engine. Sections 1.2 and 1.3. After M1 and V0.
- `Studio.h/.cpp`: `recordTarget()`, `recordTake()`; the playhead put back in `finishRecording`; the confirmation of 1.2.
- `Arrange.h/.cpp`: `setTrackMix`; `locked()` unchanged for everything else.
- Tests: new `Tests/studio_take.py`: during `record()` and during `recordBand()`, level, pan, mute and solo of a backing track change what the capture hears (ramped: no step larger than the tone's own), the take's files are whole (`dropped` 0, late blocks 0), arming, an effect, a song switch and undo are refused; the undo order after Stop; the target with nothing armed, with two armed, with someone left out; the playhead after Stop in the three cases; R of a band take's tracks out after Stop, an armed track still armed; with a Studio track armed, `recordBand()` (what the Stage, the Mixes tab and the phone call) records the band and not that track, and `recordTake()` records that track.
- **Architect's review** (R2).

**V1. The frame.** studio-features (ux-designer's numbers: `05-studio.md` section 1, `06-studio-lower.md` section 1). After V0; in `StudioTest.cpp` after M1.
- `StudioView.h/.cpp`: one 32 px toolbar row (`SongTabs` then `TransportBar`), the corner block (+ Track, count, heights, Markers previous / add / next), inspector left and browser right (I, B; one at a time under 1300 px), the pinned Song master row at the foot, the old status rows gone (the app's help line takes the text), panel state in `<data>/studio-view.xml` (the view's own, like `stage-view.xml`; never in the song).
- `LowerZone.h/.cpp`: the divider, the 22 px tab bar, one occupant at a time (`MixerPane`, `PianoRoll`, `EffectsPanel` as they are), X / E / D, close on the showing tab's key, a height for each tab, **maximise** (Shift X / E / D) and Escape's three steps.
- `StudioTest.cpp`: the `describe` calls for every part.
- **The plugin's view** (`docs/architecture.md` section 6): the effects panel's place is still the Studio's one place. Before a sheet, a maximised other tab or a drag picture covers it, the zone hides it and shows its kept picture. plugin-host reads this part of the step.
- Tests: new `Tests/studio_frame.py` (regions at 1440 x 900 and 1240 x 660, panels, the zone's keys, heights kept through a restart, maximise and back); `studio_effects_panel` and `plugin_effects` once (the panel moved house).

**V7. Inspector.** ux-designer. `StudioInspector.*` only. After V0; its last rows after M1, M3, M4.
- Readings as `05-studio.md` section 9: plate, take and the ways it was kept, where it comes from, in the song (with "Recorded at ..." from `recordedDb`, wet tracks only), colour (its one control), clip. Links call what exists (`showMixer`, `openEffectInPanel`, `onOpenOnStage`).
- Hear dry / Hear wet and "doubled" are wired when M4 and M3 are in.
- Tests: new `Tests/studio_inspector.py`.

### Round 3 (lane M goes on, one step at a time; lane V in parallel)

**M3. A take remembers it was doubled.** studio-features builds, plugin-host reads it and adds the amp's part of the test. Section 1.4. After M2.
- `Studio.cpp` (`Take`, journal, `layTake`, `rebuild`), `Project.h/.cpp` (`doubled`, `isDoubled (track)`).
- Tests: in `Tests/studio_take.py`, a take with a doubled channel (the test copy's own switch) is marked, an undoubled one is not, a pan on a doubled track is not heard and comes back with another take; `Tests/amp_band.py` gains: a take recorded through the amp with the Doubler on is marked, switched on in the middle is marked (plugin-host; that file once).

**M4. The song's model for the new rows.** studio-features. After M3.
- **Song master** (1.5): `Project::create`, `open`, `removeTrack` refuses it.
- **Copies:** `Project::copyOf (wetTrack)` and `wetOf (copy)` (same player, same folder; dry or MIDI); `showCopy`; `Arrange::layOut` leaves a folded copy out of the rows. Existing songs open folded.
- **Hear dry / Hear wet:** `Arrange::hearCopy (trackId, bool)`, one undo step that mutes one and unmutes the other.
- **S on the wet row solos what is heard:** in `rebuild`'s solo rule, a copy is let through by its wet track's solo. M stays each track's own.
- **Not in Take n:** `LEFTOUT` written by `recordBand`; `Arrange` gives each band-folder row whether it has a clip of the chosen take and, if not, why.
- Tests: new `Tests/studio_song_model.py` (a new song and an old one have a master; with it at rest the capture is the same samples as before it was added; folded rows; hear dry and back in one undo each; solo on the wet row with dry playing is heard; a left-out player's row and reason, after a restart too). `nested_folders` and `track_buses` once (rows and buses changed under them).
- Architect reads the master and solo parts (R3).

**M5. Editing additions.** studio-features. After M4.
- **Cut, copy, paste:** a clipboard in `Arrange` (copies of the clip nodes, in memory); `copySelected`, `cutSelected`, `pasteAt (playhead)` onto the tracks they came from, or the selected track of the same kind; new ids, no take group; one undo step. Not across songs (the files are the song's): refused with a sentence.
- **Hear one take alone:** `Arrange::auditionTake (trackId, pass)` and `endAudition()`. Not an edit, not saved: `Studio::Impl::rebuild` is given the take to play in place of the comp on that track. Ends at the next click, at Stop, at any edit of that track, and when a take starts.
- **Place a song file:** `Arrange::songFiles()` (the song's `media/` by take, read when asked for, never on a timer) and `placeFile (fileName, trackId, start)`, audio tracks only, one undo step.
- **Markers:** `Arrange::moveMarker (index, t)` (snapped, one undo step), `goToMarker (index)`.
- **Auto grid:** `Arrange::Grid::automatic` and `gridInForce()` (the finest of bar, beat, 1/2, 1/4 whose lines are 12 px apart or more).
- Tests: new `Tests/studio_edits.py`.

**V2. Toolbar.** studio-features. `TransportBar.*`, `SongTabs.*`. After V1 and M2 (the Grid menu's Auto after M5).
- `05-studio.md` section 2: Go to start, Stop, Play, Record take with its target and the **1 left out** sign with its list, the two counters (typed: `locate`), tempo, signature, Loop, Punch, Click, Count-in, Pointer and Split, Snap, Grid, Follow, zoom, panel buttons, Export; what gives way at 1240.
- Tests: new `Tests/studio_toolbar.py`.

**V3. Track headers.** studio-features. `TrackHeader.h/.cpp`. After V1, UX0, M2; the Dry / MIDI disclosure and "Not in Take n" after M4, "doubled" after M3.
- Three heights; kind line as plain text; R M S in fixed columns; take-lanes button with its count; ▸ Dry / ▸ MIDI; automation button; the level (through `setTrackMix`, live during a take) with typed value; no pan; the large height's reading; a MIDI row's "plays through"; the band folder's take chooser; the pinned Song master's header; accepts an effect dragged from the browser.
- **Meters:** a track's peak has one reader (`docs/realtime-rules.md` 3.1). `Arrange::tick` reads each once and keeps it; headers, strips and folder strips show the kept value (R4).
- Tests: new `Tests/studio_headers.py`; `track_colours` once.

**V4. Ruler.** studio-features. `Ruler.h/.cpp`. After V1; marker drag after M5.
- Three rows (bars with the loop bar, time with the punch bar, markers); punch drawn by a plain drag in the time row; double-click switches loop or punch; a flag dragged, clicked, renamed.
- Tests: new `Tests/studio_ruler.py`.

**V5. Lanes and clips.** studio-features. `Lanes.h/.cpp`. After V1; its last parts after M4 and M5.
- The clip's look and handles (`05-studio.md` 5.1, 5.2), a click in the upper half of an empty lane moves the playhead, take lanes with **Use all** and the comp's words, Option-click hears a take alone, "Not in Take n" in the lane, the recording rows, a song file or an effect dropped from the browser.
- Not built: dragging a time range in an empty lane (section 5).
- Tests: new `Tests/studio_lanes.py`.

**V6. Song mixer.** studio-features. `StudioMixer.h/.cpp`. After V1 and UX0; live during a take after M2.
- `06-studio-lower.md` section 2 on the shared strip: source row, effects rows (a click opens the Effects tab on that effect), sends dragged and typed to any level, Output hidden by default, pan (reads "doubled" and takes no drag on a doubled track), M and S, fader and meter with scales, peak, typed value, plates never cut; buses and Song master pinned right; no strip for a MIDI track; Show Effects / Sends / Output; **folder strips** (the meter is the loudest kept peak inside).
- Tests: new `Tests/studio_song_mixer.py`; `track_buses` once if M4 did not already run it on this code.

**V8. Browser.** studio-features. `StudioBrowser.*`. After V1; Song files after M5.
- Effects tab: search, by maker, "Built into macOS" first, AU or VST3 on each row; Return adds to the selected track, a drag carries `effect:<identifier>`. Song files tab: `Arrange::songFiles()`, a drag carries `songfile:<name>`. The targets are V3's and V5's.
- Tests: new `Tests/studio_browser.py`; `track_effects` once.

**V9. Editor and Effects tabs.** studio-features. `PianoRoll.*`, `EffectsPanel.*`. After V1.
- The editor's bar ruler and typed note fields; the effects panel's close is the zone's; nothing else of either changes.
- Tests: new `Tests/studio_editor.py`; `studio_effects_panel` once.

**V10. Empty song and sheets.** ux-designer. `StudioEmpty.*`, `StudioSheets.*`. After V1 and M2.
- `05-studio.md` section 14: one button (Record take · Band), who will be recorded, who is left out and why, what will happen; "no one in the room". The export sheet and dialogs in the new look, with only what is built.
- Tests: new `Tests/studio_empty.py`.

**S. Shell and commands.** ux-designer. `Source/MainComponent.h/.cpp`. After V1, M2 and M5.
- The menu bar's File, Edit, Track, Transport and View rows and the Studio's key map (`05-studio.md` section 13: M mutes the track, 0 mutes clips, 4 is Split, Cmd X / C / V, I, B, E, Shift X / E / D); the shell's recording state ("Take 4 · Band", "Electric solo, take 4") and **1 left out** beside the clock; Record take on the Stage and Mixes toolbars through `recordBand()`, always the band and with no target words (section 1.3; only the Studio's own button goes through `recordTake()`); the colour choices on Settings > Appearance.
- Tests: new `Tests/studio_shell.py`; `stage_tab` and `mixer_tab` once (their Record take changed).

### Round 4 (the end)

1. **beginner-advocate**: the built Studio from pictures of a test copy, against revision 2c. Read-only.
2. **Fixes** by the step's owner; each reruns only its own test.
3. **qa-tester, the full set, once:** every `Tests/studio_*.py` and `track_*.py`, `nested_folders`, `plugin_effects`, `one_home`, `mixer_tab`, `mixer_shots`, `mixer_pan`, `mix_doubler`, `stage_tab`, `stage_shots`, `amp_band`; `--test-mix`; and, because M1 changed `StudioMix::renderTrack`, `track_kept_level`, `studio_take` and `track_effect_timing` under the thread sanitizer build (`build-studio-tsan` through `LIVEROOM_TEST_APP`; if that build cannot be made to run a test copy, say so and say what was run in its place). One muted test copy at a time. A simulated band session: three band takes with the balance changed between them, an overdub, a comp, an export with stems.
4. **Architect**: `docs/architecture.md` (sections 3 and 7), `docs/realtime-rules.md` (section 3's table) and `docs/redesign-status.md` brought up to what was built.

---

## 3. What can run at the same time

| Round | Together | Why they do not meet |
|---|---|---|
| 1 | V0, M1, UX0 | V0: `Arrange.h`, the view headers, new files, `CMakeLists.txt`. M1: `Project`, `Studio`, `Timeline`, `Engine`, two lines of `StudioTest.cpp`. UX0: `StudioLook.h`, `ChannelStrip` |
| 2 | M2, V1, V7 | M2: `Studio`, `Arrange`. V1: `StudioView`, `LowerZone`, `StudioTest.cpp`. V7: `StudioInspector` |
| 3 | lane M in order (M3, M4, M5) beside any of V2, V3, V4, V5, V6, V8, V9, V10 | Each view step has its own files; none edits lane M |
| 3, late | S | Alone in `MainComponent` |

- Lane M and lane V can be two studio-features sessions at once.
- The view steps of round 3 can all run together if there are hands for them. If there are not: V3, V6, V2 first (they are what a take is recorded and heard back with), then V5, V4, V8, V9.
- A view step whose dependency in lane M is not in yet builds everything else and leaves that control out (never drawn dead), then finishes when the lane M step lands.
- Never two test copies at once: steps that are ready to test take turns.

## 4. What needs the architect's review

| | Step | What is read |
|---|---|---|
| R1 | M1 | The removal in `StudioMix::renderTrack` (nothing else in the block may move; the ramp from `st.gainL/R` must still start right on the first block and after a flush). K1 in `tracksFor` and `addOutputTracks`; K3 in `finishRecording` and `recover` (`takeLevelFor`, `Project::takeLevel`, `levelUntouched`). No migration to read: it was dropped. **Done 2026-12-13: safe, nothing to change** (`docs/realtime-rules.md` section 3.5) |
| R2 | M2 | A snapshot swapped while taps capture; that `setTrackMix` is the only edit let through; autosave during a take against the journal. No audio-thread code is expected to change: if audio-engine finds it must, that change is reviewed before it is committed. **Done 2026-12-13: safe** (`docs/realtime-rules.md` section 3.6). Three things come out of it, none of them M2's fault: (1) required, small, with M3: `Studio::Impl::setEffectBypassed` refuses while a take or an export runs, like its four neighbours (a bypass changes the track's latency); (2) before V3 and V6 put fader drags through `setTrackMix`: a snapshot change must stop ending a MIDI track's held notes unless that member's notes changed (`MemberFeed::processBlock`; an audio-thread change, reviewed by the architect; with a test holding a note while a level is dragged; **built 2026-12-13 in `de2042f`: `TrackPlan::notesMark` and `markNotes`, `Tests/studio_held_note.py`; reviewed by the architect, safe, nothing required**); (3) later, not in stage 4 unless a click is heard: a fixed slew for a track's level and pan in place of the one-chunk ramp. Both (2) and (3) are in `docs/realtime-rules.md` section 6 |
| R3 | M3, M4, M5 | That "doubled", the Song master, the solo rule and the take heard alone all reach the audio thread only as an ordinary snapshot. The master at rest gives the same samples. **Done 2026-12-13: safe for the audio thread** (`docs/realtime-rules.md` section 3.7; no audio-thread file changed). Required, message thread: `Studio::Impl::exportMix` calls `endAudition()` before it takes the snapshot, or an export begun while a take is heard alone writes that take alone. For the views: the Song master does not reach MIDI tracks and the mixer must say so; `Arrange::songFiles()` opens every file in `media/` each time it is asked, so the browser asks when it opens and after a take, never on a tick. Small, when the files are next open: a take heard alone on a track whose heard take is not doubled is not centred (`rebuild` asks `Project::isDoubled`, which goes by the clips that are not muted); `Project::set` lets a bus's `source` be set to `dry` |
| R4 | V3, V6 | One reader for each track's peak |
| R5 | V1 (with plugin-host) | The plugin's view in the lower zone: one visible place in the window, hidden before anything of ours covers it, taken off before the window's peer goes. **Done 2026-12-13 (plugin-host, by reading `235ca89` and `271ca7e` with `PluginScreen.*`, `EffectsPanel.*`, `LowerZone.*`, `StudioView.*`, `StudioBrowser.*` and JUCE's drag code; nothing built, nothing run, no code changed): the three rules hold in the Studio as built, with one way round them (1).** What holds: the place keeps its covers by reason (`PluginScreen::covers`), so a sheet and a drag overlap rightly, and every end of a drag (a drop, Escape, the button let go anywhere, the dragged row gone) deletes JUCE's drag picture, whose destructor is what calls `dragOperationEnded` (after a drop, up to 0.2 s later). The place begins 32 px under the zone bar's foot and the plugin is clipped to it; a dragged divider, maximise and a resized window take the view out in the call that moves the place and bring it back 180 ms after the last change. Effects tab or zone closed: the editor is handed back; Studio tab not in front: kept, hidden; never two host views in sight (`liveOne`). A host view is hidden, not removed, until its place goes. A plugin that changes its own size while the zone is maximised or at a dragged height leaves the zone's height alone: centred where it is smaller, bars where it is larger; one that can be resized is fitted again. Comes out of it: (1) **ux-designer:** with the help line hidden the floating tips are drawn inside the window (`TooltipWindow (this, 700)`, `MainComponent.cpp`), so under a live plugin, on the Stage as well: the tips of the panel's folded effects open sideways onto the plugin. `Design/03-stage.md` S5 already says a tip that is needed is a desktop window; (2) **studio-features, small:** `EffectsPanel::setOpen (false)` hides the panel before it tells the place, so a picture of the plugin is taken (41 to 120 ms on the message thread by the Stage's figures) and thrown away each time the Effects tab or the zone closes: give the effect up first (`setEffect (nullptr, {})` before `setVisible (false)`, in `tellPlace` too); (3) **studio-features, small:** `StudioView`'s `effects.onHeight` asks `effects.describe()`, the test copy's whole dump with the place's, for one flag; (4) later: an effect whose height differs from the panel's goes live, is taken out as the panel takes its height, and comes back 180 ms later, because the height is known only once the editor is made; (5) the keyboard does not go back to the plugin after a drop, and is not meant to: the press on the browser's row took it, as any press on Live Room's own ground does; what the place sees to is that the keyboard leaves the plugin's view before that view is hidden; (6) words: `PluginPlace.h` says covers are "counted by reason", but a reason covers once however often it is given and one `uncover` takes it off (the test placeholder counts repeats, the real place does not); `LowerZone.*` still speaks of the panel's grip under the bar. **Not checked:** a real drag (the test driver calls the target and `dragOperationEnded` itself, so Escape and the 0.2 s are read, not seen; `Tests/studio_browser.py` proves the panel's flag, not that the view left the window); Command keys while a plugin's view has the keyboard, with Cut, Copy and Paste now in the Edit menu; `Tests/plugin_effects.py` since the panel moved into the zone (it is in section 2's full set) |

Reviews are by reading the change and the builder's figures. Nothing is rerun unless a figure looks wrong.

## 5. Left out of stage 4

Not drawn, not built:

- From the specs: input monitoring (I), Range, Pencil and Eraser, solo-safe, automation modes, track notes, tap tempo in the Studio, the musical key, import, the browser's Finder tab and preview, the audio clip view, narrow strips, a strip for a MIDI track, dragging an effect to another strip or to reorder, the device chain with presets and settings lists, effect delay read-out, export formats, the settings preview, a folder fader.
- **Dragging a time range in an empty lane** (`05-studio.md` 5.2, zone 9, and Cmd T "at both ends"). It has no row in the status table and no model behind it (it is the Range tool's selection). The ux-designer is asked to mark it Left out, or to ask for it as a step of its own.
- Paste into another song.
- A level for each take (K3's cost).
- Any migration of older songs (the owner's answer 2, section 1.1).
- The live "played side alone" rule for a doubled recording through one output (1.4).
- The centre for recorded tracks' pans while the Main mix plays from one output (1.1).
- The phone: Record take's target words and anything else on the page (stage 5). `bandRecord` records the band, as now.

## 6. Risks

- **`StudioView` is rebuilt while everything stands on it.** V1 is the one step every view step waits for. It keeps the existing panes working inside the new frame so that each later step replaces one part.
- **Lane M is the narrow place:** five steps in a row through `Studio.cpp`. They are ordered so that what the first view steps need (M1, M2) comes first.
- **Every picture test of the Studio changes.** The older ones (`studio_tracks`, `studio_text_fit`, `studio_effects_panel`, `one_home`'s Studio part) are brought up to date by the step that changes what they look at, not left for the end.
- **K3 is a rule a user cannot see.** The inspector's "Recorded at" row is the only place it shows. The beginner-advocate should be asked about it by name.
- **Older songs change balance** by whatever their players' Main mix faders said, since nothing is migrated (accepted by the owner: there are none to speak of).
- **Not known until M2 is tried:** whether a snapshot swap during capture is as harmless as it reads.

## 7. Questions for the owner

Answered 2026-12-13 (4: no objection, so it stands as built). Each keeps its question, so the reasoning stays on record.

1. **A band's tracks follow the room from take to take until the Song mixer touches them (K3).** The simpler rule is "only when the track is first made", but then take 2 plays back with take 1's balance. Is K3 right?
   - **Decided (owner, 2026-12-13): yes.** At each band take a wet track picks up the player's current Main mix level and pan again, as long as its level and pan are still the ones it last took. Once the Song mixer has touched the track, its own setting wins. Built in M1.
2. **Existing dry tracks are given today's level too on migration,** so an unmuted one does not jump; only new dry tracks are at 0 dB, centre. The designer's reading (2c, point a) was the other way.
   - **Decided (owner, 2026-12-13): no migration at all.** "There are no old songs, I don't care." The migration, the `.before-own-levels` copy and the fold are dropped. An older song opens with its tracks' own stored level and pan and nothing more. Dry tracks are made at 0 dB and the centre. MIDI tracks stay live. `format="2"` is not written: nothing needs it. Section 1.1 says what this means for a song from before.
3. **Record take is one rule on every tab:** with a track left armed in the Studio, R on the Stage records that track and the button says "1 track". The other way is that the Stage and Mixes always record the band.
   - **Decided (owner, 2026-12-13): the other way.** "Record from the stage should always record all armed members in the stage as a 'Full Band recording'. Added tracks from the studio should not be recorded with stage recording since they are not part of the band itself." R and Record take on the Stage, the Mixes tab and the phone always mean `recordBand()`, whatever is armed in the Studio; only the Studio's own Record take names a target and records the armed tracks. Section 1.3 is corrected; it is **M2's** to build (and step S's for the Stage and Mixes toolbars), not M1's.
4. **Through one Main mix output a panned recording is up to 6 dB quieter.** Accept, or ask for the centre there (message-thread work, later).
   - **Accepted as it is (the owner was asked and did not object, 2026-12-13).** Built as the plan had it. `docs/architecture.md` section 3 records it as a known consequence.
5. **After the redesign is installed, going back to an older build plays migrated songs with the player's level applied twice.** A copy of each song as it was is kept beside it. Enough?
   - **Falls away with the migration (answer 2):** nothing is migrated and no copy is kept. What is left of it: an older build plays a song recorded after M1 with the player's level applied twice, until the newer build is back (section 1.1).
