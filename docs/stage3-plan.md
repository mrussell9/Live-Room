# Redesign stage 3 (Stage tab): plan

Written 2026-12-07 by the architect from `Design/03-stage.md`, `Design/mockups/stage.html`, the code at `ab02cad`, `docs/redesign-status.md` and the owner's answers of the same day (section 2). A plan, not a build: no source file was changed and no app copy was run. Line numbers are as of that commit (`h` = `Source/MainComponent.h`, `cpp` = `Source/MainComponent.cpp`).

Rule for the whole stage, as in stage 2: a control is drawn only if the engine backs it today. Nothing in this stage touches the audio thread.

## 1. Scope: every control in spec 03

(a) backed today, build. (b) UI-only over existing engine state. (c) needs engine work: left out, not drawn. (o) left out, the owner's choice.

| Control (spec section) | Class | Stage 3 |
|---|---|---|
| Perform / Edit switch, P, Escape; empty room opens in Edit (3, 4.3) | b | Yes. Held by the panel, not the engine (section 3) |
| Add player button, Edit only (3) | a | Yes. Opens today's menu (cpp:3515-3576) until the sheet lands (step 9) |
| Previous / next scene, scene selector, Next read-out (3) | a/b | Yes: `stepScene`, `recallScene`, `currentScene` (Engine.h:758-767) |
| Update, Save as new, Cmd S / Shift Cmd S (3) | a | Yes: `updateScene`, `addScene` then rename, as `SetlistBar::saveNew` does (h:410) |
| Dot "scene edited", the Unsaved list, "Scene edited" in the help line (3, 8, 10) | c | Out. The engine is not told when a setting changes inside a plugin's window (no `AudioProcessorListener` in Engine), so "edited" could only be known by reading every plugin's state; Superior Drummer's takes about a second |
| Click, Tempo field, Time signature, Tap, beat lights (3) | a | Yes: `setClick`, `setBpm`, `setBeatsPerBar` (2/4 to 7/4, cpp:1197), `tapTempo`, `transport.beatInBar`. They replace `TransportControls` |
| Into selector, Record take with count-in and "Recording take n", one-second guard (3) | a | Yes: `RecordBandControl` (cpp:2212-2425) as it is |
| "Record to WAV files" (13) | a | Kept, moved: the old recorder (`Engine::startRecording`) goes to the gear menu's Recording group (cpp:3670-3672). Folding it into Record take is engine work (c) |
| Marker: stripe, name, one row per instrument: live light, name, M, fader, typed value, meter, peak hold, clip light (4.1) | a | Yes, on the shared strip in a new compact size (section 3). The meter is `Member::level`, after fader and mute. A click on a green live light puts it on standby (today's Live pill, cpp:830-836): the spec does not say, and nothing may be lost |
| Levels locked in Perform (15.2) | b | Yes, on by default (owner). In Perform a marker's fader and number show but do not move (drag, wheel, double-click, typing); meters, M, live lights and clip lights work. Edit unlocks. View > Lock levels in Perform turns it off; it is one flag. Phones are not affected |
| Marker phone light; inspector Phone read-out and section; "phone lost contact" (4.1, 5, 10) | c | Out, as in stage 2: the server keeps no phone-to-player link (`docs/protocol.md` section 3; `Remote::lastSeen` is by address only) |
| R on rows, red wash while recording (4.1, 10) | b, part | Yes if `Studio` can say which players a take records (enabling task E1). Today the rule is private (`bandToRecord`, Studio.cpp:1802-1811); the panel must not copy it. Without E1: left out |
| Sound line: plugin, loading, failed, no plugin, no input, MIDI device away (4.1) | a | Yes: `loading`, `loadError`, `plugin`, `inputChannel < 0`, `midiInputAway`. The kit or preset name after it, read-only, from a cache (`Member::seenPreset`; `presets::statusOf` at most once a second, never per frame). If that costs too much: plugin name only |
| Tuner: sound line, inspector row, chain block, T, "Mute while tuning" (4.1, 5, 10, 11) | c, o | Out everywhere (owner: not in stage 3). No tuner in the engine |
| Select by click (gear, amp, row); double-click opens the plugin's own window; click floor clears (4.2) | a | Yes. Selection becomes one instrument, not one player (today `select (stationId)`, cpp:86-92). For the drummer this is how Superior Drummer's window opens |
| Drag gear, drag amp, marker grip, right-click menu: Edit only (4.2) | a | Yes: gate `MemberComponent::mouseDrag` (cpp:102-114), the amp drag (cpp:322-330) and `onContextMenu` (cpp:98) on the mode |
| Marker plus button (4.1) | a | Yes: `Engine::attach`, the menu of `RigRow::showAddMenu` (cpp:937-970) |
| Perform at 125 / 150% (4.3) | b | Late step 10: a transform on the markers only. Can be cut |
| Inspector: player name, instrument name, instrument list (5) | a | Yes: `m->name` + `touch()` (cpp:812-819), `setInstrumentName`, the compact rows |
| Picture choice (5, 15.13) | b | Late step 10: `Member::model` + `touch()`. An electric guitar is offered the three electric pictures only: model 3 is what makes a guitar acoustic (Engine.h:12, 465) |
| Signal chain blocks (5) | b | Late step 10, without the tuner block: input, plugin, level, mixes |
| Input: Source menu (5) | a | Yes: the menu `ChannelControls` builds (cpp:650-793), borrowed as the Mixer does (MixerPanel.h:163-166) |
| "Play it: free inputs with live meters"; Level in (5, 7) | c | Out. There is no meter before the plugin and none per interface input |
| MIDI: Activity, MIDI monitor button (5) | a | Yes: `drumHits`; the button opens today's MIDI monitor |
| Sound: Plugin menu, Window button, Amp in room (5) | a | Yes: `assignPlugin`, `clearPlugin`, `openEditor`, the amp code of cpp:853-874 |
| Kit setup (5) | a | Not summaries: for a drummer, two buttons, **Drum notes...** and **Hi-hat pedal...**, opening today's windows (`showDrumNotes`, `showHatPedal`, cpp:3445-3487) |
| Drum kit editor in the lower zone, all three tabs, key E (6) | o | Out. Today's three windows stay as they are |
| Heard as Plugin / Kit's own sound (5); piece Level, velocity curve, hi-hat positions, Hits follow the pedal, Back to kit defaults (6) | o | Out: no desktop copies of the phone's drum tools. They stay on the phone |
| Preset chooser with previous / next and "edited" (5) | o? | Out for now. It is in the same owner's question (15.4) and the same reasoning holds (the plugin's own window has it), but the answer named only drum tools: lead to confirm. If wanted it is one inspector row: `presets::listFor`, `statusOf`, `load` are public |
| Level section; Output to mixes; Open in Mixer (5) | a | Yes: `setGainDb`, `setMuted`, `sendDb` / `setSendDb`, `showMixer (true, 0)` with the channel selected |
| Save player; Remove... (5) | a | Yes: `saveMember`, `removeMember`, each remove after a confirm. "Undo brings them back" is (c): there is no undo outside the Studio; the confirm says to save the player first |
| Add player sheet (7) | a/b | Step 9: saved players with Forget, six tiles, name, input (menu, no meters), sound (first of `pluginChoices` made for the type; `addMember` assigns none, Engine.cpp:1072), Hears through (`setMixOutput`), "Show the phone code" |
| First-run guide; "Set up the room..." (7) | c | Out: it rests on input meters and a test tone. The empty room gets one button, Add player |
| Scenes popover: rows, recall, rename, drag to reorder, Update, Save as new, Rename, Delete... (8) | a | Step 8: `renameScene`, `moveScene` (one place at a time), `deleteScene` after a confirm (no undo) |
| Revert (8) | a | Yes: it is `recallScene (currentScene)` |
| Linked song per scene (8) | c | Out, row not drawn. `Scene` is `{ name, band }` (Engine.h:752-756) |
| Tempo per scene (8) | a, read-only | A scene already keeps `bpm`, `beatsPerBar` and click (Engine.cpp:2975-2977) and sets them on recall (3157-3159). The row shows it; it is changed by Update |
| Narrow markers, toolbar shedding (9) | b | Yes, for 1240 and wider. Collision: slide, then narrow |
| Solo, S (15.9); leaving a player out of a take (15.10); a pedal or note for the click (15.15) | c | Out |
| Keys (11) | | P, Escape, I, Shift Cmd N, arrows, M, Return, Cmd Return, Delete, Shift T, Page Up / Down. Out: E, T, Cmd Z, Cmd . |

**Left out, the owner's choice: spec section 6.** No docked Drum kit editor and no new desktop drum tools in stage 3. Drum notes, Hi-hat pedal and MIDI monitor stay the floating windows they are (`DrumNotesPanel`, `HatPedalPanel`, `MidiMonitor`), reached from the inspector in Edit, the Edit right-click (cpp:3611-3612) and the Window menu (cpp:3310). They already draw with stage 1's tokens; no restyling is planned.

**Recorded for later, should the editor come back.** The engine has the phone's drum tools (`Engine::setDrumCurve`, `setVelocityCurve`, `setHatStarts`, `setHatFollow`, Engine.h:611-633; `superior::withLevel`, `withPadLevel`, `withKitDefaults`, `loadPreset`), but the rules around them are file-local in Remote.cpp (203-235, 422-465, 488-505, 577-626, 2011-2036). A desktop editor must not copy them: first move them into `drumnotes::` (DrumNotes.h/.cpp) so phone and desktop call the same functions.

**Scene tempo against "the song's tempo is the only tempo": not verified.** The Studio follows the band's tempo only while the song has no clips (Studio.cpp:425-447). What a scene recall with another tempo does to a song that has clips was not traced. audio-engine to state the rule before Linked song is built; stage 3 changes nothing here.

## 2. The owner's questions (spec section 15)

**Answered.** 1: Add player only in Edit. 2: levels locked in Perform by default, with the View switch. 3: no tuner in stage 3. 4: no drum kit editor, no desktop copies of the phone's drum tools; today's windows stay. 6: follows from 4, nothing is docked. 7: 1240 minimum. 12: the room at half brightness as designed (42% colour, 46% brightness, gear 80%, kept as three constants). 15: Space plays, K is the click. 5 no longer arises (the pedal bar stays in its window, unchanged). Not buildable today, so no default: 9, 10.

**Still open, with the default built if there is no answer.** None blocks a step.

| Q | Default, chosen to be easy to reverse | To reverse | Step |
|---|---|---|---|
| 4, presets only | Preset chooser left out; the name shows read-only on the sound line | Add one inspector row | 7 |
| 8 Many players | No limit; slide, then narrow, then overlap with the selected marker on top | Layout only | 6 |
| 11 Scenes | Revert yes; tempo read-only; Linked song and "what changed" out | Linked song is one row and one `Scene` field later | 8 |
| 13 Picture choice | Build, last | Cut it from step 10 | 10 |
| 14 Return makes live | As proposed; `Go to start` is Studio-only (cpp:2501) | One line | 7 |

## 3. Integration

**What goes, what stays.**
- Go: `MemberStrip` and `RigRow` (h:311-364; cpp:795-1164), `SetlistBar` (h:398-425; cpp:1330-1527), `TransportControls` (h:366-396; cpp:1167-1327) with `showTransport` and `pinPanel ("transport")` (cpp:3428, 3499-3501; Main.cpp:783-794), the name plate (`paintPlate`, cpp:250-294, `labelHeight`), the empty card (cpp:224-240), the toolbar members `transportButton`, `clickButton`, `addButton`, `setlist` (h:644-646, 658) and `toolbarArea` (cpp:2709-2719, 2761-2772, 3081-3084).
- Stay: `RoomComponent` and `MemberComponent` (the room, sprites, mats, backline, `layoutMembers`), `ChannelControls` as the builder of the input and plugin menus, `RecordBandControl`, `showPluginMenu` (the Edit right-click), the three drum windows with `showDrumNotes`, `showHatPedal`, `showMidi` and `drumWindow`, `hatWindow` (h:600-604, 670-671), `MasterControls` (shell).
- New: `Source/StagePanel.h/.cpp`, a `StagePanel` that owns the room, as `MixerPanel` owns its strips. `MainComponent` holds `std::unique_ptr<StagePanel> stage` in place of `room` and `strip` (h:641-642); every `room.` and `strip.` call moves behind it (cpp:2605-2607, 2631-2642, 2782-2783, 2991, 2995, 3059, 3106-3107, 3157, 3331, 3571-3574; h:596). `StagePanel.h` includes `MainComponent.h`, never the reverse. Its words sit in one table at the top of the .cpp (spec section 12), as `MixerPanel.cpp:13` does.

**The compact strip.** Add `Size::row` to `ChannelStrip` (ChannelStrip.h:26): one 26 px row, left to right a live light, the name, the letters, a horizontal fader, the value, a horizontal meter with the clip light. It reuses the strip's state (fader, typing, clip latch, peak hold, callbacks) and its drawing parts (`drawFaderCap` and `ui::drawMeter` already take `vertical = false`; `drawFaderCap` already has `enabled`). New in the strip: a branch in `layout()` (ChannelStrip.cpp:222-308) and in the fader drag (776-826); a `live` value (none, hollow, green) with `onLive`; a `faderLocked` flag that stops drag, wheel, double-click and typing, draws the cap as disabled and gives the help line "Locked while performing. Press P to change levels." The narrow marker is the same row with `hasFader = false`. A marker (`StageMarker`) is a header plus rows, and draws the 17 px sound line itself, so the strip stays general. The inspector's instrument list uses the same rows. The Studio's track headers (stage 4) are the third user.

**The inspector and one selection.** The Mixer's inspector is a `ChannelStrip` in `Size::panel` with two tables of closures (MixerPanel.h:148-154; `fillInspector`, MixerPanel.cpp:2564). Lift that into a small shared `InspectorList` (viewport, panel strip, `addSection`, `addRow (row, click, value)`), move the Mixer onto it in the same commit, and build the Stage inspector on it: 300 px, divider 280 to 380, a footer outside the scroll for Save player and Remove. Selection: `StagePanel::selectedId` is an instrument's id; the player is its owner. `MixerPanel` gains `selected()` and `selectChannel (int)` (its `select` is private, MixerPanel.cpp:2884). `MainComponent::showMixer` (cpp:3097) hands the selection across in both directions; `selectMember` and `--select` (h:596; Main.cpp:640) keep working.

**Perform / Edit.** `StagePanel::editing`, a plain bool: not in the engine, not in `session.xml`, not sent to phones. It starts as Perform; an empty band forces Edit. The inspector exists only in Edit, so with Lock on no level can be moved from the Stage in Perform. Panel state (inspector shown and its width, Lock levels, the Perform size) goes in `<data>/stage-view.xml`, the same idea as the `hide-help` flag (cpp:2610, 2938). Trade-off: it is not saved with the band, so it never touches a scene or the installed app's session.

**No lower zone in stage 3.** The Stage is toolbar, room and (Edit) inspector. The drum windows keep their own code paths, so `--drum-notes`, `--hat-pedal` (Main.cpp:798-845) and `Tests/hat_window.py` are untouched; only the way in changes: `RigRow`'s "MIDI tools" menu (cpp:909-935) becomes inspector buttons. `showMidi (from)` (cpp:3439-3443) is given the inspector as its anchor.

**Stage 1 shell.**
- Toolbar: the Stage brings its own 32 px bar, as the Mixer does; `MainComponent` keeps only `recordBand`, placed at the right through a `toolbarRightReserve` (cpp:2544, 2776-2780).
- Help line: every part sets `ui::setHelp`; a panel message goes through an `onMessage` like the Mixer's (cpp:2547, `mixerIdle`, cpp:2914). `MemberStrip`'s sentence (cpp:1148-1155) was stage 1's "old hint band" and goes with it.
- Keys: add `if (! studioShown && ! mixerShown && stage->keyPressed (key)) return true;` beside the Mixer's (cpp:3031); delete the scene arrows (cpp:3034-3039) and the "arrow key" words in two tooltips (cpp:1396, 1398). `M` reaches the panel because the menu's `M` is Studio-only (cpp:2476). Give `cmdTap` Shift T (cpp:2507). `cmdAddPlayer` (cpp:3380) and `cmdSaveScene` (cpp:3403) call the panel.
- View menu (cpp:3290): Stage: Edit / Perform (P), Inspector (I), Lock levels in Perform.

**Refresh and threads.** Same rule as the Mixer: `refresh()` sets `stale`; `tick()` at 30 Hz compares a structure string and rebuilds markers only when the band changed, else fills values, then ticks each row (cpp:2991-2995, 3059-3063). `Engine::setGainDb` sends no change message (Engine.cpp:1945-1950), so the panel marks itself stale after its own setters, or the inspector's Level would lag the marker. The room is no longer repainted for meters: `refreshMeters` (cpp:574-581) goes, each row repaints itself. The toned room picture is made once and kept, as `standbyPicture` is (cpp:27-40), never filtered in `paint`. No `Member*` is kept between calls.
- Level, mute, live, sends: the atomics and ramps stage 2 described (`docs/stage2-plan.md` section 3). Nothing new, no added latency.
- **No architect real-time review is needed for stage 3.** One is needed before any of these is built: a tuner, an input meter, folding the WAV recorder into Record take, a click toggled by a MIDI note. E1 is a message-thread read.

**Test hook.** `do stagetab <words>` in StudioTest.cpp beside `mixertab` (332-341) calls `String MainComponent::testStage (const StringArray&)`, which shows the Stage and returns `stage->test (words)`; `hover`, `unhover` and `windowkey` (cpp:3124-3147) move into a helper both use. Words: `mode perform|edit`, `select <id|none>`, `inspector on|off`, `live <id>`, `mute <id> on|off`, `fader <id> <dB>` (through the row's own callback, so the lock applies), `send <id> <mix id> <dB>`, `lock on|off`, `scene recall|update|new|rename|move|delete|revert ...`, `popover on|off`, `tempo <bpm>`, `signature <n>`, `add <type>`, `remove <id>`, `drag <player id> <x> <y>`, `key <description>`, `dump <file.json>` (mode, lock, selection, toolbar items shown, scene and next; per marker its player, rectangle, narrow or not, and per row id, name, live, standby, muted, locked, fader dB, sound line and its dot, R, the fader's rectangle; the inspector's sections and rows). Pictures go to `Design/build/stage3/`, compared with `Design/previews/stage.png` (the drum kit preview no longer applies).

**Phone sync.** No protocol change. Mac to phone: the panel changes the band only through the engine's setters, so `/state` (rebuilt ten times a second) carries it within about 300 ms. Phone to Mac: commands end in `touch()` or `sendChangeMessage()`, which reach `changeListenerCallback` (cpp:2982) and `stage->refresh()`; a marker's fader follows the phone within a frame or two, locked or not. A phone light needs a phone-to-player link in the server: a companion-sync task, not in this stage.

## 4. Build order

Each step builds in `build-drums` and is committed alone on `redesign`. ux-designer builds; beginner-advocate reviews after steps 5 and 7 and at the close. One enabling task runs beside steps 1 to 5: **E1** (studio-features: `bool Studio::isRecordingMember (const String& uid) const`, read from the takes being recorded).

1. **`StagePanel` owns the room and the old strip.** Add the files to `CMakeLists.txt` after line 27. No visible change.
2. **Test hook** (`do stagetab`, a first `dump`); qa-tester starts `Tests/stage_tab.py`.
3. **The Stage's own toolbar.** (a) Perform / Edit switch, Add player, Click, Tempo, Time signature, Tap, beat lights; `TransportControls` goes, the WAV recorder moves to the gear menu. (b) Scene arrows, selector, Next, Update, Save as new; the selector opens a plain menu holding recall, Rename, Move earlier / later and Delete, so nothing of `SetlistBar` is lost before step 8; `SetlistBar` goes. Keys: P, Escape, Shift T; arrows no longer change scene.
4. **Compact strip** (`Size::row`, live light, `faderLocked`) in `ChannelStrip`; the room toned and anchored to the floor.
5. **Markers replace name plates.** Rows with live light, M, fader, value, meter, clip; sound line; selection by instrument; Lock levels (on) with its View switch; the new empty state. The old strip now shows in Edit only.
6. **Perform and Edit in the room.** Drags and right-click only in Edit; grip and plus; narrow markers and collisions; controls disabled while recording; R and the red wash (if E1 is in).
7. **Inspector (I).** `InspectorList` shared with the Mixer, then every backed section of the table, with the drum window buttons; `MemberStrip` and `RigRow` go. Keys: I, arrows, M, Return, Cmd Return, Delete. Selection shared with the Mixer.
8. **Scenes popover.**
9. **Add player sheet.**
10. **Signal chain, picture choice, Perform size.** One commit each.
11. **Close.** Pictures against the mockup; update `docs/architecture.md` section 9, `docs/redesign-status.md` and this file.

Can be cut late with nothing half-drawn: each commit of 10; 9 (the menu stays); 8 (step 3b's menu stays); R and wash in 6.

**`Tests/stage_tab.py`** (qa-tester; silent, a copy of the real band, no kit):
- Lock: in Perform, by default, a real `mouse window` drag on a marker fader (rectangle from `dump`) and `fader <id> -12` both leave `/state` alone, while `mute` sets `muted`; in Edit the same drag changes `db`; with `lock off` it also moves in Perform. The setting survives a restart.
- Marker: `live` on a standby instrument swaps who is on standby; a member with no input reads "No input chosen"; a made-up missing MIDI device reads "... not connected" (`midiInput` test command).
- Phone to Mac: `volume`, `mute`, `live`, `rename` commands show in `dump` within 0.5 s, in Perform with Lock on too.
- Mode: in Perform a `drag` leaves `pos` alone and `dump` lists no Add player, Update or inspector; in Edit it moves. An empty band opens in Edit. P and Escape switch; `/state` is the same before and after.
- Keys: Left / Right walk players, Up / Down instruments, Page Down recalls the next scene and Right does not, Return makes a standby instrument live.
- Scenes: new, rename, move, update, delete and revert agree with `/state`; revert puts a changed level back.
- Selection: select on the Stage, `do tab mixer`, the Mixer's `dump` has the same channel selected, and back.
- Inspector: a mix row sets that player's send and no other; Remove asks first; removing the selected player while the inspector shows them does not crash; Save player appears among saved players; for the drummer the two drum buttons open their windows (`drumNotes()`, `hatPedal()` not null).
- Recording: `do recordband` shows R on live rows only (E1) and disables Add player; Stop clears it.

**Regressions to rerun** after steps 3, 7 and 11: `mixer_shots`, `mixer_tab`; the seven Studio tests (`studio_tracks`, `track_colours`, `nested_folders`, `track_buses`, `track_effects`, `track_effect_timing`, `track_main_level`); and those that touch the Stage or its drum windows without a kit or sound: `hat_window` (it drives `--select`, `--hat-pedal`, `--hat-shot` and `/hattrace`, which stay; only its header comment names the bottom bar's "MIDI tools" button, which goes), `midi_input`, `audio_source`, `no_stand_in`, `drum_sound`. Remote.cpp and the drum code are not touched, so `drum_settings`, `pad_levels`, `my_kit`, `kit_other_library` and the phone-page tests are a once-only check at the close. Not for this stage: `hat_record` (needs the kit), `second_input` part two (needs the device).

## Lead's decisions after the beginner-advocate review (2026-12-07)

Taken from the advocate's review; they override the sections above where they differ.

- **Cut:** Perform at 125 / 150%; the signal chain blocks; picture choice; the read-only tempo row per scene (the Update help says tempo is saved too). Plugin preset chooser stays out (the plugin's window has it).
- **Kept:** R lights (E1 landed, 9777266: `Studio::isRecordingMember`, `wouldRecordInBandTake`); step 9, the Add player sheet.
- **After any add:** stay in Edit, select the new player, open the inspector with Input expanded. The marker's orange "No input chosen" opens the Source menu; "No plugin" reads "No sound chosen" and opens the plugin menu.
- **Inspector, the player's own mix:** a "Hears through" output menu (`setMixOutput`), so headphones can be set without the Mixer.
- **Live light:** clicking a green light puts it on standby in Edit only. In Perform it says "Already live. To silence it, press M."
- **Locked fader:** on drag, wheel or double-click: help-line message "Levels are locked while you perform, so a stray click can't change them. Click Edit (or press P) to change them. Players can still change their own from their phone.", one pulse of the Perform / Edit switch, greyed cap. Hover: "Locked while performing. Press P to change levels. Phones can still change it."
- **Record take** with a live row that has no input or no sound: the help line names them ("Yash has no input chosen and won't be recorded").
- **Empty Stage:** title "The room is empty"; "Add each person in the band. Then choose the input they plug into and the sound they play through."; primary button Add player; a line "Sound plays through: <device>. Change..." opening Audio settings, orange when it is the built-in speakers. Disabled Record take and scene arrows say "Add a player first."
- **Words:** "Drum pads..." (help "Choose which sound each pad on your kit plays.") for the Drum notes window's button; the old recorder in the gear menu is "Write WAV files (separate from Record take)..."; Remove / Delete scene confirms say "This can't be undone." (Remove adds "Save player first to add them back later."); Source help "**Input** Where Yash's guitar plugs in: the number on the interface's front. · Click: choose". No help text mentions Cmd Z, a tuner, phones lights, input meters, Linked song, scene-edited, or the drum kit editor; keys E and T are not used.

## What was built (2026-12-07)

Commits on `redesign`: steps 1 to 4 (9f89e65, f54027a, a968a19, 4dde355), 5 and 6 together (e0811fe), 7 (a19645a), 8 (73bead8), 9 and the close (after it). `Tests/stage_shots.py` holds the checks listed above that a test copy can make (it is the `stage_tab.py` of this plan, with pictures); it passes, as do `mixer_shots.py` and `mixer_tab.py`.

Cut, as the lead decided: step 10 (signal chain, picture choice, Perform size), the preset chooser, the tempo row per scene, the tuner, the drum kit editor, the phone light and phone section, Linked song, the scene-edited dot and the Unsaved list. Also left out, because nothing backs them yet: input meters (the Add player sheet's input is a plain menu with "Later"; the inspector does not open a list of free inputs when none is chosen), MIDI activity in the inspector (the MIDI monitor button is there), undo for Remove and Delete scene (they confirm instead), the "Set up the room..." first-run guide (the empty Stage has Add player and the audio device line only).

Differences from the spec worth knowing:
- The inspector's Output to mixes lists each player's mix but not the Main mix: the Main mix level of an instrument is its Level, one section up, and showing it twice under two names was judged more confusing than useful.
- The scenes popover's Update and Save as new are offered in Perform too (the toolbar hides them there); spec section 9 already keeps Save as new in the popover.
- The popover is a CallOutBox; a test copy, never the app in front, opens it pinned (not modal), as the phones panel is pinned for pictures.
