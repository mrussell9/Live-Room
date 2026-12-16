# Taking out the old Stage: inventory and removal plan

Architect, 2026-12-15. Read from `devel` at `5d69478` and `origin/windows` at `2164228`. **Inventory only: nothing was changed, built or run for it.** Line numbers are `devel`'s at that commit.

The owner, on seeing a Windows build show the first room (the white-walled room with three rugs, `Assets/room.jpg`): "we need to remove all old and out of date code and assets. I do not want to see this again".

On record already: the live 3D room was dropped on 2026-12-10; the Stage is a still room put together from pictures (`Assets/stage/catalogue`, `Assets/stage/equipment`, `Source/StageArt.cpp`) with the real plugin window inside it; the built-in amp's pictures are `Assets/amp`. `docs/stage-photoreal-plan.md` 10.7 already lists what the 3D room leaves behind and says how to take it out; this plan follows it and adds the first room.

## 0. Where it stands (2026-12-15, the evening)

The sections below are the inventory as written that morning, before anything was removed; their line numbers are of `5d69478`. This table is kept current.

| Step | What | State | Commit |
|---|---|---|---|
| 0 | The tag `live-room-prototype` | **Done.** An annotated tag on `5d69478`. Local | |
| 1 | The plain room replaces the first room | **Done.** The words as built are "The room's picture can't be shown" / "The band still plays, hears and records as normal. Install Live Room again to get the picture back." (Windows: "The room's picture is not in the Windows version yet"), not section 2's proposal; they are in `docs/glossary.md`. `Tests/stage_plain.py` 14 of 14 | `666f758` |
| 2 | The first room's pictures and `Art.h` | **Done**, with 5.1 answered **A** by the owner ("Room pictures"): `/art/look/` serves any item the rooms can ask for, and the phone's Tone King and Nolly pages ask it. `juce_add_binary_data` holds four files. 14.3 MB out of the program | `29d940f` |
| 2b | The two non-commercial models and the four unused texture folders out of `Assets/`; `Assets/models/CREDITS.md`, `art/fetch_room_assets.py`, `art/models.py` trimmed | **Done** (stage-artist), `f1fae6d`. 10 files, 128.9 MB (122.9 MiB) out of the tree. Each was grepped first: nothing in `Source`, `Assets/stage`, `Tests` or `CMakeLists.txt` names them; in `art/` only `models.py`'s two entries, `fetch_room_assets.py`'s lists and `render.py`'s first-room targets (`bass_ric4001`, the room's floor and two rugs), which go with the art scripts. `art/items.json`'s `removed` list stays: it is the build check that refuses the two files. `art/models.py` keeps `paint_out` for the white bass. Checked 2026-12-15 evening, with the band's app closed: the same jobs from git worktrees at `e657c26` (before) and `7d122e2` (after), the same Poly Haven maps, `stage_catalogue.py` plate, `layer:g1.stand=pbass`, `g1.amp=nolly_crunch_lead`, `d1.kit=drums_black`, and with `LIVEROOM_STAGE_ROOM=equipment` plate, `eq1.stand=pbass`, `eq.kit=drums_blue`; on CPU (16 samples, scale 0.25) and on GPU (32 samples, scale 0.5, with `amp_page.py pedals`). Not byte-identical, but no more different than the same tree rendered twice: Cycles on this Mac does not repeat exactly, on CPU or GPU. On CPU, before against after: all five hit masks identical; layers differ in at most 151 pixels, by at most 3 of 255 (the blue kit); plates by at most 1 of 255. Before against before again: up to 308 pixels, by up to 228 of 255 (the blue kit's cymbal edges), plates by 1. The white bass and the black kit looked at side by side: the same, no peace sign | |
| 3 | The live 3D room: engine, view, camera and scene code, CMake option, tests | **Done.** `build-drums` configured OFF and built first. The six-plugin late-block count moved into `Tests/stage_still.py` (`--amps`, counted with `--sound`) | `85c396e` |
| 3, the art scripts | `art/live_export.py`, `room_file.py`, `export_probe.py`, `eevee.py`, `stage_views.py`, `rig_pictures.py`, the hooks in `stage_study.py`; 3.5's list | **Done** (stage-artist), in the commit that marks this row (`git log -1 -- art/live_export.py`). Gone: those six, `render_stage.py` and `stage_composite.py` (the 2026-12-08 proof on the first room), `art/stage/gear_shapes.json` and `amp_shapes.py --boxes` (written only for `room_file.py`), `stage_study.py`'s three hooks (`LIVEROOM_STUDY_HOOK`, `LIVEROOM_EXPORT_TEST`, `LIVEROOM_EEVEE`). `art/render.py` trimmed from 1,266 to 676 lines: its command line, camera and sprite numbers, the first room (`build_room`, its lights, `mat_photo`, the rugs, windows, absorbers, diffusers, five room materials), `guitar_on_stand`, `TARGETS` and everything after the render-setup mark; it stays as the shared helpers and builders that `stage_items.py`, `amp_page.py` and `amp_sheet.py` execute (nothing imports it; no name they use was removed, checked by parsing both versions). Kept, the stage-artist's call: `amp_sheet.py` (a contact sheet of today's amps, `amps.py`) and `inspect_models.py` (checks a new model before it joins `models.py`). About 4,700 lines out. Grepped after: nothing in `art`, `Tests`, `Source` or `CMakeLists.txt` names a removed script. The check render: as in row 2b (one run covers both commits) | |
| 3, not in git | `third_party/filament`, `build-art/live`, `live-test`, `rig-mockup`, `./--astc` | No longer on this Mac's disk (looked for on 2026-12-15 with `ls`; who removed them and when is not recorded here) | |
| 4 | `Tests/stage_photo.py` | **Done**, in step 3's commit | `85c396e` |
| 5 | The pedals in the room | **Done.** Plugin-host confirmed first that nothing built since 2026-12-10 calls them. Architect's review of the `clearPlugin` change: safe, nothing to change (`docs/realtime-rules.md` 3.3) | `762ffcf` |
| 6 | The embed trial and the Stage it keeps alive | **Done** (ux-designer, 2026-12-16, after `windows` was merged in `5782c0f`), in the commit that marks this row (`git log -1 -S"settingsWanted" -- Source/StagePanel.h`). The deleted files themselves went into `007739f` (Rooms, step D1) by mistake: they were staged for this step when that commit was made. As built: section 7, step 6 | |
| 7 | Where a player stood in the first room (`pos`, `ampX`, `ampSide`, `x`, `y`) | **Done** (audio-engine, 2026-12-16, after `windows` was merged in `5782c0f`), in the commit that marks this row (`git log -1 -S"noAmpSpot" -- Source/Engine.cpp`). As built: section 7, step 7. Ships in the release after `v0.1.0` | |
| 8 | The docs | **Done for steps 1 to 5** (the commit that adds this table); section 8 has a State column. One item held: `.claude/agents/stage-artist.md` is an agent's definition, and the architect does not change those on another agent's word; the two lines to change are written in section 8 for the owner or the coordinator. Steps 2b, 6 and 7 each bring their own doc lines, named there | |

Still true of section 1: finding 1 (a Windows build shows the plain room, with its own words, once the Windows session has merged `origin/devel`; `Source/win/StageArtWin.cpp`'s header is theirs to correct); finding 2 (the two renders are out of `devel`'s app since `29d940f`, and are still in `v0.1.0`: the owner's to judge); finding 4. Finding 3 is settled: the option is out of `CMakeLists.txt`, so no build compiles the 3D room.

## 1. Four things found that change the job

1. **The Windows build will still show the old room after `5d69478`.** That commit changed `Source/StageArt.cpp`, which only the Mac builds. Windows builds `Source/win/StageArtWin.cpp` (on `origin/windows`), whose `stage::artFolder` returns no folder **by design** until the port's step W6 ("the Stage its older room", its own header says). So on Windows the old room is not a path bug: it is what the stand-in asks for. Only step 1 below stops it. After step 1 a Windows build shows the plain room of section 2 until W6 builds the pictures.
2. **Two of the old pictures are renders of models licensed for non-commercial use only, and they are inside the released app.** `Assets/bass_ric4001.png` (CC-BY-NC-SA model) and `Assets/drums_black.png` (CC-BY-NC model) are in `juce_add_binary_data`, so they are in every build, including `v0.1.0` on `main`, and the phone server hands out any of them at `/art/<name>.png`. `art/items.json` took both models out of the new room for that reason on 2026-12-08; the old renders were never taken out of the app. The owner's rule is commercial-safe licences. Nothing in the app draws either picture today except the old room. This is a reason to do step 2 before the next release.
3. **`build-drums` is configured with the 3D room ON** (`LIVEROOM_STAGE_LIVE:BOOL=ON` in its cache; `build/`, the installed app's, is OFF). Every test copy today compiles `StageLive.mm` and links Filament. Step 3 must reconfigure `build-drums` before the files go, as plan 10.7 warned.
4. **A naming trap.** "Live room" is also the glossary's name for the Stage's home picture. `Tests/stage_live_instruments.py` tests the **still** live room and stays. The 3D room's tests are the other thirteen `Tests/stage_live*` files.

## 2. Decision: the Stage with no pictures

**When the live room's pictures cannot be used, the Stage shows a plain dark room with one message. Never an older picture, never drawn stand-ins for gear.** (Agrees with the coordinator's suggestion and with the owner's rule to finish before showing.)

- When: `stage::artFolder()` gives no folder, or `Catalogue::read` refuses what is there (a set drawn for other places, a damaged `stage.json`). The reason goes to the log as today.
- What is drawn: the room area filled with `ui::bg0`, and in its middle a title and one line. Proposed words, for ux-designer and beginner-advocate to settle against `docs/glossary.md`:
  - Mac, pictures missing: "The room's pictures are missing" / "Everyone still plays, hears and records as normal. Install Live Room again to get the room back."
  - Windows until W6 (the pictures are not built there yet, so "install again" would be wrong): "The room's pictures are not in the Windows version yet" / "Everyone still plays, hears and records as normal."
  - The second sentence is the app's own ("... still plays, hears and records as normal", the not-in-the-room line).
- What still works, unchanged: the band strip under the room (every player's card, Gear, Mix, M, meters, warnings), a click on a card opens the player's screen, Add player, Record take, scenes, the phone. A click on the plain room selects nobody, as a click on empty floor does.
- What is not there: gear, name tags, free places, dragging a player to a place, Stands at (`StagePanel::roomShowsPlaces()` is already false without pictures and hides these).
- Strip order without pictures: the order the players were added (`RoomComponent::standPoint` returns the player's index in `engine.members`; today it reads the old room's mats).
- **`LIVEROOM_NO_STAGE_ART` stays, with a new meaning**: in a test copy it asks for no pictures, which is now the plain room. It is the only way a test can reach the plain room on a Mac, and `Tests/stage_still.py` and `Tests/stage_rooms.py` use it as the "no pictures" side of their memory comparison. Its comments ("asking for the older room") are rewritten.
- Trade-off, said plainly: a damaged install now shows a message instead of something that looks like a room. That is the simpler and more honest choice for a beginner (the message says what to do), and it costs nothing in latency or stability: no thread, no decoding.
- The equipment room and the built-in amp's page already have plain forms of their own when their pictures are missing (`GearRoom.cpp`: named blocks on a dark ground; `GearSidebar.cpp`: drawn shapes; `AmpPage.cpp`: knobs by the table). They are current code, not old pictures, and are not touched here. **For the owner to know:** a Windows build shows those plain forms too until W6. If they also count as "I do not want to see this", say so and the same message treatment is a small further step.

## 3. What goes

### 3.1 The first room (the drawing when `art == nullptr`)

| What | Where | Size | Still drawn by |
|---|---|---|---|
| `MemberComponent` (a cut-out per instrument, dragged freely) | `Source/MainComponent.cpp` 34 to 113, class in `MainComponent.h` 270 to 291 | about 105 lines | The old room only |
| `RoomComponent`'s old half: `imageArea`, `constrain`, the old part of `paint` (229 to 277), of `mouseDown` (284 to 306), `mouseDrag`, `mouseUp`, `setFloorLimit` (never called by anything), `matOf`, the old part of `sync` (386 to 406), all of `layoutMembers` after its first two lines (413 to 622); `gearOrStandby` (27 to 31); members `Mat`, `mats`, `components`, `BackAmp`, `backAmps`, `draggedAmp`, `ampStartX`, `ampMoved`, `floorLimit` | `Source/MainComponent.cpp`, `MainComponent.h` 316 to 321, 381 to 391 | about 390 lines | The old room only |
| `Source/Art.h` (`art::room`, `art::sprite`, `ampSprite`, `ampHead`, `cabTop`, the camera numbers, `pixelsPerMetre`, `art::models`) | whole file | 193 lines | `art::sprite`: the old room, and the six tiles of the old Add player sheet (`StagePanel.cpp` 1323; see 5.2). `art::models`: nothing (two comments name it). Included for nothing by `PlayerScreen.cpp`; `Remote.cpp` includes it only to reach `BinaryData.h` |
| `Source/SpriteMetrics.h` (made by `art/make_header.py` from `Assets/sprites.json`) | whole file | 37 lines | `Art.h` only |
| The old room's test aids: `do stagetab drag` (5223 to 5240), the non-pictures half of `floor` (4834 to 4845), `mat`, `gear`, `posX`, `posY` in the dump (5470 to 5492) | `Source/StagePanel.cpp` | about 45 lines | `Tests/stage_tab.py` 123 to 134 (the drag checks, which already skip their only real check when the pictures are there) |
| `RoomComponent::standPoint`'s mat line | `Source/StageRoom.cpp` 1110 to 1111 | 2 lines | Replaced (section 2) |

### 3.2 The first room's pictures (all in `juce_add_binary_data`, so inside the program itself)

| Picture | MB | Who still asks for it |
|---|---|---|
| `Assets/room.jpg` | 0.60 | `art::room()`, the old room only |
| `guitar_strat`, `guitar_acoustic`, `bass_pbass`, `drums_blue`, `keys`, `vocals` (.png) | 4.66 | The old room; the old Add player sheet's six tiles, which only a test copy started with `LIVEROOM_EMBED_TRIAL=1` can reach (5.2) |
| `guitar_lespaul`, `guitar_es335`, `bass_pjbass`, `bass_ric4001`, `drums_black` | 4.00 | The old room only (`bass_ric4001`, `drums_black`: finding 2) |
| `nolly_cab_*` (4), `darkglass_cab_*` (2), `darkglass_pedal_*` (2) | 3.07 | The old room only |
| `toneking_*` (4), `nolly_head_*` (4) | 1.96 | The old room, **and the phone**: `Assets/remote.html` 2668 (the Tone King page's picture) and 2912 (the Nolly amp page's), through `GET /art/<name>.png` (5.1) |
| `Assets/sprites.json` | 0.002 | `art/make_header.py` only. Not in the program |
| **Total** | **14.3** | |

Not drawn by any of them: the Gear sidebar, `ChannelStrip`, `PlayerScreen`, `GearRoom`, `Looks.cpp`, the Mixes tab, the Studio. Those use `Resources/stage-equipment` (cut-outs and layers) or draw shapes. The only `BinaryData` left in use after this is `appicon.png` (the phone's icon), `remote.html`, `stage/credits.json` and `software_credits.json`.

### 3.3 The live 3D room (dropped 2026-12-10; plan 10.7)

| What | Files | Size |
|---|---|---|
| The engine and its view | `Source/StageLive.h`, `StageLive.mm`, `StageLiveView.h`, `StageLiveView.cpp`, `StageLivePath.h` | 2,972 lines |
| Its callers | `Source/StagePanel.cpp` line 11 and the four `#if LIVEROOM_STAGE_LIVE` blocks (2206, 4085, 4525, 4813: the `liveroom` test verb); `StagePanel.h` 167 to 169 | about 20 lines |
| The camera and scene code written for it, **in no build** (not in `CMakeLists.txt`, no `--test-stage-scene` in `Main.cpp`) | `Source/StageScene.h/.cpp`, `StageCamera.h/.cpp`, `StageLabels.h/.cpp`, `StageSceneTest.cpp`; `stage::eightPlaces()` in `StagePlaces.h` 43 (kept only for them) | 1,447 lines |
| CMake | The `LIVEROOM_STAGE_LIVE` option and its block, `CMakeLists.txt` 220 to 244 | 25 lines |
| Tests | `Tests/stage_live.py`, `stage_live_boards.py`, `stage_live_build.sh`, `stage_live_compress.m`, `stage_live_fixture.py`, `stage_live_libs.txt`, `stage_live_memory.py`, `stage_live_patches.py`, `stage_live_path.cpp`, `stage_live_path.py`, `stage_live_probe.mm`, `stage_live_shapes.py`, `stage_live_shot.mm`; `Tests/stage_scene.py` and `Tests/fixtures/stage_pedal_words.json` (for the code that is in no build) | 13 files, 2,063 lines; 362 lines |
| Art scripts only it used (stage-artist's call, file by file) | `art/live_export.py`, `art/room_file.py`, `art/export_probe.py`, `art/eevee.py`, `art/stage_views.py`, `art/rig_pictures.py`, and their hooks in `art/stage_study.py` 231 to 248 | 3,573 lines |
| Not in git, on this Mac's disk (deleting needs the owner's yes) | `third_party/filament` 174 MB, `build-art/live` 261 MB, `build-art/live-test` 228 MB, `build-art/rig-mockup` 87 MB; an empty stray folder `./--astc/compressed` at the top of the repo, left by the 3D room's compressor | 750 MB |

`Assets/room/` and `Assets/models/` were **not** only the 3D room's; see section 4.

### 3.4 Tests of removed paths

| Test | What happens to it |
|---|---|
| `Tests/stage_photo.py` (508 lines) | Out of use since the eight places: it prints "skipped" and exits at line 4. Its checks of "the older room picture" (223 to 232, 431 to 446) die with the old room. Remove the file; what it checked of the still room that no other test has (a set for other places is refused and the log says why) moves into the new `Tests/stage_plain.py` |
| `Tests/stage_still.py` | Stays. Its "plain" side becomes the plain room; line 153's words ("the older room") change |
| `Tests/stage_rooms.py` | Stays. Line 92's comment changes |
| `Tests/stage_tab.py` 123 to 134 | The drag checks go (the place moves are `stage_places.py`'s and the room's own verbs) |
| `Tests/stage_live_instruments.py`, `stage_journey.py`, `stage_gear.py`, `stage_gear_pictures.py` | Stay (the still rooms). Two comments name "the older room" |
| `Tests/stage_places.py` 209 to 212 | Checks that `x`, `y`, `ampX`, `ampSide` are written "as in the old build": changes with step 7 only |

### 3.5 In `art/` (build tools, not in the app; stage-artist's)

- `art/make_header.py` (21 lines) and `render.py`'s sprite metrics (1262 to 1266): go with `SpriteMetrics.h`.
- `art/render.py`'s `room` target and its sprite targets (the first room and the cut-outs): dead once the pictures are gone. **The file stays**: `stage_items.py`, `amp_page.py`, `amp_page_room.py`, `amps.py`, `amp_shapes.py`, `rig_pictures.py` and `render_stage.py` are run inside it for its builders. Trimming it is the stage-artist's, with one catalogue item rendered before and after.
- `art/render_stage.py`, `art/stage_composite.py` (the proof step of 2026-12-08, on the first room), `art/amp_sheet.py`, `art/inspect_models.py`: nothing calls them. Stage-artist's call.
- `art/fetch_room_assets.py`: fetches `Assets/room`, part of which is still used. Stays, its list trimmed.

## 4. Looks old, still used: keep

| What | Why it stays |
|---|---|
| `Assets/models/` (9 of its 11 models, about 156 MB) | The sources of the still rooms' gear: `art/models.py`, used by `art/stage_items.py`, `equipment.py`, `stage_catalogue.py`; licences in `art/items.json`. Never in the app or on `main` |
| `Assets/room/white_plaster_02`, `dark_wooden_planks`, `rug_kashan_a` (about 18 MB) | `art/lookdev.py` 203 to 205 and `art/stage/study.json` 53 (the riser's rug) |
| `Assets/appicon.png` | The phone page's icon (`remote.html` 10 to 11) |
| `Source/StageArt.*`, `StageRoom.cpp`, `StagePlaces.*`, `GearRoom.*`, `Looks.*` | The still rooms |
| `RoomComponent` itself, its `photoreal()`, `StagePanel::roomShowsPlaces()` and every "no pictures" branch behind them | They are how the plain room of section 2 behaves |
| `Member::model`, `toneKingColour`, `nollyHead`, `nollyCab`, `darkglassPedal`, `darkglassCab`; `Engine::pickPicture`, `setPicture` | The still rooms pick their pictures from them (`stage::itemFor`, `ampItemFor`, `boardItemFor`) |
| `GET /art/<name>.png` in `Remote.cpp` 1254 | Serves `appicon.png`; and the eight phone pictures until 5.1 is settled |
| `LIVEROOM_STAGE_ART`, `LIVEROOM_EQUIPMENT_ART`, `LIVEROOM_NO_STAGE_ART` | Test copies only; section 2 |
| `Design/current/stage.png`, `Design/03-stage.md` revisions P to R, `Design/mockups/stage-views.html`, `rig-screen.html`, plan section 9, `docs/realtime-rules.md` 3.3 | Records of what was and what was tried. Not shipped, never shown by the app. `Design/current/stage.png` is a picture of the first room (looked at): keep it marked "before the redesign" or delete it, owner's choice |

**In `Assets/` but used by nothing current** (not in the app, not on `main`, only in `devel`'s history): `Assets/models/Bass/Rickenbacker4001` (39 MB) and `Assets/models/Drums/drum_set.glb` (70 MB), the two non-commercial models; `Assets/room/raw_plank_wall`, `weathered_brown_planks`, `rug_kashan_b`, `rug_kashan_c` (14 MB), the first room's floor, wall and two rugs. Only `art/render.py`'s old targets read them. They go in step 2b with `Assets/models/CREDITS.md` and the README's last paragraph rewritten.

## 5. Needs a decision before its step

### 5.1 The phone's eight old amp pictures (owner, then mobile-app and companion-sync)

The phone's Tone King page shows `/art/toneking_<colour>.png` and its Nolly amp page `/art/nolly_head_<name>.png`: the first room's renders, small, at the head of the page. If a picture is missing the page already hides it (`artwork()`), so nothing breaks either way.

- **A (recommended): the phone asks for the pictures the rooms use.** `GET /art/look/<item>.png` today serves only `nam_` names from `Resources/stage-equipment/cutouts`. Let it serve any name in `stage::everyItemAsked()`, from `cutouts/` and then `layers/eq2.amp/`, as the Gear sidebar's Sound card means to. The Tone King page gets the new `toneking_<colour>` cut-out; the Nolly page gets the stack the room draws (`nolly_<head>_<cab>`) instead of a head alone. One rule for desktop and phone, and all eight old pictures go. Costs a change to `docs/protocol.md` (the `/art/look` row) and to `remote.html`.
- B: the two pages show no picture. Smallest change; the pages lose their picture.
- C: keep the eight for now (2.0 MB stays in the program). Then the owner can still "see this again", on a phone.

### 5.2 The embed trial, and the old Stage that exists only for it (owner says go; plugin-host and ux-designer build)

`Source/PluginEmbedTrial.h/.cpp/.mm` (1,314 lines) is the experiment that came before a player's plugin standing in the Stage (`PluginScreen`). It runs only in a test copy started with `LIVEROOM_EMBED_TRIAL=1`, and only `Tests/plugin_embed.py` (443 lines) does that. Plan 10.7 said it goes "when the real embedding replaces it"; it has been replaced.

With the trial on, `StagePanel::screens` is false, and that is the only way left to reach: the old **Add player sheet** with its six picture tiles (`StagePanel::AddSheet`, 501 lines, the last user of the first room's instrument pictures), the older **Player settings panel** in its always-open form, and about 40 `screens` branches in `StagePanel.cpp` and `MainComponent.cpp`. All of it is out of date by the owner's definition and none of it can be seen in the installed app.

Recommended: take it out as step 6, after `windows` has been merged (section 6). Until then step 2 makes the sheet's tiles plain (label only), so `Art.h` can go without waiting.

### 5.3 The pedals in the room (plugin-host; plan 10.7 already says "it goes")

`Source/PluginPedals.h/.cpp` (884 lines), `Engine::followPluginPedals`, `dropPedals`, the pedal book, the pedal half of the Stage's undo, `Tests/plugin_pedals.py` and `Tests/stage_pedals.py` (931 lines): knobs to turn in the 3D room. The phone does not use them (it sets the plugin with `param`). Plugin-host should confirm that nothing built since 2026-12-10 (amp looks, the phone's plugin pages) has started to lean on them; I did not read those callers. `dropPedals` sits in `clearPlugin` before `graph.removeNode`: the removal is reviewed by the architect against `docs/realtime-rules.md`.

### 5.4 Where a player stood in the first room (architect and audio-engine; owner confirms the release)

`Member::pos`, `ampX`, `ampSide`, `pickSpot`, `Engine::updateBackline`, `placeAmp`, the offset in `attach`, and `x`, `y`, `ampX`, `ampSide` in `session.xml`, scenes and `members.xml` (about 100 lines). Only the first room read them. `docs/architecture.md` 4.1 says to keep writing them "until one release after the redesign is installed for good", so that a build from before places still opens today's files. `v0.1.0` is the redesign; so they can go in the release after it. **Trade-off:** after this a pre-redesign build opening a new session stands everyone at one default spot (sound, mixes and plugins unaffected). Reading stays tolerant: unknown attributes are ignored. One small fault to mend in the same step: `Engine::pickPicture` can still give a new bass picture 2 (the Rickenbacker), which no room has; Gear then ticks neither "White" nor "Green". Offer 0 and 1 only, and read 2 as 0.

### 5.5 Found on the way, not the old Stage

- `GearSidebar.cpp` 71 falls back to `layers/eq.amp/<item>.png`, a folder the equipment set no longer has (its places are `eq1`, `eq2`, `eq3` since revision U). An amp with no cut-out of its own (every Nolly pair but crunch on crunch, the Darkglass 8x10) therefore finds no picture there. Not checked in a running copy. For ux-designer.
- `stage::layoutEquipment` still has the one-place form (`eq.stand`, `eq.amp` and so on, `StageArt.cpp` about 690 to 730) for a set without `eq2.stand`; the shipped set has three places. `GearRoom.cpp`'s plain blocks use the same names and are current. Whether the one-place layout can go is ux-designer's reading; `Tests/stage_equipment.py` and `stage_gear.py` 55 handle both.
- `docs/architecture.md` 4.2 says the equipment room is "exactly one place, `eq`": out of date; mine to correct in step 8.

## 6. Collisions with `origin/windows`

`git diff devel...origin/windows --stat`: 20 files, 878 lines added, 22 removed; cut from `4e69daf`, not yet holding `devel`'s last five commits.

| File | The Windows hunks | Collides with |
|---|---|---|
| `CMakeLists.txt` | 1 to 8 (comment), 38 to 58 (the platform lists; adds `Source/win/PluginEmbedTrialWin.cpp` and `PluginScreenWin.cpp`), 252 (libraries) | Steps 2 and 3 edit 140 to 172 and 220 to 244: other hunks, should merge by themselves. **Step 6 (the embed trial) edits 44, 53 and 66: the same lines.** |
| `Source/MainComponent.cpp` | 840, 1941, 3413, 3469 to 3553 (font, File > Exit, menus) | Step 1 edits 5 to 622 only: no shared hunk. Step 6 edits 2186 to 2213 and 2937: near none of them, but check |
| `Source/MainComponent.h` | 71 to 95 (fonts) | Step 1 edits 259 to 391: no shared hunk |
| `Source/Engine.cpp` | 800 to 812: the lines **directly under `pickSpot`** | **Step 7 deletes `pickSpot` (769 to 797): adjacent, expect a conflict by hand** |
| `Source/Engine.h` | 1246 | Step 7 edits 464 to 465 and 1219 to 1220: no shared hunk |
| `Source/Remote.cpp` | 7 to 15 (includes), 24, 885 to 1172 | Step 2 changes the `#include "Art.h"` at line 2: next to the Windows include block, may need a hand |
| `Source/win/StageArtWin.cpp` (only on `windows`) | whole file | No line collides, but its header says "the Stage its older room": after step 1 it is wrong and the Windows session corrects it. Its `artFolder` staying empty is right until W6 |
| `Source/win/PluginEmbedTrialWin.cpp` (only on `windows`) | whole file | Exists only so the trial links. Goes with step 6, by the Windows session or at the merge |
| `Tests/lr.py`, `Source/Platform.h`, `Amp.cpp`, `AmpTest.cpp`, `Main.cpp`, `Timeline.h`, `SuperiorState.cpp`, `cmake/mirror_folder.cmake`, `docs/glossary.md`, `docs/windows-port-plan.md` | | Not touched by steps 1 to 5. `docs/windows-port-plan.md` 2.1 and 2.3 name the old room and the 3D option: step 8 edits them on `devel`, after telling the Windows session |

**Order that avoids every conflict:** steps 0 to 5 on `devel` now (the Windows session merges `origin/devel` at the start of its next session, as its rules say, and gets the plain room). Steps 6 and 7 after `windows` has next been merged into `devel`, or with the Windows session told the day they land.

## 7. The steps

Every step is one commit on `devel`, built in `build-drums`, with only the tests named run once (the builder's rule). No step touches the audio thread; none needs `./deploy.sh`. After any run: only `dist/Live Room.app` running.

**Step 0. The tag. DONE (on `5d69478`).** (coordinator; plan 10.7, already agreed). `git tag -a live-room-prototype` on `devel`'s head before the first removal. Local unless the owner asks for it pushed. It keeps the 3D room, the first room and the trial findable; it does not keep `third_party/filament` or `build-art/live`.

**Step 1. The plain room replaces the first room. DONE, `666f758`.** (ux-designer builds, the Stage's code; beginner-advocate reads the two messages; architect reviews).
- Files: `Source/MainComponent.cpp`, `MainComponent.h`, `StageRoom.cpp`, `StagePanel.cpp`, `StageArt.h` and `StageArt.cpp` (comments at 16, 142, 163, 756), `GearRoom.h` 11, `Tests/stage_tab.py`, `Tests/stage_still.py`, `Tests/stage_rooms.py`, new `Tests/stage_plain.py`.
- Goes: everything in 3.1 except `Art.h` and `SpriteMetrics.h` (step 2); the `#include "Art.h"` in `MainComponent.cpp`.
- Arrives: section 2's plain room in `RoomComponent::paint`; a click selects nobody; `standPoint` by `members` order; in the Stage's dump `roomPlain: { title, text }` beside `photoreal`; `do stagetab floor` answers a point in the plain room too.
- Keeps working: the still room exactly as it is (no line of the `art != nullptr` paths changes); the band strip; players' screens; Add player.
- Checked by: `Tests/stage_plain.py` (with `LIVEROOM_NO_STAGE_ART=1`: `photoreal` false, the message's words, a player's card opens their screen, Add player adds, a click on the room closes the screen, and one picture **looked at**; with `LIVEROOM_STAGE_ART` at a set for other places: the plain room and the reason in the log); `Tests/stage_tab.py`; `Tests/stage_still.py` (one run, no `--sound`).
- For the Windows session after it merges: `StageArtWin.cpp`'s header, and the Windows wording of the message.

**Step 2. The first room's pictures and `Art.h`. DONE, `29d940f` (2b: DONE and checked; section 0).** (ux-designer; mobile-app and companion-sync for 5.1).
- Needs: the owner's answer to 5.1.
- Files: `Source/Art.h` and `Source/SpriteMetrics.h` deleted; `StagePanel.cpp` 10 and 1323 to 1326 (the old sheet's tiles: label only, until step 6); `PlayerScreen.cpp` 2 (the include goes); `Remote.cpp` 2 (`#include "BinaryData.h"` instead); `Engine.h` 456 and 750, `StageArt.cpp` 241 (comments that name `art::models`); `CMakeLists.txt` 140 to 172; `Assets/room.jpg`, `Assets/sprites.json`, the 27 pictures of 3.2 (19 if 5.1 is answered C); `art/make_header.py`. With 5.1 A: `Remote.cpp` 1232 to 1252, `Assets/remote.html` 2660 to 2668 and 2887 to 2912, `docs/protocol.md` 31 to 32.
- `juce_add_binary_data` afterwards: `Assets/appicon.png`, `Assets/remote.html`, `Assets/stage/credits.json`, `Assets/software_credits.json`.
- Keeps working: the phone page and its icon; the Credits window; both still rooms.
- Checked by: a build from a fresh `cmake -S . -B build-drums` (a missing picture stops it at once); `git grep -n "art::\|SpriteMetrics\|room_jpg"` in `Source` finds nothing; `Tests/phone_looks.py` and, with 5.1 A, `Tests/phone_page.py` with the two pages' pictures looked at; `Tests/stage_gear_pictures.py`.
- **2b** (stage-artist, own commit): the two non-commercial models and the four unused texture folders out of `Assets/` (123 MB of the working tree), `Assets/models/CREDITS.md` and `art/fetch_room_assets.py` trimmed to what is left, `art/models.py`'s `ric4001` and old `drums_black` entries, the README's last paragraph. Checked by: one instrument of the equipment set rendered and compared with the file in git.

**Step 3. The live 3D room. DONE, `85c396e` (the art scripts: DONE and checked; section 0).** (architect for the engine and its tests, ux-designer for the scene code; plan 10.7's table).
- First: `cmake -S . -B build-drums -DLIVEROOM_STAGE_LIVE=OFF` and a build, to see what else leans on it. Then the files of 3.3's first four rows and its tests, `StagePlaces.h` 43, the lines in `StagePanel.cpp/.h`.
- Before `Tests/stage_live.py` goes: qa-tester says whether its six-plugin late-block count is wanted in `Tests/stage_still.py --sound` (plan 10.7 asked for it); if yes it moves first.
- Keeps working: everything; the installed app never held this code.
- Checked by: the build; `Tests/stage_places.py`; `Tests/stage_tab.py`; `git grep -il "stagelive\|filament\|stage::scene"` finds only docs and credits.
- The art scripts of 3.3 and 3.5: stage-artist, own commit, after rendering one catalogue item before and after.
- The 750 MB not in git: listed for the owner; deleted only on the owner's yes, item by item.

**Step 4. DONE, `85c396e`. `Tests/stage_photo.py`** goes (it only prints "skipped"); its one surviving check is in `stage_plain.py` since step 1. qa-tester.

**Step 5. The pedals in the room. DONE, `762ffcf`; reviewed, safe.** (plugin-host; architect reviews). 5.3. Checked by: the phone's `param` on one plugin page before and after (needs real plugins: `python3 Tests/lr.py scan-plugins` first, else skipped), `Tests/plugin_screen.py`, Edit > Undo of a move on the Stage.

**Step 6. The embed trial and the Stage it kept alive. DONE (2026-12-16; section 0 has the commit).** (plugin-host for the trial, ux-designer for `StagePanel`; after `windows` is merged). 5.2. Goes: `PluginEmbedTrial.*`, `Tests/plugin_embed.py`, every line marked `EMBED TRIAL`, `StagePanel::screens` and each branch for it being false, `AddSheet`, the always-open form of the Player settings panel if nothing else shows it (ux-designer reads `Inspector` and `InspectorList` first: I did not), `Source/win/PluginEmbedTrialWin.cpp`. Checked by: `Tests/stage_tab.py`, `stage_screen.py`, `stage_gear.py`, `one_home.py`, `plugin_screen.py`, `strip.py`.
- As built. Gone: `Source/PluginEmbedTrial.h/.cpp/.mm`, `Source/win/PluginEmbedTrialWin.cpp`, `Tests/plugin_embed.py` and every `EMBED TRIAL` line (`MainComponent`, `CMakeLists.txt` for both platforms: the Windows list now names `PluginScreenWin.cpp`, `StageArtWin.cpp` and `PlatformWin.cpp` only, `LIVEROOM_EMBED_TRIAL` is gone from it and from the shared source list); `StagePanel::screens` and every branch for it being false (in `StagePanel.cpp` and `MainComponent.cpp`: `select`, `update`, `activate`, the right-click menu, Cmd Return, the strip's clicks, Stands at, a warning's click, the arrow keys); `StagePanel::AddSheet` (Add player is always their gear's adding, T7) and the room's lit places it drove (`RoomComponent::lightPlaces`).
- Player settings: `StagePanel::Inspector` was shown only while `settingsWanted()`, which was `! screens && ...`: nothing else showed it. `InspectorList` was used by `Inspector` alone (its comment's "Mixer's inspector" no longer used it). Both went, with what fed only them: `fillInspector`, `fillSections`, `fillAmpRow`, `showStateMenu`, `stateWords`, `listStateWords`, `hasState`, `readPresets` and `presetNames` (a plugin's preset read once a second for that panel), the panel's width and `stage-view.xml` (`loadViewSettings`, `saveViewSettings`: it held nothing else; an old file is ignored), and its test words (`inspectorrow`, `name`, `typing`, `fieldkey`, `liststate`, `listname`, `close`, `sheet`) and dump keys (`screens`, `inspector`, `inspectorShown`, `inspectorWidth`, `sheet`, `sheetState`, `fieldKeyTaker`).
- Also a `screens`-false branch: the sentence over the room naming the instruments a take leaves out (`notice`, `noticeArea`, `paintOverChildren`). With players' screens it was always empty; the list is behind the window's sign (S3.1). Its dump keys went; `stage_tab.py`, `stage_shots.py` and `plugin_edges.py` read them with a default now.
- What the installed app did and no longer does (the architect's review): `readPresets` read one player's plugin state once a second (`presets::statusOf`) for the panel nobody saw; a player's screen reads its own preset. And `engine.editors.onLeavingStage` is now set and cleared by `PluginScreen` alone (the trial's line in `~MainComponent` also cleared it; the engine outlives the Stage, so nothing changes at quit).
- Left: `Engine::wouldStandAt` (the sheet's only caller is gone; `Engine.*` was being edited by step 7 at the time), `StagePanel::showAmpMenu`'s full menu (only Gear's colours form is called now), `stage::layoutEquipment`'s one-place form (5.5).

**Step 7. Where a player stood in the first room. DONE (2026-12-16; section 0 has the commit).** (audio-engine builds, architect reviews; after `windows` is merged; ships in the release after `v0.1.0`). 5.4. Checked by: `Tests/stage_places.py` (its lines 209 to 212 rewritten to say the four attributes are no longer written; an old fixture still loads), `Tests/scenes.py` if it exists under that name, a saved player brought back.
- As built. Gone from `Source/Engine.h/.cpp`: `Member::pos`, `ampX`, `ampSide`, `pickSpot` (the Windows lines under it, in `Engine::Engine`, are as they were), `updateBackline` and its call in `touch()`, `placeAmp`, the offset in `attach`; `x`, `y`, `ampX`, `ampSide` are no longer written by `writeMember` (the band, a scene, a saved player). Nothing on the audio thread: `touch()` still seats, calls `updateMixer`, marks the band changed and sends its message, in that order.
- Reading. An older file's `x`, `y` and `ampSide` are passed over. `ampX` is still read in one place, for one old rule kept exactly as it behaved: `applyBandXml` gives an amp back to a player's second guitar or bass that is set to no amp and has no `ampX` ("bands saved before amps had their own place"). **Found on the way, not changed:** because the first room cleared `ampX` for a hidden amp, that rule has always undone "no amp" on a player's second guitar or bass at the next load or scene recall (a player's first instrument keeps it). It still does. The architect's reading at the review (2026-12-16): the rule is to end for a band that has `stageRoom` (saved since places), in a commit of its own with its own checks, so that this removal changes nothing but what it removes. **Not yet done.**
- 5.4's small fault, mended: `pickPicture` offers a bass 0 or 1, `setPicture` takes those two, and a saved 2 is read as 0 (it was drawn as 0).
- `Tests/scenes.py` does not exist; the scene and saved-player checks are in `Tests/stage_places.py`.

**Step 8. The docs. DONE for steps 1 to 5** (architect, with each step, finished here); section 8's State column.

## 8. Docs that describe the old rooms as current

| Doc | What is wrong | State, 2026-12-15 |
|---|---|---|
| `docs/architecture.md` 4.1 (line 168) | "the Stage draws its older free-standing picture from `Member::pos`, and `stage_photo.py` and `stage_still.py` have nothing to run on": false since the still room shipped | **Done.** The section's opening and its "To change" block (plans that are built or dropped) are now a short record |
| `docs/architecture.md` 4.1 (170) | The paragraph on `StageCamera`, `StageScene`, `StageLabels`: goes with step 3 | **Done** |
| `docs/architecture.md` 4.1 (178, 180) | `updateBackline` and "the old room still draws from them": rewritten with step 7 | **Corrected now** (nothing draws from them; they are written for older builds only). **The removal's own words wait for step 7** |
| `docs/architecture.md` 4.2 | No word on what the Stage does without pictures (section 2 goes here); "exactly one place, `eq`" | **Done**: "With no pictures: the plain room"; the equipment room's three places |
| `docs/architecture.md` 9 | Describes the Stage before the redesign's later revisions: marker lanes along the front of the room, leaders, Player settings always open at the right. Today: the band strip under the room, players' screens, the equipment room. Rewritten whole | **Done.** It names what step 6 will remove as still in the code: **to be cut again with step 6** |
| `docs/architecture.md` 10 | "assets ... as `BinaryData`": only four files after step 2 | **Done** |
| `docs/realtime-rules.md` 3.3 | Already marked superseded; after step 3 its "until the engine's code is removed" becomes "removed in <commit>", and the rules stay as the record | **Done**, with the review of `762ffcf`'s `clearPlugin` change and the one rule that still binds (no parameter listener) |
| `docs/protocol.md` 31 to 32 | `/art/<name>.png` "built-in artwork by `BinaryData` name": after step 2 only the icon; `/art/look` widened with 5.1 A | **Done in step 2** (`29d940f`), read again and left. Also done now: the "Planned: the Stage's pedal close-up" paragraph, which is not to be built |
| `docs/stage-photoreal-plan.md` 10.7 | Gets a line per step done. Its "Stays" row names `stage_photo.py`, which goes | **Done**: a table of where each row stands; 10.6's step 5 no longer points at the removed test |
| `docs/windows-port-plan.md` 2.1 (33), 2.3 (65 to 68) | Name the 3D option and "plain rooms"; say what plain now is. Edited on `devel`, the Windows session told | **Done**, with a note at the top for the Windows session, and 1, 2.4 and 6.2 (`stage_pedals.py`, `stage_live*`). **The Windows session still has to be told** (the coordinator) |
| `docs/redesign-status.md` | One line under what is built: the first room, the 3D room and (when done) the trial are gone, with the commits | **Done**: an entry of done and not yet done; the 2026-12-10 entry's last sentences; a note that the Branches table is out of date |
| `docs/amp-looks-plan.md` (added to this list) | 11.8 and step 2f wait for a tag and a yes that have been given; rows that give Phase 2 the older room's amps | **Done**: a note at the top (926 look-alike files, not 942; the phone's pictures now come through `/art/look/`, which Phase 2 must follow), 11.8, 2f, the rows marked |
| `Design/03-stage.md` S12 (added) | "Dropped, by name" has no word on what has gone | **Done**: a State column. Rows not yet done say so |
| `docs/plugin-pedals.md` | Section 9 describes calls as built | **Done in step 5** (`762ffcf`, plugin-host) |
| `README.md` 70 | "the models of an earlier version of the room, kept in the repository": rewritten with step 2b | **Corrected now** for what is true today (nine of the eleven models are still the sources of today's gear; no picture from the two non-commercial ones is in the app). **Cut again with step 2b**: it now lists the nine models and the textures left, and says the two left the repository on 2026-12-15 |
| `.claude/agents/stage-artist.md` 3, 22 | Names `art/render.py` as the room's script; it is `art/stage_catalogue.py` and `build_room.py` | **Held, not changed** (an agent's definition: for the owner, or the coordinator at the owner's word). Line 3, the description: `art/render.py` -> `art/stage_catalogue.py, art/build_room.py`. Line 22: "`art/render.py` is written for 3.x" -> "the scripts in `art/` are written for 3.x". Its "Read first" could gain `docs/cleanup-old-stage.md` 3.5 while steps 2b and the art scripts are open |
| `docs/competitive-research.md` A.0 | (added) "Where today's Stage stands" describes the first room (`Assets/room.jpg`, one cut-out per item) under the date 2026-12-08 | **Left as it is**: it is the product-researcher's dated record of what the photoreal work started from, and it does not call the 3D room current. A one-line "this room is gone since 2026-12-15" would be theirs to add |
| `Source/StageArt.h` 16 and 142, `StageArt.cpp` 163 and 756, `MainComponent.h` 323 and 332 to 335, `StagePanel.h` 151, `GearRoom.h` 11, `GearRoom.cpp` 199 | Comments that say "the older room": step 1 | **Done in step 1** (`666f758`). Seen since and not changed (no code in this step): `StagePanel.h`'s opening comment still names Perform / Edit, the modes the owner dropped on 2026-12-07 (stage 3b); `Engine.cpp` 1719 still says "the older room's row of amps reads it, updateBackline" (step 7's); `Engine.h` 773 calls `standAtIfFree` the Add player sheet's (it is the Gear sidebar's adding too) |

`docs/glossary.md` and `docs/product-direction.md` do not describe the old room.

## 9. Sizes

| | Lines | MB |
|---|---|---|
| The first room's code (3.1) | about 775 | |
| The first room's pictures, out of the program (3.2) | | 14.3 (12.3 if the phone keeps its eight) |
| The 3D room: `Source` (3.3) | 4,419 + about 45 of hooks and CMake | |
| The 3D room: tests | 2,425 in 14 files | |
| The 3D room: art scripts | 3,573 in 6 files | |
| `Tests/stage_photo.py` | 508 | |
| Unused sources in `Assets/` (step 2b) | | 123 |
| Steps 1 to 4 together | about 11,750 | 14.3 from the program, 123 from the tree |
| The pedals in the room (step 5) | 884 + 931 of tests | |
| The embed trial (step 6) | 1,314 + 443 of tests + `AddSheet` 501 + the `screens` branches (not counted) | |
| Where a player stood (step 7) | about 100 | |
| Not in git, on this disk | | 750 |

## 10. Not checked

- Nothing was built or run. Every "nothing else uses it" above is from reading and `grep`, not from a build with the file gone; step 3's OFF build and step 2's fresh configure are the real proof.
- `Inspector`, `InspectorList` and the `screens` branches were counted, not read: whether the Player settings panel has a current use is ux-designer's to say (step 6).
- Whether anything built since 2026-12-10 calls the pedal functions (step 5).
- The Windows build itself: read from `origin/windows`, not seen running. That it shows the old room because of `StageArtWin.cpp` is from the code.
- The licence finding is from `Assets/models/CREDITS.md` and `art/items.json`; what it means for `v0.1.0`, already published, is the owner's to judge.
- `Design/previews/` and `Design/mockups/img/` were not looked through for pictures of the first room.
- The band's data folder was not read.
