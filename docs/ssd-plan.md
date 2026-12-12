# A free drum plugin to recommend: the plan for Steven Slate Drums

Written by the architect on 2026-12-12 for the owner's request: "Let's plan to add full support for Steve slate drums". The reason: a free drum plugin to recommend with Live Room when it is released, so a band needs no paid plugins. `docs/nam-plan.md` is the guitar side of the same goal.

Nothing here is built. Nothing was downloaded or installed to write it. The code and docs were read, and public web pages were read (section 10 lists them, and what could not be read). **Steven Slate Drums is not installed on this Mac**, so everything about how the real plugin behaves is marked "Phase 0": it is found out only after the owner installs it.

Short names used below: **SSD** is Steven Slate Drums 5.5 (the plugin), **SSD Free** its free edition, **SD3** Superior Drummer 3.

## 1. The recommendations in one page

1. **Do not copy how Superior Drummer is supported.** SD3 support works by reading SD3's private settings text out of its saved state, editing it and handing it back (`Source/SuperiorState.cpp`, 1,900 lines). That was worth it for one plugin the band owns. Doing it again for a second maker's private format doubles the upkeep, and it breaks without warning when the maker changes the format.
2. **Give Live Room a drum layer of its own, in front of the plugin.** The pad map, the velocity curves, the hi-hat pedal and cymbal chokes are worked out by Live Room on the notes before they reach SSD. SSD stays on the note map it comes with. Live Room already has most of this: it applied curves and the pedal itself before they were moved into SD3 (`VelocityTable`, `HatPedalTable`, `MemberFeed::shapeVelocities`). It adds no latency, uses only what every host is allowed to use (notes in, sound out, the plugin's saved state as a whole), and survives SSD updates.
3. **One small table per drum plugin** (a "drum profile"): its name, its places and the note each way of hitting plays, how its hi-hat and chokes work, whether it has level controls a host may move. SSD is the first profile. Another free drum plugin later is a new table, not a new 1,900 lines.
4. **Superior Drummer's code is not touched.** The band rehearses on it. Every SD3 branch stays as it is, and every SD3 test must pass unchanged.
5. **"Full support" will be equal to SD3 in most places, less in three, better in three.** Equal: playing it, the plugin inside the Stage, the player's own kit and Learn, curves, hi-hat pedal, the phone's kit page, takes (wet, MIDI, separate outputs), scenes, the rule for kits during takes. Less, unless Phase 0 finds a clean way: putting another drum in one place from the phone, the level of each way of hitting a drum, and the full list of SSD's own kit presets (section 4). Better: nothing is read out of the plugin when its window closes, changes work during a take because they are ours, and it keeps working when SSD is updated.
6. **Three rungs, and we stop at the second** (section 5.1). Rung 1: public interfaces only. Rung 2: reading SSD's state or files only to show something, never failing loudly. Rung 3: writing edited private state back. Rung 3 is not in this plan. It would need the owner's decision after Phase 0, knowing what it costs.
7. **Phase 0 is the owner installing SSD Free, then plugin-host measuring the real plugin** in a muted test copy. Four answers decide the rest: is there a VST3 on macOS; can a host move its mixer levels; can its state be read; how does its hi-hat follow the pedal.
8. **Before SSD is named in the app or the docs, the owner reads its licence at install** and, recommended, writes to Steven Slate Audio for a plain yes to "recommended free drum plugin, with a link". The licence text could not be found on any public page (section 3.9).
9. **A band with an electronic kit needs no drum plugin at all today:** the kit module's own sound is already supported (`Member::moduleSound`). The release notes should say so beside the SSD recommendation, so "no paid plugins" does not rest on one maker's free offer.

## 2. What Superior Drummer support is today

Worked out from the code. "State" means SD3's saved settings as the host gets them (`getStateInformation`).

| Piece | What it does | Where |
|---|---|---|
| Offered to drummers | Listed for drums and keys by name ("Superior Drummer"), VST3 only | `pluginsFor`, `Engine::pluginChoices` (`Engine.cpp`) |
| Reading and writing its settings | The state is our VST3 wrapper's XML, inside it a VST2-style bank, inside that SD3's own settings text. Read out, edited as text, written back, then read again to check it held; put back as it was if not | `superior::read`, `write`, `textIn`, `withText`; `drumnotes::setNotes` |
| Kit presets | The preset files of the installed sound libraries are indexed on a background thread; the current one is recognised; one is loaded by writing its text into the state | `superior::startIndexingPresets`, `kitPresets`, `currentPreset`, `loadPreset`; Gear's Preset row (`PlayerScreen::loadPreset`); the phone's `preset` |
| The drums in each kit place | The kit is read as a list of places (kick, snare, toms, cymbals) with the drum in each; the other drums SD3 offers for a place are read from SD3's own catalogue (a database on disk); another drum is written into the state | `superior::describe`, `choicesFor`, `withDrum`; `GET /kitchoices`; `kitDrum`; `Member::drumAt` |
| Drum levels | A whole drum's level, and the level of each way of hitting it, written into the state | `withLevel` (`kitLevel`), `withPadLevel`, `withPadLevels` (`padLevel`) |
| The pad map | Which notes play each way of hitting each drum: read from the state, changed by hand or by Learn (hit the pad), clashes refused by name | `superior::mapping`, `withNotes`; `drumnotes::setNotes`, `learn`; `DrumNotesPanel` on the Mac; `padNotes`, `padLearn`, `padDefaults`; `GET /drumhits` |
| The player's own kit | The pads the drummer really has, each at a place of the kit with its notes; given to the same place again whenever the kit changes, across sound libraries | `Member::kitPads`, `Engine::addKitPad`, `moveKitPad`, `withKitPads`, `kitPadBoxes`; `kitPad` |
| Velocity curves | SD3's own curve per drum, written into the state. Live Room keeps a copy by note with the player and writes it into a new kit | `withCurve`, `Engine::setDrumCurve`, `syncDrumSettings`; `padCurve` |
| Hi-hat pedal | Where each hi-hat sound begins along the pedal's travel, written into the state. "Follow": hi-hat hits are passed on as SD3's trigger note so the pedal chooses the sound. The pedal's own travel is watched and shown | `withPedalStarts`, `Engine::setHatStarts`, `setHatFollow`, `HatPedalTable`, `HatTrace`, `HatPedalPanel`; `padHat`; `GET /hattrace` |
| Cymbal chokes | A grab arrives as aftertouch; it is passed on at full strength and let go a few blocks later, because SD3 needs both | `MemberFeed::shapeVelocities` |
| Keeping both copies the same | When SD3's window closes or leaves the Stage, its state is read (3.5 ms, 16 ms in all) and the player's copy brought up to date | `Engine::syncDrumSettings`, `PluginEditors`; `Tests/drum_sync_time.py` |
| The kit drawing | The phone draws the kit from above from the list of places; tap a piece for its level, drum, notes, curve | `drawSuperior`, `sdShape` in `Assets/remote.html`; `GET /drummap` |
| Pictures in the rooms | The kit in both rooms is a generic kit (blue or black) chosen per instrument; the Sound card shows the black kit for SD3 | `itemForPlugin` (`GearSidebar.cpp`), `Assets/stage/equipment` |
| Its window | Embedded in the Stage like any plugin. It cannot be resized by the host (1190 wide), so Gear folds beside it at 1440 x 900; its own Scale menu is recognised from a table of sizes; one help line says its record button is not Record take | `PluginScreen::ownScalePercent`, `PlayerScreen::foldWanted`, `words::recordsHere` |
| Kits during takes | A kit preset or another drum is refused while the band is recorded or counted in (samples would load from disk). Levels, notes, curves are allowed. A scene is refused whole if it would change the kit's drums, judged by reading both states | `Engine::presetLoadAllowed`, `sceneRefusedNow`, `sameSamples` |
| MIDI recording | A drummer's take is a wet track and a MIDI track of what the kit sent (tapped before any shaping); each output pair can be its own track; the piano roll names rows from the kit | `Studio::Impl::tracksFor`, `MemberFeed::midiSink`, `OutputTap`, `PianoRoll::readNames` |
| The module's own sound | The kit module's stereo output heard in place of the plugin; the plugin stays loaded | `Member::moduleSound`, `drumSound` |
| Tests | `drum_page`, `drum_settings`, `drum_sound`, `drum_outputs`, `drum_sync_time`, `my_kit`, `my_kit_page`, `kit_other_library`, `kit_preset_take`, `pad_levels`, `pad_levels_page`, `velocity_page`, `hat_window`, `hat_record`, `choke_probe`, `choke_after`, `midi_input`, and SD3's parts of `plugin_screen`, `plugin_edited`, `plugin_kept`, `stage_fold` | `Tests/` |

Three things in that table do not depend on SD3 at all and already work for any instrument plugin: MIDI and wet recording, separate output tracks, and the module's own sound. Embedding in the Stage is also general.

## 3. What is known about SSD from public pages

How sure each line is: **read** (on the maker's own page), **second-hand** (a shop, a listing, a forum, or a search engine's summary of a page that refused to be fetched), **not found**.

| # | Question | What was found | How sure |
|---|---|---|---|
| 3.1 | Format on macOS | KVR lists VST, VST3, Audio Unit and AAX, version 1.4.4, and no standalone app. The maker's uninstall guide names `/Library/Audio/Plug-Ins/VST3` among the folders to clear (component name `ssd_sampler5`). One shop lists only VST2, AU, AAX; KVR's own line for the free edition says "AAX/VST/AU", which may be older text. **So a VST3 very probably exists; whether SSD Free installs it is the first thing Phase 0 checks** | second-hand |
| 3.2 | Apple Silicon | The maker's page says "Apple Silicon support". A community site reports a universal build at 1.4.4 | read / second-hand |
| 3.3 | What SSD Free includes | One Deluxe 2 kit, a processed "Classic" snare, three kit presets: Deluxe 2 Free, Hugo, Dry n' Tight. The maker calls it a "fully-functioning, never-expiring" demo | read |
| 3.4 | What the paid one adds | 148 kit presets; 135 snares, 112 kicks, 58 toms, 11 hi-hats, 14 crashes, 6 rides, 4 splashes, 3 chinas; 2,400 MIDI grooves. Expansion packs do not work in SSD Free | read (counts on shop pages) / second-hand (expansions) |
| 3.5 | Same plugin, free and paid? | Everything points to one plugin with a smaller library (one component name, one version number, "demo" of 5.5). Not stated outright anywhere | second-hand |
| 3.6 | Installing and licence keys | SSD Free: an account at Steven Slate Audio, their installer app (Slate Audio Center), no licence needed. Paid: an iLok account and machine activation through PACE's licence manager, three activations, no dongle needed | second-hand (free) / read (paid) |
| 3.7 | Note map | A Map page with MIDI Learn, made for electronic kits ("Compatible with all major e-drum kits"). Chokes are sounds a note is assigned to in the Map page. The list of map presets, the default note numbers and where maps are stored: not found | second-hand / not found |
| 3.8 | Hi-hat openness | The maker's help says the hi-hat pedal is followed by controller 4. A forum user reports the plugin offers controller 1 or 4 for a "CC controllable" hi-hat. How many open sounds, where each begins, and whether it can be calibrated: not found | second-hand |
| 3.9 | Licence terms | **Not found.** No licence text is on the product pages; the support site refuses automated reading. Recording music with it is plainly what it is sold and given away for. Whether it says anything about being named or recommended by another product: unknown | not found |
| 3.10 | Velocity | Per instrument: Velocity (bends the curve), Range Max, Range Min, Dynamics. No drawn curve with points | second-hand |
| 3.11 | Mixer and outputs | A mixer with close, overhead and room microphones, pan, ADSR, tuning per instrument; drums can be routed separately to the host. How many outputs: not found | read (shop pages) |
| 3.12 | Can a host move its levels (parameters)? | **Not found.** No page says | not found |
| 3.13 | Can its state be read (plain text or opaque)? | **Not found** | not found |
| 3.14 | Where kit presets are stored | In its sound library; kits can be saved as presets. Folder, file type: not found | second-hand |
| 3.15 | CPU, memory, reading from disk while playing | Maker's minimum: 4 GB of memory, a 2.2 GHz dual core. Whether samples are held in memory or streamed: not found. Library size on disk: not found (an old article gives a 131 MB download for an earlier free edition) | read / not found |
| 3.16 | Window | "Resizable GUI" (shop page), screen 1024 x 768 or more. Whether the host may resize it, or only its own control, and its sizes: not found | second-hand |

## 4. Piece by piece: how SSD would do the same

"Now" = can be decided today. "Phase 0" = needs the real plugin. The rung is from section 5.1.

| Piece | How, for SSD | Decided now | Needs Phase 0 |
|---|---|---|---|
| **Format** | VST3, as every player's plugin. If SSD Free has no VST3 on macOS: let a player's instrument be an Audio Unit (Live Room already hosts them for Studio effects; `pluginChoices` keeps them from players by choice). That is an engine change with a review, and the owner's decision (question 7) | The fallback | Whether it is needed |
| **Offered to drummers** | Added to `pluginsFor` for drums by its scanned name. For keys too, as SD3 is, so the one list stays one list | Yes | The exact name and id; whether free and paid share them |
| **The pad map** | Live Room's own: a table from the note the player's pad sends to the note SSD wants, applied before the plugin. Learn, clashes, "back to how it comes" all become Live Room's own data, with no state read or written. A kit that was never set up passes its notes straight through, so an ordinary electronic kit plays roughly right at once. Rung 1 | The approach | SSD's default notes for every way of hitting every place (the profile's table); whether a kit preset can change SSD's map under us |
| **The player's own kit** | The same `Member::kitPads` list: the pads are the player's hardware, not the plugin's. A drummer who moves from SD3 to SSD keeps their pads. Needs one shared set of words for ways of hitting (centre, rimshot, sidestick, bow, edge, bell, closed, open, pedal) between the two plugins | Yes | SSD's places and ways of hitting |
| **Velocity curves** | Live Room's own, per incoming note, before the plugin: `Engine::setVelocityCurve` and `VelocityTable`, which already run for every instrument plugin that is not SD3. Today the phone gives such a plugin one curve for all notes; for a drum profile it becomes one per drum, as with SD3. SSD's own Velocity and Range knobs still act after ours: they are part of its sound. Rung 1 | Yes | Nothing (a listening check only) |
| **Hi-hat openness** | The pedal's controller is passed to SSD as controller 4 whatever the kit sends (the table already carries a controller number). "Where each sound begins" becomes Live Room reshaping the pedal's travel before SSD (`HatPedalTable::position`), not a number written into the plugin. "Follow" maps hi-hat hits to SSD's pedal-chosen hi-hat notes, if it has them. If SSD cannot choose the sound from the pedal well enough, Live Room chooses the hi-hat note itself from where the pedal is. Rung 1 | The approach | How SSD's hi-hat follows controller 4: which notes, how many sounds, where each begins, which end is open |
| **Chokes** | If SSD stops a cymbal on aftertouch, today's code is enough. If it wants a note, the table turns the grab into that note | The approach | What stops a cymbal in SSD (the test for SD3, `Tests/choke_probe.py`, shows how to measure it) |
| **Drum levels** | First choice: SSD's own mixer levels as host parameters, moved with the same call the phone's `param` uses. If SSD exposes none: the level control is not drawn (the rule: no control the engine cannot back) and the screen says "Set drum levels in Steven Slate Drums' own mixer" with a button that opens it on the Stage. A later option, only if the owner wants it: each drum on its own output pair with Live Room's gain on each pair. Rung 1 in all three | The order of choices | Whether parameters exist, and whether moving them moves the sound |
| **Level of each way of hitting** (foot chick against closed hits) | Only if SSD exposes them as parameters. Otherwise in SSD's own window. A curve cannot stand in: it changes the tone, not only the level | Yes | As above |
| **Kit presets** | First choice: the plugin's own program list, if its VST3 has one (the phone's `program` and Gear already handle programs). Second: **kept kits**. Live Room keeps the whole state of a kit under a name, captured on this Mac after the player loads the kit in SSD's own browser ("Keep this kit"), and loads it back with the same call every host uses to open a saved song. That call is the one thing a plugin maker must keep working for ever. Third, rung 2: show SSD's own preset names by reading its files, if they are plain. Not planned: writing a preset file's contents into the state (rung 3) | The order | Programs; whether a state is the same bytes when nothing changed, and whether it holds paths of this Mac; the size of a state; the preset files |
| **The drums in each kit place** | Showing them: rung 2, only if the state or the kit files can be read plainly; otherwise the phone shows the player's own pads on a generic kit. Changing one from the phone: not in the first release. It is done in SSD's own window, which the phone can open on the Mac and see (`window`, `/shot`, `click`) | Yes | Whether the kit can be read |
| **The kit drawing** | The phone's drawing is made from a list of places. For SSD the list comes from the profile and the player's own pads, in the same shape as `/drummap` gives for SD3, so one page draws both. What a plugin cannot do is left out by a list of abilities in `/drummap` (section 5.4) | Yes | The places |
| **Pictures in the rooms** | Nothing new. The kit in both rooms is already a generic kit. The Sound card gets the same kit picture for SSD (one line in `itemForPlugin`). No maker's logo or product picture is drawn. No job for the stage-artist unless the owner wants a third kit look | Yes | Nothing |
| **Inside the Stage** | As any plugin, through `PluginEditors` and `PluginScreen`. The fold rule needs no change: a plugin the host can resize keeps Gear beside it; one that cannot and is wider than the place (1120 at 1440 x 900) folds Gear, as SD3 does | Yes | Its size; whether the host can resize it; whether its picture can be taken (a view drawn straight on the graphics card comes back blank); which keys it keeps; whether it writes to shared settings files when resized; its own play or record buttons that a beginner could take for Record take |
| **Kits during takes** | The same rule as SD3: a kit load is refused while the band is recorded or counted in (`presetLoadAllowed` asks "does this plugin load samples", not "is it SD3"). Everything that is Live Room's own (notes, curves, pedal) is allowed, and safe: a table swapped whole | Yes | Late blocks while a kit loads with others playing |
| **A scene during a take** | SSD's state cannot be judged drum by drum unless it can be read. So: the same bytes as now, nothing to do, allowed. Different bytes: the scene is refused whole with the existing words ("This scene changes Ben's drum kit. Press Stop first."). This is stricter than SD3, where a scene that only changes drum levels goes through. It trades some freedom for never loading samples in a take. If the state turns out readable, rung 2 can loosen it | The rule | Whether two reads of an untouched SSD give the same bytes. If not, this rule needs a readable state or it refuses every scene |
| **MIDI recording** | Already general. The take keeps what the kit sent, before Live Room's table, and plays back through the same table, so a recorded take follows the player's kit set-up as it does today. The piano roll names rows from the player's pads (today: SD3's kit, else the General MIDI list) | Yes | Nothing |
| **Separate outputs** | Already general for any instrument plugin with more than one output pair (up to 16) | Yes | How many pairs SSD has and what it calls them |
| **Missing or failed** | Already general: "Mason's drums are silent", Load it again. One new case: SSD installed but its sounds not found or not signed in | Yes | What SSD does when loaded without its library or sign-in |
| **Tests** | Section 7, Phase 6. SSD's tests stop with exit code 2 on a Mac without SSD, as the picture tests do without pictures | Yes | Nothing |

## 5. The design

### 5.1 Three rungs

| Rung | What it is | Used here? |
|---|---|---|
| 1. Public | Notes and controllers in, sound out, parameters the plugin offers to hosts, programs, its saved state taken and given back whole and unread | Yes, for everything that can be done this way |
| 2. Read to show | Reading SSD's state or files to show a name or a list. Never written back. If the reading fails, the screen shows less and nothing breaks | Only where Phase 0 finds plain text, and only for showing |
| 3. Forge | Editing SSD's private state and handing it back, as is done for SD3 | **No.** See the risk in section 9 |

### 5.2 The mix model does not change

Input sources, the players' mixes, the Main mix, the interface outputs, what a take records: all as in `docs/architecture.md` sections 2 and 3. SSD is one more plugin on a player's node. The drum layer sits where curves and the pedal already sit: in the player's `MemberFeed`, on the notes, before the plugin.

### 5.3 The drum profile and the drum layer

- **Profile** (`Source/DrumProfiles.h/.cpp`, a table in code, message thread): how to recognise the plugin; its places (id, name, kind) and for each way of hitting the note SSD plays it on; the hi-hat's scheme; the choke scheme; the names of level parameters, if any; that it loads samples; what is known about its window. One entry: SSD. SD3 is deliberately not given a profile: its path stays as it is.
- **What is stored is the player's, as today:** `Member::kitPads`, `velocityCurves`, `hatPedal`. Saved with the band and with a saved player, never in a scene. For SSD these are the only copy, so there is no `syncDrumSettings`, and nothing is read when its window closes.
- **On the audio thread:** one table made whole on the message thread and swapped by pointer, exactly as `setVelocityTable` and `setHatPedalTable` do now (`docs/realtime-rules.md` section 3). It grows from today's `HatPedalTable`: note in to note out, pedal position in to position out, controller in and out, and which note a grab becomes. Curves stay in `VelocityTable`, looked up by the note as played, before the note is changed (the order `shapeVelocities` already has).
- **Latency:** none added. Every step is a table look-up on a message already in the block.
- **Real-time points the architect will check when it is built:** the table is never changed after it is published; messages are rewritten in place (three bytes for three bytes); the only added messages are the let-go after a grab, on the path that already adds them, counted against the buffer's reserved size (`docs/realtime-rules.md` section 6 lists `addEvent` as a known exception, not to be widened); if Live Room chooses the hi-hat note itself, the last pedal position is kept by the audio thread alone, one byte per channel.
- **Trade-off, said plainly:** SD3's curves and pedal were moved into the plugin so that there is one truth, the plugin's. For SSD the one truth is Live Room's. A player who also changes SSD's own Map page inside its window makes the two disagree, and Live Room cannot see it. The Kit setup screen says so in one line, and "Test my pads" lets the player hear what each pad plays.

### 5.4 The control protocol, and who may change what

- **No new permissions.** A drummer's phone changes the drummer's own kit, as with SD3. The Mac can do everything a phone can. (As everywhere in the protocol, the server does not check whose phone it is: `docs/protocol.md` section 3.)
- **The same commands:** `padNotes`, `padLearn`, `padCurve`, `padDefaults`, `padHat`, `kitPad` and `preset` mean the same for SSD and answer in the same `result`. Behind them is Live Room's own data instead of SD3's text. `kitLevel` and `padLevel` work only if SSD has the parameters. `kitDrum` and `/kitchoices` stay SD3's.
- **One addition to `/drummap`:** which plugin it describes and a list of what can be done (`can`: notes, learn, curve, pedal, kit level, pad level, change drum, kit presets). The page draws only what is in the list. For SD3 everything is in it, so the band's page does not change.
- **Possibly two commands, decided with the design:** keep the kit loaded now under a name, and forget a kept kit.
- **During a take:** a kit load does nothing and gives no result, and the page greys it with "Not while recording: press Stop first.", exactly as for SD3.
- `docs/protocol.md` is updated when this is built, not before.

### 5.5 In the files

Nothing new for the map, curves and pedal: they are written with the player already. Kept kits, if that road is taken: with the instrument in `session.xml` and `members.xml`, not in scenes, like the kept settings of section 6 of the architecture. Their size is unknown until a state is measured (SD3's is about 122,000 characters). A band file written by the new build stays readable by the installed older one, which ignores what it does not know.

## 6. Phase 0: install, then measure

### 6.1 What the owner installs

| What | Notes |
|---|---|
| An account at Steven Slate Audio | The owner's own. No agent creates it or signs in |
| Slate Audio Center | Their installer app. It is what installs SSD Free |
| "Steven Slate Drums 5.5 Free" in that app | The plugin and its sounds. **Formats: VST3 is the one Live Room needs. Also the Audio Unit**, as the fallback and to compare. AAX and VST2 are not needed |
| Read the licence shown at install, and keep a copy | See section 3.9 and question 2 |
| Not now: the paid SSD 5.5 | It needs an iLok account and PACE's licence manager, which installs a system service. Only worth it if someone in the band already owns it. The one question it answers is whether free and paid are the same plugin to a host |

Installing changes nothing for the band's running app: with a plugin list already made it looks for new plugins only when asked ("Look for new plugins"), and today's build would not offer SSD to a drummer anyway. Please note where the sounds were put and how large the folder is.

### 6.2 What plugin-host then finds out

In a test copy from `build-drums` with its own data folder, output muted, one test copy at a time, nothing sent to port 8750 but reads. No sound through the interface without the owner's yes. A measuring script, `Tests/ssd_probe.py`, in the manner of `Tests/plugin_embed.py`. The findings are written into this file as section 11.

1. **What was installed:** folders, formats, version, universal or not; the plugin's scanned name, id and whether it says it is an instrument.
2. **Does it load** in a test copy, with no window asking for a sign-in or a licence? What happens with its sounds folder moved away?
3. **Outputs:** how many pairs, their names. Delay reported (expected none).
4. **Parameters** (`--dump-params`): the whole list. Are there levels per drum? Does moving one move the sound (measured loudness, muted copy)?
5. **Programs:** how many, their names.
6. **State:** size; what it is (text, XML, binary); the same bytes on two reads, and after loading it back; what changes in it after a kit preset, a level, a map change, a window resize; whether it holds paths of this Mac; whether kit and drums can be read in it.
7. **Files:** the sounds folder and its size; preset and map files and whether they are plain; the settings files it writes, compared before and after a run (the rule from the Neural DSP finding in the architecture, section 6).
8. **Notes:** the default map as a table (which note plays what); what the three free kits have in each place; what stops a cymbal; how the hi-hat follows controller 4 (and controller 1); which MIDI channels it listens on.
9. **Window:** the size it asks for; whether the host can resize it, and its limits; its own scale control; whether its picture can be taken; keys it keeps; its own transport buttons. Against 1120 wide at 1440 x 900.
10. **Cost:** time to load each free kit; memory with each; how long a state hand-over holds the message thread; late blocks and any gap in sound while a kit loads with other players' tones running; time per block at 64 and 512 samples under a busy pattern; whether it reads the disk while playing.
11. **The licence text**, if a copy is inside the installed files: where it is. Reading it is the owner's.

### 6.3 What Phase 0 decides

| Finding | Then |
|---|---|
| No VST3 in SSD Free | Question 7: allow an Audio Unit instrument for players, or stop here |
| Levels are parameters | Phone and Gear get drum levels in the first release |
| Levels are not | No level control drawn; a button to SSD's own mixer. The output-pair road only on the owner's wish |
| State is the same bytes when untouched | The scene rule of section 4 works as written |
| State is not stable | The scene rule needs rung 2, or every scene that keeps SSD is refused during a take. Back to the architect |
| State or kit files are plain | Rung 2: kit and preset names shown |
| The hi-hat follows controller 4 with several sounds | "Follow" and pedal positions as planned |
| It has only open and closed | Live Room chooses the note from the pedal. The screen offers two or three steps and says so |
| A kit load stalls sound for others | Loads stay refused in takes (already), and the screen warns before a load while the band plays |

## 7. Phases and owners

Order: 0 first. Then 1 and 2 side by side. 3 and 4 each need 1 and 2. 5 needs 3 and 4, and the owner's answer to question 2. 6 runs beside each. Each phase ends with tests in `Tests/` and, for anything a person sees, the beginner-advocate's pass. Nothing reaches the band's installed app without the owner's yes to `./deploy.sh`.

| Phase | What | Who | The owner approves |
|---|---|---|---|
| **0. Install and measure** | Section 6 | The owner installs. plugin-host measures, qa-tester helps with timing, architect reads the findings and settles section 6.3 | The install. Reading the licence. Any sound through the interface |
| **1. The drum layer** | `DrumProfiles`, SSD's profile from the measured table; the table in `MemberFeed`; `pluginsFor`; `presetLoadAllowed` and the scene rule asked of "loads samples"; the kit commands answered from Live Room's own data for a profile plugin; `/drummap` with `can`; kept kits or programs, whichever Phase 0 chose; levels if parameters exist. A table test with no plugin and no device (`--test-drum-table`, beside `--test-places`). Every SD3 test passes unchanged | plugin-host builds. audio-engine for the `MemberFeed` part. **architect reviews the audio-thread change** against `docs/realtime-rules.md` | Nothing to see yet |
| **2. The design** | A spec (`Design/08-drum-plugins.md`) and mockups: Kit setup for a profile plugin on the Mac and the phone; what is shown when levels or drum changes are not there; "Keep this kit"; "Test my pads"; the line about SSD's own Map page; the words for "no drum plugin on this Mac" with the link (question 3); the help line about SSD's own transport buttons | ux-designer, then beginner-advocate | The design. The words that name SSD |
| **3. The Mac's screens** | Gear's kit section, Drum pads and Hi-hat pedal windows opened for a profile plugin (today they ask `isSuperior`); the Sound card's picture; fold and size facts from Phase 0 | ux-designer builds, plugin-host wires | Trying it in a test copy |
| **4. Phones** | `docs/protocol.md` section 6 and `/drummap`; the phone's kit page drawn from `can` (one page for both plugins); greyed kit loads in a take | companion-sync (protocol, server), mobile-app (`Assets/remote.html`) | Nothing new |
| **5. Recommending it** | The README and first-run words: what to install, in what order, that the kit module's own sound needs nothing. Only after question 2 is answered | ux-designer writes, beginner-advocate reviews | **The text, and the yes to naming and linking** |
| **6. Tests** | `Tests/ssd_probe.py` (Phase 0, kept as the check to run after every SSD update: it prints the version and fails if the default map, the outputs or the state's shape differ from the profile). A drum table test. SSD twins of `my_kit`, `my_kit_page`, `velocity_page`, `hat_window`, `drum_page`, `drum_outputs`, `kit_preset_take`, and SSD parts in `plugin_screen`, `plugin_kept`, `plugin_edited`, `stage_fold`. A take: wet and MIDI recorded, MIDI played back through the map matches the wet track. Then a simulated rehearsal: SSD for the drums with six amps, scenes, takes, at 64 samples on the band's interface | qa-tester. architect reads the late-block figures | The time on the interface, and sound if any |
| **7. Later, each its own decision** | Rung 2 extras (names of SSD's own kits and drums). Levels by output pair. The paid edition checked. A second profile for another free drum plugin. A drum sound of Live Room's own (as the amp is to be) | as named | Each |

The stage-artist has no task in this plan (section 4, pictures).

Docs when built, not before: `docs/architecture.md` sections 2, 4 and 6 (the drum layer, the profile, kept kits), `docs/realtime-rules.md` section 3 (the table) and section 6 if the list of exceptions moves, `docs/protocol.md` sections 4 and 6, `docs/glossary.md` (the words).

## 8. What the owner has to do, approve or decide

1. **Install** SSD Free with its VST3 and Audio Unit (section 6.1). Tell us where the sounds went.
2. **Read the licence at install.** Three things to look for: recordings made with it may be released (expected); nothing forbids using it in any host; whether it says anything about other products naming it. **Recommended:** write to Steven Slate Audio and ask for a yes to "Live Room recommends SSD 5.5 Free as a free drum plugin and links to your page". The message is the owner's to send. This is not legal advice.
3. **Naming it in the app:** may Live Room say "Steven Slate Drums 5.5 Free is free: get it at ..." where a drummer has no drum plugin, in plain words with no logo? The README's pictures so far show no plugin or maker names; this would be the first name in the app's own words.
4. **Which drum plugin is listed first** for a new drummer when both are installed. Recommended: Superior Drummer stays first on a Mac that has it; SSD is what the docs recommend to someone with nothing.
5. **Rung 3 stays out.** Agreed? If the owner later wants "another snare from the phone" for SSD, that is the price (section 9).
6. **Drum levels from the phone**, if SSD offers no parameters: is "set them in SSD's own mixer" enough for the first release? Recommended: yes.
7. **If SSD Free has no VST3:** allow an Audio Unit as a player's instrument (an engine change), or drop SSD and look at another free drum plugin.
8. **The paid edition:** does anyone in the band own it? If not, it is supported "as far as it is the same plugin" and said so.
9. **Sound through the interface** for the listening checks and the last rehearsal test. Each time.
10. **The design, and each `./deploy.sh`.**

## 9. Risks

| Risk | What we do about it |
|---|---|
| **Forging private state (rung 3), if it were ever asked for.** SD3's support shows what it takes: a wrapper inside a bank inside a text, sizes patched by hand, a catalogue read from the maker's database, and a check after every write because the plugin may refuse. None of it is documented by the maker, so none of it is promised. SSD has had few updates (5.5 since about 2020, builds up to 1.4.4), which makes a break rarer, not harmless: when it comes it comes without notice, on a band's Mac, after an update we did not see. And one plugin's state is one job; a second maker's is a second, for good | It is not in this plan. If the owner decides for it later: only for one named feature, with write, read back, compare and put back as `drumnotes::setNotes` does; the plugin's version checked before any write and writing switched off for a version not tested; `Tests/ssd_probe.py` run after every update |
| SSD Free has no VST3 on macOS | Checked first in Phase 0. The Audio Unit fallback, or another plugin |
| A host cannot move SSD's levels | No control is drawn that does nothing. The plugin's own mixer, one click away |
| The state is opaque or changes by itself | Kept kits and the strict scene rule need only "same bytes or not". If even that fails, back to the architect before building |
| A player changes SSD's own Map page | One line in Kit setup; "Test my pads"; a kept kit brings back the map it was kept with if the map is in the state (Phase 0) |
| The hi-hat feels coarser than SD3's | It is SSD's samples. The screen offers the steps there are and no more. Measured and listened to before anything is promised |
| A kit load stalls the message thread or drops other players' sound | Measured in Phase 0. Refused during takes already. A warning before a load while the band plays, if the figures call for it |
| Memory with six amps and a drum library | Measured in Phase 0 and in the rehearsal test |
| The free offer changes: withdrawn, behind a different installer, different kits | Live Room never depends on it: the module's own sound needs no plugin, a profile is a small table, and the docs name the version that was tested. A drum sound of Live Room's own is the lasting answer and a later decision |
| The licence says something unexpected | The owner reads it before anything is published (Phase 5 waits for it) |
| SSD's update changes its default notes | The check in `Tests/ssd_probe.py`; the profile carries the version it was measured on |
| Superior Drummer disturbed for the band | Its code path is not changed; the profile path is separate; the whole SD3 test set is the gate for Phase 1 |
| The shared list of pads does not carry over between SD3 and SSD | A table test with a copy of the band's own kit, read through both, before anything is installed |
| Tests cannot run where SSD is not installed | They say so and stop with code 2 |

## 10. Sources, and what was not checked

Read on 2026-12-12:

- stevenslatedrums.com/ssd-free: what SSD Free includes, "fully-functioning, never-expiring", the sign-up link.
- stevenslatedrums.com/ssd5: 148 kits, 2,400 grooves, "Apple Silicon support", 4 GB, three iLok activations by machine, e-drum compatibility in general words.
- kvraudio.com, the product's listing: VST, VST3, Audio Unit, AAX; version 1.4.4; the free edition's formats as "AAX/VST/AU".
- pluginboutique.com, the product's page: macOS 10.10 or later, "VST-2, AU, AAX", instrument counts, "resizable GUI", MIDI Learn and the Map section.
- bedroomproducersblog.com (2020): the free edition's installer and account.
- rosettacheck.com (community reports): bundle `com.stevenslate.SSDSampler5`, a universal build at 1.4.4.
- A forum thread at questforgroove.discourse.group: the Velocity, Range and Dynamics knobs; chokes as notes in the Map page.
- Search summaries only, the pages themselves refused: support.stevenslatedrums.com (the MIDI Learn and Mapping article, the uninstall guide naming the VST3 folder, the FAQ on iLok and expansions, the free install guide), gearspace.com (controller 1 or 4 for the hi-hat), vdrums.com.

Not checked, and said so where used:

- **Nothing about the real plugin.** It is not installed. Its name as scanned, id, outputs, parameters, programs, state, files, default notes, hi-hat, chokes, window, memory and speed are all Phase 0.
- **The licence text.** Not found on any public page.
- **The manual.** A scanned copy was found on a shop's server and could not be read without installing a tool, which was not done. The copy on Scribd shows no text.
- Whether SSD Free installs a VST3, and whether free and paid are one plugin to a host: public pages disagree or do not say.
- The size of the free sounds on disk.
- Every figure above from a shop or forum is theirs, not ours.
- Nothing was run. No test copy was started for this plan.
