# Live Room architecture

Written from the code as it stood on 2026-12-07 (commit `d4bf58f`, plus uncommitted work by other sessions). Sections 2 and 3 were brought up to date on 2026-12-08 for pan, mute in a mix and the two new meters (commit `c391ae0`, plan `docs/mixes-headroom-plan.md`). Section 4.1 (places in the room) was added on 2026-12-08 with the review of commit `e25343d`. Where something could not be confirmed from the code it says "not verified". Read `docs/realtime-rules.md` before touching anything that runs on the audio thread, and `docs/protocol.md` before touching the phone server.

## 1. Processes and threads

One macOS process (`Source/Main.cpp`, `LiveRoomApplication`). A second process is allowed only when `LIVEROOM_DATA_DIR` is set (`moreThanOneInstanceAllowed`): that is a test copy.

| Thread | Where | What it does |
|---|---|---|
| Message thread | JUCE | All UI, all `Engine` and `studio::Studio` state, graph wiring, plugin loading and state, saving. The only thread that may touch `Engine::members`, the `Project` ValueTree or a plugin's parameters/state. |
| Audio device callback | `studio::Timeline::audioDeviceIOCallbackWithContext` (`Studio/Timeline.cpp`) | Registered with `Engine::deviceManager` in `Engine::Engine`. Splits the device block at exact sample events (`Timeline::makeBlocks`) and calls the `AudioProcessorPlayer`, which runs the `AudioProcessorGraph`. In a test copy with `LIVEROOM_PROBE` set, `LiveProbe` (`Studio/Probe.h`) wraps it. |
| Second device's audio thread | `SecondInput` (`SecondInput.h`) | Its own `AudioDeviceManager`; writes a ring buffer that `SecondInputNode` reads on the main audio thread. |
| MIDI input thread(s) | CoreMIDI via JUCE | Calls `player` (its `MidiMessageCollector`), `MidiLog`, `DrumHits`, `HatTrace`, `MidiRouter` (all registered in `Engine::Engine`). |
| "Live Room studio loader" | `Timeline::run` | Loads audio file chunks ahead of the playhead (`keepLoaded`, `readAheadSeconds` = 4 s), forwards `go()` commands once their audio is loaded, frees retired objects (`collect`). Wakes every 20 ms. |
| "Live Room studio recorder" | `Studio::Impl::Recording::run` | One per recording pass. Drains every `CaptureSink`/`MidiSink` to WAV/text files, flushes headers every ~2 s. |
| "Live Room studio export" | `Studio::Impl::Export::run` | Runs the graph offline (`Timeline::renderOffline`) faster than real time. |
| "Live Room recorder" | `Engine::recordThread` (`TimeSliceThread`) | The older direct-to-WAV recorder (`Engine::startRecording`: `Mix.wav` plus one file per member). |
| "Live Room remote" + pool of 8 | `Remote::run`, `Remote::pool` | Accepts HTTP connections, one pool job per connection. See `docs/protocol.md`. |
| "Studio peaks" pool of 2 | `Studio/Peaks.h` | Builds waveform pictures. |
| Preset indexer | `superior::startIndexingPresets` (`Thread::launch`) | Reads Superior Drummer/EZdrummer kit preset files once. |
| JUCE `NetworkServiceDiscovery` | `Remote::advertiser`, `Remote::rooms` | UDP room announcements (port 8749). |

Message-thread timers: `MainComponent::timerCallback` at 30 Hz (meters via `Engine::updateMeters`, `followPluginAmps` every 6th tick, `Engine::saveIfDirty` every 90th tick, about 3 s); `Engine::DeviceWatch` every 2 s (`Engine::watchDevice`: reopens the chosen interface, closes stand-in devices, detects stalls via `Timeline::blocksMade`); `Engine::timerCallback` at 30 ms only while scanning plugins; `Remote::timerCallback` at 10 Hz (rebuilds the phone state JSON); `Studio::Impl::timerCallback` at 50 ms (autosave, effect state, `graphLatency`, track gains/latency, export progress); `StudioView` at 30 Hz; `PeakStore` at 100 ms; `DrumNotesPanel` at 30 Hz.

## 2. The audio graph

Built in `Engine::Engine` and rewired on the message thread by `Engine::rewire(Member&)` and `Engine::updateMixer()`. Fixed nodes: `audioIn`, `audioOut`, `midiIn`, `master` (`MasterProcessor`), `secondIn` (`SecondInputNode`), `studioMix` (`studio::StudioMix`). `graph.setPlayHead(&transport)`.

Per member (every instrument or microphone is a `Member`, see section 4):

```
audioIn ch (or secondIn ch for inputs >= Engine::secondInputBase = 1000)
   -> feedNode   studio::MemberFeed   (mono in; MIDI from midiIn or the member's MidiRoute)
   -> pluginNode the hosted VST3     (effect: feed ch 0-1 -> plugin ins; instrument: MIDI only)
   -> gainNode   GainProcessor       (in 0-1; out "Out" 0-1 and "Send" 2-3)
        out 0-1 -> master in 0-1                                   (Main mix: after the member's volume and Main mix pan)
        out 2-3 -> master in firstSendChannel + slot*2 (+0,+1)     (sends to the players' mixes: before that volume and pan, after mute)
   tapNode OutputTap  <- every plugin output pair, when the plugin has more than one pair (drum plugins)
```

- No plugin assigned (`! m.plugin`): feed 0-1 goes straight to gain ("heard clean"). Plugin assigned but still loading or failed: silent.
- Mono plugin output (1 channel) feeds both gain inputs. Multi-pair instruments: every pair is summed into gain 0-1 so the whole kit is heard, and also wired to `OutputTap` for per-pair recording.
- Stereo pair inputs (`Member::takesPair()`: audio sources and drums with `moduleSound`): `inputChannel` and `inputRight` go straight to gain 0/1, bypassing the feed and plugin (`hearsModule()`). The Studio does not record these through the feed.
- `studioMix` out 0-1 -> master in 0-1 and -> master send slot `Engine::studioSlot` (= `maxSlots - 1` = 23).
- `MemberFeed` passes input and MIDI through unchanged when idle; while the timeline rolls it can replace live MIDI with the member's MIDI track (section 7), and it hosts the dry/MIDI recording taps. It also applies velocity curves (`VelocityTable`) and the hi-hat pedal table (`HatPedalTable`) to all MIDI before the plugin (`MemberFeed::shapeVelocities`).

`GainProcessor::processBlock` order (keep it: section 3 depends on it):

1. `wetSink` tap: after the plugin, before any volume or pan. This is what a take records.
2. Track trim (`setTrim`: the volume and pan of a MIDI track playing through this member).
3. Copy to the send channels 2-3 through the mute gate (`gate`, 30 ms), and that copy's own peak (`sendPeak`, read with `readSendPeak`): what the players' mixes are given.
4. The Main mix volume and pan on 0-1: one gain for each side (`gainL`, `gainR`, set together by `setGain (left, right)`), each ramped over 30 ms by its own `SmoothedValue`; mute drives both to 0. At the centre the two gains are the same number.
5. Peak meter (`peak`, read with `readPeak`): after the volume and pan.
6. `tap` (old recorder) and `stemSink` (export): after the volume and pan.

The stage does no pan arithmetic. `Engine::pushMainGain` works out the two gains on the message thread (`Engine::mainSides`) and hands them over as two atomics.

## 3. The mix model

Constants (`Engine.h`): `maxSlots = 24` mixer slots, `maxMixes = 8` monitor mixes, `MasterProcessor::ceiling = 0.891` (-1 dBFS).

**Slots.** Each member gets a slot from `Engine::freeSlot()` (0..22). Slot 23 is the Studio. A member with slot -1 (mixer full) is in the main mix but in no monitor mix.

**Every channel has one setting per mix.** In the Main mix: a volume (`gainDb`) and a pan (`pan`). In each player's mix: a level, a pan and a mute of its own (`Member::Send`, below). Nothing a player sets in their own mix changes the Main mix or anyone else's ears, and the Main mix volume and pan never reach a player's mix of the live sound. "Muted for everyone" (`Member::muted`, and standby) is the one setting that silences a channel in every mix.

**Pan law** (`Source/PanLaw.h`, `panSides`): `left = min (1, 1 - pan)`, `right = min (1, 1 + pan)`, pan from -1 (left) through 0 to +1 (right). One function for the Studio's tracks (`sideGains` in `Timeline.cpp`), the Main mix (`Engine::mainSides`) and every send (`Engine::sendSides`). Every channel is a stereo pair by the time it reaches the volume stage, so for a mono instrument the law places it and for a stereo plugin it is a balance (fully left drops the right side; it is not folded into the left). Decisions and reasons:
- Centre is exactly 1 on both sides, so a centred channel has, bit for bit, the gain it had before there was a pan. No saved band, scene or take changes level. (`--test-mix` checks this with `memcmp` from -70 to +12 dB.)
- No pan makes a side louder, so a pan cannot push a mix into its limiter.
- Trade-off, accepted: a mono instrument panned hard to one side is about 3 dB quieter through speakers than at the centre (the textbook constant-power law would keep it level but turn every centred channel down 3 dB). This puts stability and "nothing changed for a band that never pans" ahead of convention.
- All pan arithmetic happens on the message thread. The audio thread is handed a gain for each side and only ramps it (`docs/realtime-rules.md` section 3).

**Main mix** (`MasterProcessor::processBlock`, output channels 0-1):
1. Sum of every `GainProcessor` out 0-1 (after the member's volume `Member::gainDb`, its Main mix pan `Member::pan` and mute) plus `StudioMix`.
2. Master volume (`Engine::setMasterDb` -> `MasterProcessor::setGain`, 30 ms smoothing).
3. Click added after the master volume (so it stays audible), delayed by `transport.clickDelay` (graph latency) through `clickLine`.
4. Non-finite samples replaced by silence; peak limiter: instant attack to the ceiling, ~120 ms release (`envelope`).
5. `tap` (old recorder) and `mixSink` (Studio export, test capture) take the stereo result.
6. If `Engine::mainOutput` is a single output, it is folded to mono (`setMainMono`).

**Monitor mixes** (the players' mixes; output channels `firstMixChannel + mix*2`): one per band member who owns no other member (`ownerId == 0`), the first 8 in `members` order (`Engine::updateMixer` sets `Member::mixIndex`). For each active mix: for every slot, the left side of its send signal times `sendTargets[mix][slot][left]` and the right side times `sendTargets[mix][slot][right]` (each ramped across the block; a slot whose four gains, old and new, are all 0 is skipped), summed; times the mix level (`mixLevelDb`); folded to mono if its output is a single channel; plus the click if `mixClick`; then its own NaN guard and limiter. The limiter's lowest gain since the last read is kept per mix (`mixReductions`, `readMixReduction`). **Master volume does not affect monitor mixes; a member's own volume and Main mix pan (`gainDb`, `pan`) do not affect sends; "muted for everyone" does.**

**Sends** live on the listener: `Member::sends` maps instrument id -> `Member::Send { db, pan, muted }` (absent = 0 dB, centre, not muted, so a new instrument is heard at unity in every mix). `muted` is "mute in this mix": silent in that listener's mix only. `Engine::updateMixer` turns each into the two gains (`sendSides`: level times `panSides`, or 0 and 0 when muted in that mix) and stores them with `MasterProcessor::setSend (mix, slot, left, right)`. The Studio's slot uses `Engine::studioChannelId = -2`; it is a finished stereo mix, so it has a level and a mute but no pan (`setSendPan` refuses it, `setSend` and `readMember` force 0). Setters: `setSendDb`, `setSendPan`, `setSendMuted`, and `setSend` for all three at once (Copy mix from and its undo, `MixerPanel::copyMix`). None of them sends a change message.

**Remembered between people.** `setSendDb`, `setSendPan` and `setSend` also record the level and the pan in `metLevels` keyed `"listenerUid|sourceUid"` (`Met { db, pan }`, saved to `levels.xml`), and `recallLevels` restores both when the same two people share a room again. A mute is never remembered there, so nobody returns silenced in someone else's ears. A saved player's own mix (`members.xml`) does keep its mutes: they come back hearing what they heard.

**A mix on a single output is mono.** `Engine::mainIsMono()` and `mixIsMono (owner)`: the output code is a single output, so both sides are averaged (`mainMono`, `mixMono`). A pan there would only be a hidden volume, so the engine uses the centre for every channel of that mix (`mainSides` / `sendSides` with `monoOutput`), keeps the stored pans, and applies them again when a stereo pair is chosen. `updateMixer` pushes every member's Main mix gains on each call for this reason (the Main mix may have moved between a single output and a pair). Known consequence, not yet decided otherwise: while the Main mix plays from a single output, everything that follows the Main mix pan (below) is centred too, including an export made then.

**Meters** (`Engine::updateMeters`, 30 Hz, message thread, the only reader):

| Value | Taken | For |
|---|---|---|
| `Member::level` (`GainProcessor::readPeak`) | after the Main mix volume and pan | the channel's meter in the Main mix |
| `Member::sendLevel` (`readSendPeak`) | on the send copy: before the Main mix volume and pan, after "muted for everyone" | the channel's meter in a player's mix (a channel turned down in the room still shows) |
| `Member::mixMeter` (`readMixPeak`) | a player's mix after its limiter | the mix's own meter |
| `Member::mixLimiterDb` (`readMixReduction`) | that mix's limiter, dB of reduction | the mix's own limiter light |
| `Engine::masterLevel`, `limiterDb` | the Main mix after its limiter | the shell's Output meter and Lim |

`sendLevel` is one value per channel, before any listener's level, pan or mute in a mix: it shows that the channel is arriving, not how loud one listener has it.

**What the Main mix volume and pan reach, and what a player's mix settings reach:**

| | Main mix volume and pan | A player's level, pan, mute in their mix |
|---|---|---|
| A take on disk (wet, dry, MIDI, a plugin's separate outputs) | No. Taken before any volume or pan (`wetSink`, `drySink`, `midiSink`, `OutputTap`) | No |
| Live sound in the Main mix | Yes | No |
| Live sound in a player's mix | No | Yes, that player's only |
| A recorded audio track playing back | Yes: `TrackState::mainGainL/R` (each side's gain, refreshed every 50 ms by `Studio::Impl::setMainGainOf`), with the track's own volume and pan on top | Only as part of the song channel (slot 23): one level and mute per listener for all Studio audio, which arrives already placed by the Main mix |
| A MIDI track playing through the member's plugin | Yes (it passes through the member's `GainProcessor`) | Yes, like the live instrument |
| Exported mix and stems (`mixSink`, `TrackState::stem`, `stemSink`) | Yes: a stem is the track as it sits in the Main mix (its own volume and pan times the player's Main mix volume and pan; taken before any bus it feeds, the master volume and the limiter) | No |
| The old recorder's `Mix.wav` and per-member files (`tap`) | Yes | No |

So "every take is kept wet, dry and as MIDI" is untouched by pan: the files in `media/` are before volume and pan, and only renderings of the mix (playback, export, the old recorder) carry them.

**Saving.** `pan` on the `Member` element; `pan` and `muted` on each `Send`; `pan` on each `Level` in `levels.xml`. Each is written only when it is not the centre / is muted, and an absent attribute reads as centre and not muted, so files from before pan load unchanged and need no version mark. Scenes and saved players hold the band as `writeMember` writes it, so they carry pans and mutes in a mix. A scene saved before pan existed therefore recalls every pan to the centre and clears every mute in a mix, the same way it recalls its levels over whatever was set since (a scene is the whole mix; pan changes are ramped, so the recall does not click).

**Outputs.** An output code (`Engine::outputChoices`): `-1` off, `0..n-1` a single output (mix folded to mono), `Engine::stereoOutput (1000) + n` the pair `2n+1, 2n+2`. `mainOutput` defaults to outputs 1-2. `Member::mixOutput` defaults to -1 (off); a mix is active only when its output is set. `updateMixer` rewires master -> `audioOut` only when the routing string changes. Two mixes on the same output are summed; `Engine::sharersOf` reports this for the UI. There is no fixed assignment of interface outputs to people: whatever the user picks.

## 4. Members, instruments, standby

`struct Member` (`Engine.h`) is one instrument or microphone, not one person. A person is a `Member` with `ownerId == 0`; their extra instruments, microphone (`type == vocals && ! source`) and audio sources (`source == true`, type vocals) are `Member`s with `ownerId` = the person's id, made by `Engine::attach`. `Engine::instrumentsOf(owner)` = owner (unless a voice) plus non-vocal attachments; `micOf` finds the microphone.

**Standby.** Only one instrument per person sounds: `Member::activeId` on the owner (`-1` = all off). `Engine::updateStandby` sets `standby` on the others; `applyMute` mutes `muted || standby` in the `GainProcessor`. Microphones and sources never go on standby. Plugins stay loaded.

Identity: `id` (session number, reused in scenes) and `uid` (UUID, stable across save/restore; used by Studio tracks as `member` and by `metLevels`). Saved members live in `members.xml` (`Engine::saveMember`, `addSavedMember`). Drum-specific state on a member: `velocityCurves`, `hatPedal`, `kitPads`, `drumAt` (saved with the member, never in scenes); `seenDrums`/`hatNotes` (not saved). See `Engine::syncDrumSettings` and `SuperiorState.cpp`, `DrumNotes.cpp`.

### 4.1 Places in the room

The photoreal Stage's phase 2, engine part (commit `e25343d`, reviewed 2026-12-08; plan `docs/stage-photoreal-plan.md` 1.3 to 1.8, design `Design/03-stage.md` P5, P6, P16). The room picture is still the old one, drawn from `Member::pos`; the compositor that draws from places is not built. Until it is, this must not be installed for the band: Stands at would move nothing they can see.

**To change (owner's decision, 2026-12-09; plan section 8, not built).** The wide view of 14 places is dropped for a small room with a home view and a camera per place. What that does to this section:

- **The table is replaced, the rules are not.** About seven places (the drum riser and six floor places; the owner settles six or seven), in a new room with a new id. Places stop having an instrument kind: the riser takes a drummer and only a drummer, a floor place takes anyone else. So `Station::kind` becomes a list of the kinds of player a place takes (`takes`), `stage::accepts` becomes a lookup, and `singerFallback` goes (a singer's order of preference covers every floor place). `seat`, `firstFree`, `check`, `move`, `seatEveryone`, `setStation`, undo, the notice, scenes and saved players stay as written below.
- **The migration rule stays; it must run on the new table.** The band's own session has no `stageRoom` yet, so it is migrated once, from the old free positions, by whichever table the installed build carries. Sides still work: left arm -1, right arm +1, the riser 0; a player who stood in the middle finds no middle floor place and falls through to their order, which `seat` already does. **No build with the 14-place table is to be installed.**
- **Found while reading, to tidy later:** a session saved for another room has its stations dropped at load, which makes every player look like one from before places, so they are seated by the side of their old `x`. That is right while `x` is what the old room shows. When `x` and `y` stop being written (see "In the files"), such a session must be seated by the order instead.
- **Changed again the same evening: the room is to be drawn live in 3D (plan section 9, not built).** The pictures-and-layers compositor (`stage::Art`) is to be replaced by a real-time engine behind one interface (`stage::Live`), with a camera that moves between views and a close-up of each pedal whose knobs set the plugin's parameters. For this section: eight places (the drum riser and seven floor places); nothing about places, seating, moving or the files changes; the engine gains message-thread calls to read and set a plugin's parameters by name for the Stage (plan 9.5), which follow `followPluginAmps`' pattern and add no audio-thread code. The engine's render thread reads no `Engine` or `Member` state: the message thread hands it a plain description of the scene.
- **Which view the room shows is not band data.** It follows the selected player (plan 8.4) and is worked out in the Stage from state it already has. Nothing about it is stored in the session, `stage-view.xml` or `/state`, and the engine does not know it. Loading and dropping what a view needs is the Stage's own render thread (plan 9.3; `stage::Art`'s low-priority thread while the compositor lasts); the audio thread reads none of it.

**The one stored thing.** `Member::station` on a player (`ownerId == 0`): a place id (`"s3"`, `"d1"`), or empty for "not in the room". Always empty on an instrument. **It is only a picture.** No node, connection, gain, send, slot, mix index, take or phone command depends on it, the audio thread never reads it, and a player who is not in the room plays, hears and is recorded exactly as one who is. Adding a player is never refused because the room is full.

**The rules are pure functions** in `Source/StagePlaces.h/.cpp` (`namespace stage`): no `Engine`, no `Member`, no pictures. The engine hands them the band as a list of `stage::Player` and stores what comes back, so the rules are tested by table with no window (`--test-places`, section 10).

| | |
|---|---|
| `stage::plan()` | The room's table: 14 places (`d1 d2` drum, `k1 k2` keys, `s1..s6` guitar and bass, `v1..v4` singer), their names, kinds, side across the picture, the orders of preference (drums, keys, guitar, bass, vocals) and the singer's fallback order. Room id `woodroom-a`. |
| `Engine::stationKind` | The kind of place a player needs, from everything they have: a kit, else a keyboard, else a guitar or bass, else a singer. Audio sources do not count. `bassFirst`: their first guitar or bass is a bass (it has its own order). |
| `stage::seat` | Seats the whole band, changing as little as it can. 1: a player keeps a place that exists, takes their kind, and that nobody earlier in `members` holds. 2: everyone else, in `members` order, takes the first free place in their order of preference; a singer with no singer place free takes the first free place in the fallback order (every place has a microphone); none free: not in the room. Nobody is ever moved off a place to make room. |
| `stage::check` / `move` | Stands at. A free place of their kind: they move. A taken one: the two swap, if the other player could stand at the mover's place (`otherCannotSwap` if not). A mover who is not in the room takes the place and the other is then not in the room. `wrongKind`, `unknownPlace`, `same`. |

**The table is copied into code** from `art/stage/room.json` until the stage-artist's `Assets/stage/stage.json` exists (plan 2.5); then `stage::plan()` reads it. Until then a change to the room's places must be made in both. `Tests/stage_places.py` fails if they differ (ids, names, kinds, orders, and each place's side worked out from where its spots stand).

**The live room's pure parts** (2026-12-10, built, not used by the app yet; `namespace stage::scene`, message thread, no `Engine`). `stage::eightPlaces()` is the new table beside `plan()`, with `Station::takes`. `Source/StageCamera`: a point of the room to the room area and back, the safe area in points, the lens that keeps a rig whole (the same rule as `StageLivePath.h`'s `fitLens`; one of the two is to go). `Source/StageScene`: what stands on each spot for a band, the boxes a view keeps, picking, the strip's order. `Source/StageLabels`: the names and values over a pedal. Tables: `Tests/stage_scene.py`, `Tests/stage_places.py tables`.

**When seating runs.** `Engine::seatEveryone` is the first thing `Engine::touch()` does, so every change to the band reseats (a player who was not in the room takes a place the moment one comes free; a singer who takes a guitar moves to a guitar place). It is cheap (a few short lists, message thread) and changes nothing when nothing needs changing. **Rule: code that builds or reads several `Member`s before the band is whole must hold seating** (`++seatingHeld` ... `--seatingHeld`, then `touch()`), because `readMember` reaches `touch()` through `assignPlugin` and a half-made band seats wrongly. Held today in `applyBandXml`, `attach` (the new instrument is a player of its own for a moment) and `addSavedMember` (added in the review: without it a saved singer was seated before their guitar arrived, then moved, and a player saved before places was seated by side instead of by the order).

**Moving.** `Engine::setStation` (Stands at; `canSetStation` for the menu). It sets `dirty` and sends a change message but does not call `touch()`: `updateBackline` reads only `pos` and the amp fields, `updateMixer` reads nothing a move changes, so skipping them is correct, and it means a move does not even re-store an atomic the audio thread reads. That is why moving is allowed while a take is recorded. `standAtIfFree` is the Add player sheet's wish (no undo, no swap); `wouldStandAt` is the sheet's reading of where a new player would go.

**Undo** (`canUndoMove`, `undoMove`, `undoMoveName`; Cmd Z on the Stage tab only, where the Studio's undo never applied). A list of the last 50 moves, but only the most recent can be taken back, and only while the two players it names still stand where it left them and the place it came from is still free. Decision: this is enough. A move changes nothing but a picture and is redone in one click, so a full undo history that survives band changes is not worth its states. Known limits, accepted: a move that can no longer be taken back blocks the ones before it until the next move; after a move that put another player out of the room, undo is not offered if that player was seated elsewhere at once.

**What the engine says.** "*Ben* now stands at *Front left*." (`Engine::notice`, 5 s) when seating puts someone already in the band at a place without them being moved there: a player who was not in the room, or a change of kind. Never for a move made on purpose, a newcomer, or at load.

**In the files.** `station` on each player's element (written also when empty: its absence marks a band from before places), in `session.xml`, in scenes and in `members.xml`. `stageRoom` on the root of `session.xml` and on every `Band`. A session whose `stageRoom` is another room has its stations dropped at load and is seated again. `x`, `y`, `ampX` and `ampSide` are still written as before (the old room still draws from them), so **the installed older build reads a session written by this one and loses nothing**: it ignores the two new attributes, everyone stands where they stood, and when it saves it writes a file without them, which this build then migrates again. Keep writing them until one release after the redesign is installed for good.

**A band from before places** (no `stageRoom`): each player has `stationKnown == false` until first seated, and `stage::seat` gives them, in `members` order, the first free place of their kind in their order of preference **on the side of the room they stood on** (old `x` below 0.40 left, above 0.60 right, else the middle), failing that one in the middle, failing that the normal order. The booth is never taken by side. **Drummers are not seated by side** (changed in the review): the first takes the Drum riser wherever they stood, because a band's only drummer who had been dragged left would otherwise be put at the Second kit, which has no kit of its own, beside an empty riser. Decision and trade-off: the plan (1.8) asked for the nearest place to the old position, which needs each place's point in the old picture from a `stage.json` that does not exist. Sides need no such table, keep left left and right right, and within a side follow the owner's orders (guitar at Front left, bass at Front right). What is lost is depth (front or back row is not kept) and exactness near the thresholds: a guitarist at 0.41 goes to Front middle, at 0.39 to Front left. It runs once per band and Stands at corrects it in a click, so this is accepted and the nearest-point rule is dropped, not postponed. On a copy of the band's own session it gave Yash (x 0.35) Front left, John (0.81) Front right, Mason (0.50) the Drum riser.

**The one-time backup.** The first time a session from before places is about to be written, `Engine::save` copies it to `session.xml.before-stations` first (`stationBackupDue`, set in `load`). The copy is made under `session.xml.before-stations.part`, read back and compared, and only then renamed, so the backup's name never holds half a file. **No backup, no write:** if the copy cannot be made, `session.xml` is left untouched (also by the save at quit) and the save is tried again at the next one (about every 3 s while the band is marked changed); `audio.xml` and `levels.xml` are still written. While it waits the band is not turned into XML at all, so the retries do not ask every plugin for its state every few seconds while the band plays. A backup that already exists is never replaced, so it stays the oldest one (after the older build has been run again in between, the second migration makes no second backup; nothing is lost by that, since the older build's file is fully readable). Not done, to consider: nothing tells the user while the backup cannot be made (a write that fails has never been reported either).

**Scenes: where a player stands belongs to the player, not the scene** (owner's decision, plan section 7). `recallScene` calls `applyBandXml` with `keepPlaces`: every player already in the band (same id and uid) keeps their place whatever the scene holds; a player the scene brings in takes the scene's place if nobody kept it, otherwise the order (a scene from before places: the order, never by side). Then one `seatEveryone`. A scene can still change a player's kind (it adds or removes their instruments); the seating rules then apply as for any change of kind. **Saved players** (`members.xml`): their saved place is a wish, taken if free, else the order.

**The singer's fallback**, and one consequence. Order: `s5 s1 s2 s6 s3 s4 k2 k1 d2 d1` (the guitar and bass places a band fills last come first; the drum places last). A singer who has fallen back to a guitar place is not moved off it when a guitarist arrives later, because nobody is moved without being moved; that guitarist can then be not in the room although fewer than six guitar and bass players are in the band. They are not stuck: Stands at lets them take the singer's place, and the singer is seated again elsewhere. Accepted: by seating alone it needs a fifth singer before it can happen (or a singer put at a guitar place on purpose).

**Threads.** Everything above runs on the message thread. `Member::station` is a `juce::String` and must stay there: the phone server reads it only in `Remote::describeBand` (message thread, 10 Hz), and HTTP threads serve the finished text.

**For when a second room exists** (not needed now): a scene's `Band` and `members.xml` are not checked against `stageRoom`, so a place id from another room is trusted if this room has the same id; `applyBandXml` should then drop stations of a `Band` whose `stageRoom` differs, as `load` does for the session.

## 5. Scenes and setlist

`Engine::Scene { name, band }` where `band` is `createBandXml("Band", false)` (the whole band without velocity curves, hat pedal or kit pads). `Engine::scenes` in order is the setlist; `currentScene` is the last recalled/saved. `recallScene` -> `applyBandXml`: removes members not in the scene, keeps running plugins that match (`readMember` only calls `setStateInformation` if state differs), loads others with `assignPlugin`. Scenes are stored inside `session.xml`. UI: `SetlistBar` (`MainComponent.h`). A recall does not move players about the room: their places are kept (`keepPlaces`, section 4.1).

## 6. Plugin hosting

- Formats (`Engine::Engine`): `VST3PluginFormat` and `AudioUnitPluginFormat`. `Engine::pluginChoices` offers VST3 only to members; Audio Units are only for Studio track effects (`Engine::effectChoices` returns every non-instrument plugin of either format).
- Choices per instrument (`pluginsFor`): guitar Nolly / Tone King, bass Darkglass, vocals Mantra, drums and keys Superior Drummer. Keys never default to it (owner, 2026-12-09): Add player gives Keys "Sound: Choose later", with the grey line "Live Room has no keyboard sound of its own yet. Choose a keyboard plugin in Player settings.", and the strip's "No sound chosen" takes over; Superior Drummer stays choosable for keys (pads from a keyboard still play it). Real keyboard instrument plugins in `pluginsFor` are a later plugin-host job. `anyPlugin` (advanced) adds other non-instrument VST3s for non-MIDI instruments.
- Scanning: `Engine::startScan` uses `PluginDirectoryScanner` with dead-man's-pedal file `crashed-plugins.txt`, one file per 30 ms timer tick on the message thread. Audio Units are scanned one per tick (`queueAudioUnits`, effects only, a deny list, skipped if a VST3 of the same name exists); the identifier being scanned is written to `audio-unit-being-scanned.txt` and blacklisted on next launch if the app died. Results in `plugins.xml`.
- Loading: `Engine::assignPlugin` -> `formatManager.createPluginInstanceAsync`; the callback (message thread) checks `loadSerial`, applies `pendingState`, sets the play head to `transport`, adds the node and rewires. `clearPlugin` calls `onBandChanging(id)` first so the Studio detaches taps.
- State: `Engine::writeMember` stores the `PluginDescription` XML and base64 `getStateInformation` per member in `session.xml`, scenes and `members.xml`. Superior Drummer's internal settings text is read and edited through `superior::read/write` (`SuperiorState.cpp`); Neural DSP preset files through `presets::` (`Presets.cpp`).
- Studio effects: `Studio::Impl::startEffect` / `syncEffects` / `makeReady` (stereo bus layout, `prepareToPlay` at the device rate/block). `sharedPlugin` makes sure a plugin is deleted on the message thread. State goes into the project's `FX` node (`keepEffectState`, every 3 s for open windows and on close). Device rate/block change -> `readyEffectsFor`.
- Plugin windows: `PluginWindow` (`Engine.cpp`), `EffectWindow` (`Studio.cpp`).

## 7. The Studio

`studio::Studio` (`Studio/Studio.h`, message thread, implemented by `Studio::Impl` in `Studio.cpp`) and `studio::Timeline` (`Studio/Timeline.h`, audio thread). The band's transport is the timeline: `Engine::setPlaying` calls `Studio::locate/play/stop`.

**Project file** (`Studio/Project.h`): a `ValueTree`, saved as `<data>/Projects/<song>/project.xml` with audio in `media/`. `Project::save` writes a temp file, reads it back, keeps the previous good file as `project.xml.bak`; `Studio::Impl::openFolder` falls back to the `.bak` and keeps the bad file as `project.xml.damaged`. Tree:

- `PROJECT` name, sampleRate, bpm, beatsPerBar, loopStart/End/On, nextId
  - `TRACK` id, name, kind (`audio` | `midi` | `folder`), colour, parent (folder id), member (Member uid), source (`wet` | `dry`), gainDb, pan, mute, solo, armed, height, open (folders), bus, master, output (bus id), pluginOut (output pair, from 1)
    - `CLIP` id, name, start, length, file, offset, gainDb, fadeIn, fadeOut, mute, take (take group), pass (BANDTAKE id)
      - `NOTE` / `CC` / `EVENT` (MIDI clips)
    - `AUTOMATION` parameter (`gain` | `pan`) -> `POINT` t, value
    - `FX` id, name, plugin (identifier string), state (base64), bypass
    - `SEND` to (bus id), gainDb
  - `MARKER` id, t, name
  - `BANDTAKE` id, name, start, length, when

All times are int64 samples at the project rate. Clips are windows onto files; edits never alter media. Buses: a track with `bus`; at most one `master` bus; up to `StudioMix::mostBuses = 16`. Song tabs, the open song and count-in are in `<data>/studio.xml` (`Impl::writeSettings`).

**Track kinds**: wet = the member's sound after their plugin, before their volume (`GainProcessor::wetSink`), stereo; dry = the bare interface input before the plugin (`MemberFeed::drySink`), mono, played back raw with only its own track effects, never through the live plugin; midi = what the member's MIDI device sent (`MemberFeed::midiSink`); pluginOut = one output pair of a multi-output plugin (`OutputTap::sinks`), made muted. `Impl::tracksFor` creates wet + dry (audio instruments) or wet + midi (drums, keys, instrument plugins); the second track starts muted.

**Recording** (`Impl::record`): for each armed track whose member is present, a `Take` with a `CaptureSink` (10 s of queue) or `MidiSink`, a WAV writer (24-bit; `wavWriter` never overwrites) and a latency `shift`: `graphDelay + deviceOut + deviceBlock`, plus `deviceIn` when the signal came through the input, plus the plugin's latency for wet. Taps are attached by storing pointers into the atomics, then `Timeline::go(Start{capture...})`. The recorder thread drains to disk; a journal (`recording.xml`, `recording-midi-N.txt`) allows `Impl::recover` after a crash. On stop, `finishRecording` waits for the capture tail, `detachTaps()` (null the atomics + `waitForAudioThread`), finishes files, then lays clips as one undo step (`layTake`, `layMidi`) with the file `offset` = shift. Punch: `setPunch`, two bars of run-up, 10 ms crossfade handles. Recording over clips creates take groups (`Project::chooseTake`).

**Band takes** (`Impl::recordBand`, also from the phone): records every non-standby member that has been given what plays it (the one rule, `playsInBandTake`, also behind `Studio::wouldRecordInBandTake` and the Stage's R lights; an instrument plugin with no MIDI device chosen, `Member::midiInput` empty, is left out: no wet, MIDI or separate-output track of it is made or armed, since nothing plays it and its input is not heard; so is anything else with no input chosen, `Member::inputChannel` < 0, with an amp or effect plugin or without: no wet or dry track, since nothing comes in; the exception is a drum kit heard as its module's own sound, `Member::hearsModule`, which comes in through its input pair and is recorded; a chosen device that is not connected now stays in the take. What is missing is one fact, `Impl::missing`, behind both the rule and the words for it, `Studio::notChosen`: "No input chosen", "No drum kit chosen" / "No keyboard chosen" / "No MIDI device chosen", the only place they are written; the Stage's rows, inspector and "Not being recorded" sentence and `nothingToRecord`, Record take's refusal, read them there), from position 0 after the count-in, into tracks inside the folder "Full Band Live Takes"; `Timeline::bandPass` silences existing tracks in that folder; the result becomes a `BANDTAKE` ("Take N") and arming is restored. Note: a band take records each member's wet + dry/MIDI tracks, not the main mix.

**Playback.** `Impl::rebuild` flattens the project into an immutable `Snapshot` (`TrackPlan`s with `ClipPlan`s, `MidiEvent`s, `EffectPlan`s, bus slots, curves) and hands it over with `Timeline::setSnapshot`. Triggered by any tree change (`AsyncUpdater`), a band change (`bandSignature`), effect load, device change. Tracks are omitted if the project rate differs from the device (`rateMatches`). `StudioMix::processBlock`: audio tracks -> their bus or the main mix (via the master bus if there is one), sends to buses, buses, then the master. Each audio track: clips read `TrackState::latency` samples ahead (effect latency of its own chain + its bus + master), effects processed with a try-lock on the plugin's callback lock, then gain/pan times `mainGainL/R` (the member's current Main mix volume and pan, a gain for each side; see section 3). Effects keep running after stop while `ringing` (until 0.4 s quiet or 30 s). MIDI tracks play through the member's plugin via `MemberFeed`, only while one of their clip spans is under the playhead and the track is audible and not armed; `endNotes` cleans up hanging notes. Studio audio reaches monitor mixes only through slot 23 (one send level per listener for all Studio audio); MIDI tracks follow that member's sends.

**Export** (`Impl::exportMix`): removes the timeline as the device callback, `graph.setNonRealtime(true)`, suspends plugins no track plays, renders on the export thread, writes mix and optional stems via `CaptureSink`s with `skip` = latency, then restores the device callback.

**Undo.** `Project::undo` (`UndoManager`, 200 transactions). Each user action starts with `Project::beginEdit`. `Studio::undo/redo` refuse while recording. Not undoable: `setEffectState`, arming during a band take.

## 8. Data on disk

`Engine::dataFolder()` = `~/Library/Application Support/LiveRoom`, or `$LIVEROOM_DATA_DIR` (test copy). Contents: `session.xml` (band, scenes, options), `session.xml.before-stations` (the session as it was before places in the room, copied once: section 4.1; beside the older `session.xml.before-velocity3`), `audio.xml` (device), `plugins.xml`, `crashed-plugins.txt`, `audio-units-scanned`, `audio-unit-being-scanned.txt`, `members.xml`, `levels.xml`, `picture_<id>.png`, `room.xml` (phone room name, id, salt, password hash), `studio.xml`, `Projects/`, `signing/` (deploy.sh keychain). The old direct recorder writes to `~/Music/Live Room/<date>` (`<data>/Recordings` in a test copy).

## 9. UI structure

`MainComponent` (`MainComponent.h/.cpp`) owns the `Engine` and the `Remote`, and has three tabs (`stageTab`, `mixerTab`, `studioTab`): Stage (`StagePanel` in `StagePanel.h/.cpp`: one Stage, no modes. Its own toolbar (Add player, scenes with the Next button, click, tempo, time signature, Tap, beat lights), the `RoomComponent`, and one marker per player in a lane along the front of the room (`placeMarkers`: as few lanes as hold every marker at 168 px or more: one, two, three...), joined to the player's gear by a thin leader; a marker is a header and a `ChannelStrip` in `Size::row` per instrument, status only (live light, name, meter, M), with a line under a row only for a problem. Player settings (the `Inspector` class, an `InspectorList`) is always at the right while the band has players, for the selected player; it is the one home of an instrument's State (Live / Standby), input, plugin and preset, and of where the player stands (Stands at, under the name: `StagePanel::standsAtRows` reads `Engine::canSetStation` for every row, `standAt` calls `Engine::setStation`; section 4.1). Its width is the panel's own, in `<data>/stage-view.xml`, never in the engine or `session.xml`; same `refresh()` / `tick()` rule and one `words` table as the Mixes tab; driven in tests by `do stagetab ...` through `MainComponent::testStage`), `MasterControls`, `RecordBandControl` (placed at the right end of the Stage's and the Mixer's toolbars), Mixes (`MixerPanel` in `MixerPanel.h/.cpp`, built from the shared `ChannelStrip` in `ChannelStrip.h/.cpp`: one mix at a time, each strip one level in that mix (no sections, no letters), every strip the same width (64 to 160 px, `layoutStrips`), a player's mix level pinned at the right (the Main mix has none: its level is the shell's Output), and in the toolbar More me, Copy mix from, Output / Hears through and Hears the click; "muted for everyone" on a plate leads to the Stage (`onShowOnStage`); `refresh()` only marks it stale and `tick()` at 30 Hz rebuilds when the band changes or fills values in place; its words are in one `words` table at the top of `MixerPanel.cpp`; driven in tests by `do mixertab ...` through `MainComponent::testMixer`), Studio (`studio::StudioView`, created on first open). Player settings on the Stage is an `InspectorList` (`InspectorList.h/.cpp`: a `ChannelStrip` panel in a viewport, with what each row's click and value do kept beside it); the Mixes tab has no inspector. The selection is handed between the two tabs by `MainComponent::showMixer`, which always opens the Mixes tab on the Main mix unless a player's Mix link (or "No headphones chosen", which then opens Hears through's menu) names that player's mix. Pop-ups: `RemotePanel` (address + QR, `makeQrCode`), `MidiMonitor`, `HatPedalPanel`, `DrumNotesPanel`, Audio Settings. Menu bar: `MenuBarModel` + `ApplicationCommandManager`. Design tokens: `namespace ui` at the top of `MainComponent.h` (colours, `ui::font`); `BandLook` (`LookAndFeel_V4`) in `Main.cpp`; Studio additions in `Studio/StudioLook.h`. Studio views: `SongTabs`, `TransportBar`, `Ruler`, `TrackHeader`/HeaderList, `Lanes`, `Arrange` (shared state), `PianoRoll`, `MixerPane` (`StudioMixer.*`), `StudioSheets` (export, settings, name), `PeakStore`.

## 10. Build and tests

- `CMakeLists.txt`: one target `LiveRoom`, C++20, JUCE in `third_party/JUCE`, `JUCE_PLUGINHOST_VST3=1`, `JUCE_PLUGINHOST_AU=1`, assets (including `Assets/remote.html`) as `BinaryData`.
- `build/`: the installed app's build. `./deploy.sh` builds it, stops only `dist/Live Room.app`, copies to `dist/`, signs with the local keychain, opens it and polls `localhost:8750/state`.
- `build-drums/`: the test copy build (`Tests/lr.py` default `APP`). Other folders (`build-review*`, `build-studio*`, `build-view`, `*-asan`, `*-tsan`) exist; their purpose is not documented in code (sanitizer builds, not verified).
- `Tests/lr.py`: `fresh_band()` copies the real `session.xml`, `plugins.xml`, `audio.xml`, `levels.xml` read-only into `$LIVEROOM_TEST_DIR/data` (default `$TMPDIR/liveroom-tests`). `start()` sets `LIVEROOM_DATA_DIR`, `LIVEROOM_STUDIO_SILENT=1` (`Timeline::muteOutput`), `LIVEROOM_TEST_STAND_IN=1` (may use whatever audio device is there), `LIVEROOM_TEST_NO_MIDI=1`, `LIVEROOM_REMOTE_PAGE=Assets/remote.html`; finds the port with `lsof` (127.0.0.1, from 8751); stops by PID. Helpers: `get`, `cmd`, `studio(do, ...)`, `play`, `sent`, `loudness`, `drummap`, `change`.
- Other variables: `LIVEROOM_TEST_APP`, `LIVEROOM_TEST_DROP_DEVICE`, `LIVEROOM_PROBE*` (`Probe.h`), `LIVEROOM_STUDIO_HEADROOM_MB`, `LIVEROOM_STUDIO_TEST`.
- `LIVEROOM_STUDIO_TEST=<folder>` (test copy only): `Source/Studio/StudioTest.cpp` `TestDriver` polls `<folder>/run.txt` every 50 ms and plays its lines as real mouse/key events into `StudioView` (`mouse`, `wheel`, `key`, `type`, `shot`, `dump`, `stats`, `do ...`), then writes `done.txt`.
- Places in the room: `python3 Tests/stage_places.py` (the rules by table through `--test-places <cases.json> <answers.json>`, test copies only, no window and no band; then a test copy started on `Tests/fixtures/stage_old_session.xml` through `lr.fixture_band`: migration, the backup and the backup that cannot be made, scenes, saved players with `Tests/fixtures/stage_old_members.xml`, Stands at, and the band's own session as `fresh_band` copies it). Driver words: `do engine station <player> <place>`, `undomove`, `places <file.json>`; `do stagetab standsat <player> [show | <place>]`, `sheet wish <place|none>`.
- Command-line aids in `Main.cpp`: `--test-limiter`, `--test-mix`, `--test-click`, `--test-midi-log` (no audio device), `--test-places`, `--screenshot`, `--select`, `--mixer`, `--studio`, `--scene`, `--set-param`, `--dump-params` and others.
