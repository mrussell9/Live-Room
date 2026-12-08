# Redesign stage 3b (one home per setting): build list

Written 2026-12-07 by the ux-designer (owner's answers and the beginner-advocate's adopted fixes folded in the same day) from the revised `Design/03-stage.md`, `Design/04-mixer-and-phone.md` part 1 and `Design/02-direction.md` section 2, against the code at `35e73a1` on `redesign`. A list for the builders, not a build: no source file was changed and no app copy was run. Line numbers are as of that commit and will drift.

**What it is.** The owner approved one rule after reviewing stages 2 and 3: every setting has exactly one home. Stage: who is in the band and what they play. Mixes: who hears what, one mix at a time. This stage takes the second homes out of `StagePanel` and `MixerPanel`, adds the few controls that move (the mix's output and click to the Mixes toolbar), and changes how markers stand in the room and how wide Mixes strips are.

**What it is not.** No engine change, no audio-thread change, no protocol change, no change to `Assets/remote.html` or the Studio. Every setter used stays as it is (`setGainDb`, `setMuted`, `setSendDb`, `setMixOutput`, `setMainOutput`, `setMixClick`, `assignPlugin`...). Mostly deletion. The architect need not review for real-time safety; the plan should still go past the architect for the marker-lane change to `RoomComponent`.

Owning agents: ux-designer (StagePanel, MixerPanel, ChannelStrip, InspectorList, MainComponent menus), qa-tester (tests), beginner-advocate (review before and after). Build in `build-drums` only; never `deploy.sh`.

---

## Steps

Each step builds, passes its tests, and is committed on `redesign` before the next.

### Step 1. One Stage: Perform / Edit and the level lock go

`Source/StagePanel.h/.cpp`
- Delete `editing`, `setEditing`, `lockLevels`, `levelsLocked`, `setLevelsLocked`, `locked()`, `pulseUntil`, `performButton`, `editButton`, and their words (`lockedHover`, `lockedSaid`, the Perform / Edit toolbar help, `gripHelp`, "(Edit)" in `markerHelp`, "Edit: click to put it on standby" in `liveOnHelp`).
- `isEditing()` goes. Its callers become: the band is not empty (Player settings shown, room movable) or nothing (always).
- `keyPressed`: P and "Escape returns to Perform" go; Escape keeps closing popovers and the sheet.
- `added()`, `hearsLineClicked()`, `showAddSheet()`: drop their `setEditing (true)`.
- `loadViewSettings` / `saveViewSettings` (`<data>/stage-view.xml`): keep the panel width only; read and ignore `editing` and `lockLevels` from an old file.
- `resized()`: `room.canMove = isEditing()` (cpp:3017) goes; `RoomComponent::canMove` (`MainComponent.h:270`) and its three checks (`MainComponent.cpp:126, 134, 242`) go, so dragging gear, dragging an amp and right-click work always.
- Drag threshold: `MemberComponent::mouseDrag` (`MainComponent.cpp` ~134) and the amp drag (~242) start moving only after 4 px (`e.getDistanceFromDragStart() >= 4`).

`Source/MainComponent.cpp`
- Commands `cmdStageEdit` (P), `cmdStageInspector` (I) and `cmdLockLevels` go: the enum (cpp:1650), `commandRows` (cpp:1696-1698), the View menu list (cpp:2536), `getCommandInfo` ticks (cpp:2447) and `perform` (cpp:2632).
- `mixer->onAddPlayer` (cpp:1759) goes with the Mixes empty state's Add player button (step 7).

`Source/ChannelStrip.h/.cpp`: `faderLocked`, `lockedHelp` and `onLocked` go (only the Stage used them).

### Step 2. Stage toolbar

`StagePanel::fillToolbar`, `layoutToolbar`
- **Add player** first, always shown (disabled while recording). Its plus icon stays when the words are shed.
- Update and Save as new... buttons leave the toolbar (`updateButton`, `saveNewButton`); they stay in the setlist popover, on Cmd S / Shift Cmd S and in the Transport menu. The popover's "no Update in Perform" rule goes (Update is always there).
- The Next arrow (`nextButton`) and the Next read-out (`nextReadout`) become one control: "Next: 3 Harbour lights" with an arrow, recalling that scene; Page Down unchanged.
- Shedding order as `03-stage.md` section 3.

### Step 3. Markers: status only

`StagePanel::Marker`, `makeRow`, `fillRow`, `fillMarkers`, `soundLine`, `readPresets`
- Rows have no fader and no value field: `strip.hasFader = false` always (the narrow form of today becomes the only form). Remove the `narrow` parameter, `narrowMarkers`, `Marker::wideWidth` / `narrowWidth`; the width comes from step 4.
- Header: no grip, no `plus` button, no header drag (`Marker::mouseDrag`, `atDown`, `dragged` go). The Mix link stays as it is.
- The line under a row appears only for a problem (`03-stage.md` 4.2): `soundLine` returns empty for a loaded plugin, a plugin with no problem, or no plugin on an instrument that is not played over MIDI. "No sound chosen" stays for a MIDI instrument with no plugin; "Loading..." stays grey.
- The plugin and preset name move to the row's hover help (`instrumentHelp` gains "playing through *plugin*") and to Player settings > Sound (step 5). `readPresets` keeps feeding `presetNames`, now read by the Sound section only.
- A click on a warning line: `soundLineClicked` no longer opens menus itself; it selects the instrument and asks Player settings to open the menu of its Source or Plugin row (step 5, `InspectorList::openRow`).
- "No headphones chosen": `hearsLineClicked` calls `onOpenMix (ownerId, true)` (step 7) instead of going to Edit and opening `showHearsMenu`. `showHearsMenu` (cpp:2214-2255) goes.
- Live light, one-way (owner, 2026-12-07): a click on a hollow light makes the instrument live (the player's other instrument goes to standby, as today); a click on a green light does nothing (its help says where standby is). Standby is set only in Player settings > Instrument > State (step 5).

### Step 4. The marker lane

`StagePanel::placeMarkers` (cpp:2680-2750) is rewritten to the rule in `03-stage.md` 4.3:
- Lane: 8 px in from the room's left, right and bottom. *L* = room width - 16.
- Width: *w* = clamp ((*L* - 8 (*n* - 1)) / *n*, 168, 240). If *n* x 168 + 8 (*n* - 1) > *L*: two lanes, players sorted by the centre x of their gear (`room.matOf`), odd places in the upper lane, even in the lower, each lane with its own *w* for its count.
- Height of a lane: its tallest marker (`idealHeight`); markers top-aligned; lanes 8 px apart.
- x: sort by wished-for centre (equal: lower member id first); left-to-right pass `x = max (wish - w/2, prevRight + 8, laneLeft)`; right-to-left pass `x = min (x, nextX - 8 - w, laneRight - w)`.
- The selected marker is drawn on top only for its outline; markers cannot overlap.

`RoomComponent` (`MainComponent.h:246`, `MainComponent.cpp`)
- New `void setFloorLimit (float y)` (component y of the lane's top, set by the Stage after placing the lane). `layoutMembers` draws each player no lower than 12 px above it: their drawn floor y is `min (pos.y, limit)` in image terms; `Member::pos` is not changed. `constrain` (cpp:172) uses the limit instead of `labelHeight + 50`, so a drag cannot push gear into the lane.
- Leaders: `StagePanel::paintOverChildren` (or the room's paint) draws, for each marker, a 1 px line in the identity colour at 60% (selection colour when selected) from the front-centre of `room.matOf (owner)` to the nearest point on the marker's top edge at least 12 px from its corners.
- While a player is dragged, `placeMarkers` runs on each `layoutMembers` so the marker follows and re-sorts.

Needs a look by the architect: `layoutMembers` is also what the old name plate code used; check nothing else reads the drawn floor position.

### Step 5. Player settings (the Stage's inspector, renamed and trimmed)

`StagePanel::Inspector`, `fillInspector`, `fillSections` (cpp:2049-2156), words (cpp:169-241)
- Words: "Inspector" becomes **Player settings** (panel header, help). `nothingSelected` / `nothingSelectedText` go.
- Shown whenever the band has players; not toggled (`showInspector`, `inspectorShown`, key I go; `isInspectorShown` callers in `MainComponent` and the test hook follow). Width keeps 280-380 by the divider.
- Selection is never empty while there are players: select the first player when the Stage first opens with none selected; `RoomComponent` click on empty floor no longer clears it; after `removeNow`, select the neighbour.
- Instrument section gains **State** (instruments with a live light only): a menu Live / Standby. Live calls the same code as the marker's light; Standby calls `setStandby (id, true)`. Disabled while recording.
- `fillSections`: delete the **Level** section (Main mix row, Open Main mix, Mute tick: cpp:2110-2124) and the **Output to mixes** section with Hears through (cpp:2126-2154). Delete `onOpenInMixer` and `words::openInMixer*`, `levelSection`, `mainMixLabel`, `mainMixName`, `levelRowHelp`, `muteLabel`, `muteTick`, `mixesSection*`, `mixRowHelp`, `own`, `hearsThrough*` (the Add sheet keeps its own words for its field).
- Sound section: under the Plugin row's name, the preset or kit (`presetNames`) as dim read-only text.
- The instrument list: rows made by `makeRow` become plain list rows: identity stripe, name, state as words ("live", "standby") and a warning dot; `letters` empty, `hasFader` and `hasMeter` false, no live light. Click selects.
- `InspectorList` gains `void openRow (const String& helpName)` (or by row index): finds the row and runs its click with its screen area, so a marker's warning opens the Source or Plugin menu here.
- Right-click on gear or a marker: `MainComponent::showPluginMenu (id, target, true)` (cpp:2750) is replaced for the Stage by a commands-only menu: Open plugin window, Drum pads... and Hi-hat pedal... (kit on Superior Drummer), Save player / Save again, Remove... . The plugin list, No plugin, Rescan and Add / Remove microphone leave it. `stage->onContextMenu` (cpp:1839) points at the new menu.

### Step 6. Mixes: the second homes go

`Source/MixerPanel.h/.cpp`
- **Wide / Narrow**: `narrow`, `wideButton`, `narrowButton`, `words::width*`, the test verbs `width` and `narrow`.
- **Send overview**: class `Overview` (cpp:544 to ~1330), `overviewPort`, `overview`, `stripsButton`, `overviewButton`, `overviewShown`, `showOverview`, key G, `words` "the Send overview" block (cpp:179-208), test verbs `view`, `cell`, `overview`.
- **Inspector**: `inspectorList`, `inspector`, `inspectorButton`, `inspectorShown`, `inspectorArea`, `showInspector`, `fillInspector` (cpp:2545-2805), key I, `words` "the Inspector" block (cpp:209-243), test verbs `inspector`, `inspectorrow`.
- **Strip sections**: in `fillChannel` the Input, Effects and Sends sections go (cpp:2141-2240): `Sections` enum, `sectionOpen`, `sendTargets`, `showInputMenu`, `showPluginMenu`, `inputPicker`, `hidden`, `inputTarget`, `clickSerial`, words for those sections, test verbs `section`, `send`, `sends`, `input`, `effects`. A strip has no sections.
- **M**: the M letter on Main mix strips and on folded summaries goes (`fillChannel`, `fillSummary`), with key M and `muteMainOnly`. Strips keep showing `muted` as dimming and "muted for everyone" on the plate in every mix (today only in player mixes). "muted for everyone" is a link: a click calls `onShowOnStage (id)` (MainComponent: select that instrument on the Stage and show the Stage tab); a hand cursor and its own help line.
- **Back to Main mix**: `backButton`, `words::backToMain`, `backHelp`.
- Group header double-click choosing a mix: goes (`groupHelp` words follow).
- **Song strip in the Main mix**: `collect` leaves it out when `selectedMix == 0`; `songMainSub`, `songMainHelp`, `songSendHelp` go. The band's facts line in the Main mix adds "Song playback: players' headphones only".
- **Main mix pinned strip**: `masterStrip` is hidden when `selectedMix == 0`; `mainStripSub`, `mainFaderName`, `mainFaderHelp`, `mainMeterHelp`, limiter words go (the shell has Output and Lim).
- **Player mix pinned strip**: `fillMaster` keeps only the fader, meter and plate (sub line = output name, read-only); the Output, Width and Click rows go.
- **Empty state**: `addButton` and `onAddPlayer` go; Go to Stage stays.

### Step 7. Mixes toolbar: output and click, one home each

`MixerPanel` toolbar (`resized` cpp:3002-3056, `fill`)
- New **Output / Hears through** control after Copy mix from: a menu button showing `outputOf (selectedMix)` ("No headphones chosen" for a player with none; the header band's warning and the Add player sheet's field use the same words), orange when `outputWarning` is not empty. Its caption reads "Output" in the Main mix and "Hears through" in a player's mix. A click runs `showOutputMenu (selectedMix, area)`.
- `showOutputMenu` (cpp:1540): each item gains who else plays there ("Outputs 3-4 · Yash's mix"), a single output "same sound in both ears", missing ones "(unavailable)". This replaces the inspector's output table.
- New **Hears the click** tick box (player mixes only, absent in the Main mix): `owner->mixClick`, `engine.setMixClick`. While the band click is off it is drawn dimmed with "(click is off: K)" after its words; it can still be ticked.
- Public `void openOutputMenu()` that opens that menu from the toolbar control (called later, after the tab is shown).
- `MainComponent`: the tab button, View > Mixes and Cmd 2 show the **Main mix** (`mixer->showMix (0)` before showing the tab); only the Mix link and "No headphones chosen" open a player's mix. `stage->onOpenMix` becomes `(int playerId, bool withOutputMenu)`; with `true` it shows the Mixes tab on that mix, then `MessageManager::callAsync` → `mixer->openOutputMenu()`.

### Step 8. Mixes strips fill the width

`MixerPanel::layoutStrips` (cpp:3099), `rebuild`, `ChannelStrip`
- *A* = viewport width (the window less the 100 px pinned strip in a player's mix, less 2 px for the line after each group). *n* = strips + folded summaries. *w* = clamp (floor (*A* / *n*), 64, 160). Above: plain background to the right. Below 64: 64 and the viewport scrolls; the pinned strip never does.
- `ChannelStrip`: `Size::wide` and `Size::narrow` become one vertical size that lays out by its own width (`widthOf` goes for these; `masterWidth`, `panelWidth`, `rowHeight` stay). From 80 px down: scale numbers become ticks, the peak read-out goes, the plate name truncates with an ellipsis. `shortName` (made by `shortNameOf`) is no longer needed and goes. No sections means no section header code is reached for these strips.
- Folded summaries are the same *w* as other strips.
- Recompute on: band change, fold, mix change, resize (today's `structure` string already covers the first three).

### Step 9. Words, docs and the test hooks

- Help texts that point to removed places (cpp words tables): "Press P", "Edit: click...", "Press 0 and unmute it in the Main mix" (now "Unmute it with M on *Name*'s marker on the Stage"), "Change it with More me in the toolbar or in the Send overview", "Choose another output on the mix's strip" (now "...in Hears through"), "Set it here or in a player's mix", `meterHelp` on the Stage (now ends "To change how loud it is, open the Mixes tab.").
- `docs/architecture.md`: the Stage and Mixer paragraphs (Perform / Edit, Lock levels, inspectors, `InspectorList` shared by both: now the Stage's only). `docs/redesign-status.md`: stage 3b row.
- Test hooks: see the next section.

---

## Code that goes, in one list

| File | Goes |
|---|---|
| `StagePanel.h/.cpp` | Perform / Edit (`editing`, `setEditing`, `isEditing`, buttons, P, Escape-to-Perform), level lock (`lockLevels`, `setLevelsLocked`, `locked`, `pulseUntil`), `narrowMarkers` and the two marker widths, marker `plus`, grip and header drag, row faders and value fields, the plugin / preset sound line for healthy rows, `showHearsMenu`, inspector Level and Output to mixes sections, `onOpenInMixer`, `showInspector` / `inspectorShown` / key I, toolbar Update / Save as new and the separate Next arrow, about 40 words |
| `MixerPanel.h/.cpp` | `Overview` class and all overview code (about 800 lines), the inspector (`fillInspector`, about 260 lines), Wide / Narrow, Input / Effects / Sends sections and their menus, M on strips and summaries, `backButton`, Main mix pinned strip and Song strip, pinned strip's rows, empty state's Add player, group-header double-click, keys G, I, M, about 80 words |
| `ChannelStrip.h/.cpp` | `faderLocked`, `lockedHelp`, `onLocked`; `Size::wide` / `Size::narrow` as fixed widths; `shortName` |
| `InspectorList.h/.cpp` | Nothing goes; gains `openRow`. Now used by the Stage only |
| `MainComponent.h/.cpp` | `cmdStageEdit`, `cmdStageInspector`, `cmdLockLevels`; `RoomComponent::canMove`; `onOpenInMixer`, `onAddPlayer` wiring; the Stage's use of `showPluginMenu` for right-click |

Expected size: StagePanel.cpp about 3770 → 3100 lines, MixerPanel.cpp about 3620 → 2200.

---

## Tests to update

Run one at a time, each starting its own silent test copy through `Tests/lr.py`; check afterwards that only `dist/Live Room.app` runs. Then the seven Studio regression tests (`studio_tracks`, `track_colours`, `nested_folders`, `track_buses`, `track_effects`, `track_effect_timing`, `track_main_level`), which do not touch these panels.

**`Tests/stage_tab.py`** (128 checks)
- Remove: every `stagetab mode` and `key P` step, the lock checks (`stagetab lock`, "locked fader does not move", the pulse), `stagetab fader` and `wheel` / `doubleclick` on a marker fader, the inspector Level / Output to mixes / Hears through rows (`inspectorrow` on them), "drag only in Edit" (now: drag works always, and not under 4 px).
- Change: `mixlink` checks drop "Perform and Edit alike"; `hearsline` now expects the Mixes tab on that mix with the output menu open (a new `mixertab dump` field `outputMenuOpen`), not Edit and the inspector.
- Add: the live light is one-way (a click on a green light leaves it live; Player settings > State > Standby puts it on standby); the meter help names the Mix link and the Main mix; markers never overlap each other for 1 to 8 players at 1240 and 1440 (from the dump's marker rects), never overlap any gear rect (`room.matOf`), two lanes appear at the documented counts; the marker dump has no fader; a healthy row has no line, a problem row has its line; warning click selects and names the row whose menu opened; Player settings has no Level or Output to mixes section; selection survives a click on empty floor; right-click menu has no plugin list; View menu has no Stage: Edit, Stage: Inspector or Lock levels (`windowdump`).
- Hooks: `stagetab mode`, `lock`, `fader` go from `StagePanel::test`; `stagetab dump` gains `lanes`, each marker's `rect` and `lane`, each gear `mat` rect, and drops `narrow`, `locked`, `editing`.

**`Tests/stage_shots.py`**
- Remove the Perform / Edit pairs (`narrow-perform.png` and the like), the locked-fader picture, and the inspector Level / Output to mixes pictures.
- Add pictures: 4 players at 1440 (one lane); 8 players at 1240 (two lanes); a player with three warnings; Player settings for a drummer; recording with a left-out instrument. Look at each one before calling it checked.

**`Tests/mixer_tab.py`**
- Remove: `view` (overview), `section`, `send` / `sends`, M on strips, `width`, inspector checks.
- Add: the tab button and Cmd 2 open the Main mix even after a player's mix was shown; the "muted for everyone" link selects the instrument on the Stage and shows the Stage; Hears the click is dimmed with "(click is off: K)" while the band click is off; an unset Hears through reads "No headphones chosen"; the toolbar's Output / Hears through shows and sets `mainOutput` / `mixOutput`; Hears the click sets `mixClick` and is absent in the Main mix; no pinned strip and no Song strip in the Main mix; strip width equals the formula for 3, 11, 17 and 18 strips at 1240 and 1440 (dump `stripWidth`, `scrolls`); a muted channel's plate says "muted for everyone" in the Main mix too; keys G, I, M do nothing; View menu has no Send overview.

**`Tests/mixer_shots.py`**
- Remove the Send overview, inspector (channel and mix), Narrow and Wide pictures and the `cell`, `inspectorrow`, `width`, `view`, `section` steps.
- Add pictures: Main mix with 3 players (capped width), Yash's mix with 4 players (filled), 8 players at 1240 (64 to 78 px, ticks), output menu open from the Stage's "No headphones chosen", the empty state.

**Hooks in `MixerPanel::test`**: `width`, `narrow`, `view`, `overview`, `cell`, `inspector`, `inspectorrow`, `section`, `send`, `sends`, `input`, `effects` go; `output` now drives the toolbar control; new `clicktick`, `openoutput`; `dump` gains `stripWidth`, `scrolls`, `outputText`, `outputMenuOpen`, `pinned` (none / mix).

---

## Not checked by this plan

The line counts and line numbers are read from `35e73a1`, not built. Whether the Stage's warning-to-menu hand-off (`openRow`) looks right with a real pop-up menu, and whether 64 px strips read well on the band's screen, can only be seen by hand in a test copy. The beginner-advocate should review the revised specs before step 1 and the built result after step 9.
