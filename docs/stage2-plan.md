# Redesign stage 2 (Mixer tab): plan

Written 2026-12-07 by the architect from `Design/04-mixer-and-phone.md` part 1, the code at `1ac73a4` and `docs/redesign-status.md`. A plan, not a build: no source file was changed. Line numbers are as of that commit (`h` = `Source/MainComponent.h`, `cpp` = `Source/MainComponent.cpp`).

Rule for the whole stage: a control is drawn only if the engine backs it today. Nothing in this stage touches the audio thread.

## 1. Scope: every control in spec 04 part 1

(a) backed today, build. (b) UI-only over existing engine state. (c) needs engine work: left out, not drawn.

| Control (spec section) | Class | Stage 2 |
|---|---|---|
| Mix selector, keys 0-9, identity stripe (1.3) | a | Yes. A ninth player (`mixIndex < 0`) gets a disabled button with the "eight mixes" help text |
| Phone mark, "adjusting" ring, Phone rows in inspector (1.3, 1.8, 1.9) | c | Out. The server keeps no phone-to-player link (`docs/protocol.md` section 3) |
| More me (1.3) | b | Yes, as a stateless ganged move (below). Disabled in the Main mix |
| Copy mix from (1.3) | b | Yes: copies send levels only. One menu item for the Main mix ("Reset to Main mix" is the same action, so it is not a second item). "Undo copy" in the same menu |
| Output and Click in the toolbar (1.3) | a | Not in the toolbar: the recorded decision puts them on the mix strip and in the inspector |
| Strips / Send overview, G (1.7) | b | Yes, as a late step (8); nothing else depends on it |
| Wide / Narrow, section collapse, group headers (1.3, 1.4) | UI | Yes. Short names are made automatically; an editable short name needs a stored field (c), out |
| Collapsed group summary strip (1.4) | b | Yes, late (step 7): M acts on all (Main mix only), meter shows the loudest |
| Input slot (1.4) | a | Yes: `setInput`, `setInputPair`, `setMidiInput` through the menu `ChannelControls` already builds (cpp:649-760) |
| Effects slot (1.4) | a, part | One slot: the instrument's plugin. Light = loaded / loading / error; click = plugin menu; double-click = `Engine::openEditor`. Bypass by the light, "+" for a second effect and reorder are (c): a `Member` hosts one plugin, the engine has no bypass. Out |
| Sends bars on Main-mix strips (1.4) | a | Yes: `Engine::sendDb` / `setSendDb`, one bar per player |
| Pan (1.4) | c | Out. `Row::Kind::pan` stays in `ChannelStrip` for the Studio, unused here |
| M, Main mix (1.4) | a | Yes: `Engine::setMuted`. Option-click = all |
| M in a player's mix; "Muted in this mix only"; Opt M (1.4, 1.9, 1.10) | c | Out. In a player's mix there is no M button; a channel muted for everyone shows a dimmed name and "muted" on its plate |
| S, solo-safe, Cmd-click, Opt S (1.4, 1.10) | c | Out everywhere |
| Fader, typed value, peak read-out, clip light, peak hold (1.4) | a | Yes. Main mix: `setGainDb`; a player's mix: `setSendDb`. The meter is `Member::level`, which is after the channel's fader and mute (`docs/architecture.md` section 2), in every mix. The help text must say that, not "before the fader" |
| Name plate, **me** tag, standby dimming (1.4) | a | Yes. "Me" = the channel's holder is the mix's owner, the rule `/state` uses for `mine` (Remote.cpp:1571) |
| Song strip (1.4 Room group) | a, part | Yes. A player's mix: fader = `sendDb(owner, Engine::studioChannelId)`. Main mix: Sends bars only, no fader, meter or M (the engine has none for it). This is the first desktop control for that level |
| Click strip (1.4) | c | Out: per-mix click is on/off only. It stays a tick on the mix strip |
| Kit pieces (1.4) | - | Out (optional in the spec, owner's question 6) |
| Pinned mix strip: Output menu, Click tick, fader, meter (1.5) | a | Yes: `setMixOutput`/`setMainOutput`, `setMixClick`, `setMixLevelDb`/`setMasterDb`, `mixMeter`/`masterLevel` |
| Stereo / Mono switch (1.5) | c | Out; show the width as words only ("Stereo", "Mono: single output"). See the mono finding below |
| Mix M, Output master M (1.5) | c | Out |
| Output master strip (1.5) | a | One pinned strip, per the recorded decision. In the Main mix it is the Output master (`masterDb`, Lim light from `Engine::limiterDb`). In a player's mix only that mix's strip is pinned: the master does not act on player mixes and stays in the shell |
| "Editing Yash's mix": lit button, tinted band with "Editing", washes 7/20%, Back to Main mix (1.6) | UI | Yes |
| Warnings: mix off, shared output, output unavailable (1.9) | a | Yes: `mixOutput < 0`, `Engine::sharersOf`, `outputChoices()` |
| Empty state (1.9) | a | Yes, with Go to Stage and Add player. "Set up the room..." has no guide behind it: out |
| Inspector (1.8) | a/b | Yes, last step (9), backed rows only: name, state (read-only), input, plugin slot with Open, level, M (Main mix), "In each mix" rows; for a mix: output, width as words, the output table, mix level, More me, click, Copy. Out: input Signal meter (only the post-fader level exists), presets, Add effect, Recording section, Phone, Clear more me |
| Keys (1.10) | | 0-9, G, I, Left/Right, Up/Down, M (Main mix), Return. Out: S, Opt S, Opt M, Cmd C/V on a mix, Cmd Z |

**Mono per mix: plumbed on the audio thread, not in the engine's state.** `MasterProcessor` folds a mix when `mixMono[mix]` is set (Engine.cpp:456-462, 669) and the Main mix when `mainMono` is (Engine.cpp:618). But `Engine::updateMixer` sets both only from the output code (Engine.cpp:2353, 2366-2367). There is no `Member` field, nothing saved, nothing in `/state`. A switch needs a small message-thread task for audio-engine (a `mixMono` field, a setter, save/load, `mono || single output`), with no audio-thread change. Until then, no switch.

**Undo: only in the Studio.** `UndoManager` appears only in `Studio/Project.h/.cpp`. The Edit menu's Undo and Redo are Studio-only commands (cpp:2902-2903, 3576). No mix or engine setting can be undone. So Cmd Z does nothing on the Mixer tab in stage 2. Copy mix keeps its own one-step copy of the send levels it replaced, offered as "Undo copy" in its menu and named in the help line after a copy. Trade-off: less than the spec's "Undo brings the old mix back", but honest and testable; a real mix history is a data-model task for later.

**More me, stage 2 definition (owner's open question 1; this is the option that needs no engine work).** `moreMe(mix)` = mean send level of the owner's own channels minus mean send level of everyone else's, in dB. `setMoreMe(mix, x)` moves every own channel by the same amount with `setSendDb`, limited so that no channel hits -60 or +12 (their differences are kept and the move can be reversed). Double-click = 0 = even. The player's faders visibly move, and the phone shows the same levels. The slider is -12 to +12 and pins if the real value is outside. Both functions stay private to the panel, so a stored offset can replace them later without touching the screen. Trade-off: simple and phone-consistent now, against "Clear more me is exact" in the stored version.

## 2. Keep the unfinished files

Keep both; fix, do not restart.

- `Source/ChannelStrip.cpp` already compiles: checked with the exact `build-drums` compiler flags in syntax-only mode (no output written), exit 0, no diagnostics from its own two files. `Source/MixerPanel.h` also parses, once the old class of the same name is out of the way (checked from a scratch file that renames the old one).
- The strip's design is right for a shared component: it knows nothing of the engine (values in, callbacks out), is one component drawn with plain rectangles, ignores incoming values while its fader is dragged (ChannelStrip.cpp `setFader`), and follows the fader law the old strip had (-60 to +12, 0.1 steps).
- One robustness fix in `ChannelStrip`: `pressed`, `over` and the typing callback hold section and row indexes (ChannelStrip.cpp `mouseDrag`, `mouseUp`). If the owner calls `contentChanged()` with fewer rows during a drag or while a send is being typed (a player removed from a phone), they index out of range. `contentChanged()` must end typing and drop `pressed`/`over` when those indexes are no longer valid. And the panel must update row values in place, calling `contentChanged()` only when the rows themselves change.
- `MixerPanel.h`: nothing in it assumes pan, solo, per-mix mute or phones. Remove `ComboBox outputBox` and `ToggleButton clickBox` (toolbar copies, against the recorded decision; `showOutputMenu` and a tick row on `masterStrip` replace them). `fillSummary`: M only. Add a helper for identity colour (`studio::colourSchemes()[engine.studioColourScheme].colours[(int) type]`, Studio/Project.h:254-259) and one for "is mine". Keep `hidden` + `inputPicker`: take `inputBox.getRootMenu()` / `pluginBox.getRootMenu()` after `refresh()`, show that menu at the slot, and apply by `setSelectedId (id, sendNotification)`; never show the hidden boxes. Declare the `Grid` and inspector members only when their steps arrive.

## 3. Integration

**The name clash.** The old tab is `class MixerPanel` with `FaderStrip` (h:426-482; cpp:1528-1961). The new header has the same class name and includes `MainComponent.h`, so the old pair must be deleted in the same step that adds the new one.

- h:214-216: add `class MixerPanel;`. h:701: `MixerPanel mixer { engine };` becomes `std::unique_ptr<MixerPanel> mixer;` (as `recordBand` is; `~MainComponent` is already out of line). `MainComponent.cpp` includes `MixerPanel.h`; `MainComponent.h` must not.
- cpp:2974: `mixer = std::make_unique<MixerPanel> (engine); addChildComponent (*mixer);` and set `onGoToStage` (`showMixer (false)`) and `onAddPlayer` (`showMixer (false); showAddMenu();`). This is before `showMixer (false)` (cpp:3034) and the first `changeListenerCallback` (cpp:3070), which both use it.
- `mixer.` becomes `mixer->` at cpp:3201, 3413, 3480, 3520, 3525, 3539.
- Toolbar: the Mixer brings its own 32 px toolbar (direction 1.4), so the shared Stage toolbar must go on this tab: cpp:3188 `toolbarArea` empty when `studioShown || mixerShown`; cpp:3498 `bar = ! studioShown && ! mixerShown`. Consequence to confirm with ux-designer: no Record take, tempo or setlist buttons on the Mixer tab; R, K and Space still work and the shell shows recording and Stop.
- Keys: cpp:3443, add `if (mixerShown && mixer->keyPressed (key)) return true;` before the setlist's Left/Right (cpp:3451-3456), so arrows select channels here. `M` reaches the panel because the menu's `M` is Studio-only.
- `showMixer (true, id)` (cpp:3512-3525) keeps calling `selectMix`, so opening the tab lands on the Main mix (the safe default) and `--mixer <id>` (Main.cpp:770-772) still works.
- `CMakeLists.txt`: add `Source/ChannelStrip.cpp` and `Source/MixerPanel.cpp` to `target_sources` (after `Source/MainComponent.cpp`), then `cmake -S . -B build-drums`.

**How refresh and tick are driven.** Unchanged callers: `MainComponent::changeListenerCallback` calls `refresh()` on every engine change message (cpp:3413); `timerCallback` calls `tick()` at 30 Hz while the tab shows, straight after `engine.updateMeters()` (cpp:3470-3480). New rule: `refresh()` only sets `stale` (a phone drag sends about 14 change messages a second). `tick()` does the work: if stale, compare a structure string (mixes, channels with names, plugin state, view, width, open sections, folded groups) and `rebuild()` only when it differs, else `fill()` values in place; then each strip's `tick()`. The panel's own setters call `later()` too, so Sends bars and inspector rows follow a fader. Strips are never rebuilt for a value change, so a drag is never cut off.

**Threads.** Everything the panel reads and writes is on the message thread.
- Meters: `Member::level`, `Member::mixMeter`, `Engine::masterLevel`, `limiterDb` are plain floats written by `Engine::updateMeters` (Engine.cpp:2714) on the message thread from the processors' atomics. No cross-thread read in the UI.
- `setSendDb`, `setMixLevelDb` (Engine.cpp:2233-2252) write the member, then `updateMixer` stores atomics (`setSend`, `setMix`); the audio thread ramps to them across one block (Engine.cpp:650-651, 659). No lock, no allocation, no graph change. `setMix` stores four atomics one by one, so one block can see a mixed state; with the ramps this is inaudible. More me and Copy mix make several `setSendDb` calls per move; the same holds (at worst one block with some channels moved).
- `setMixOutput`, `setMainOutput`, `setMixClick`, `setMuted` go through `touch()`; an output change rewires master to the outputs (Engine.cpp:2388-2412), as today. It is a menu choice, never a continuous control.
- Never keep a `Member*` between calls: members are deleted on band changes. Callbacks capture ids and call `engine.find (id)`, as the old panel did.
- No added latency, nothing new on the audio thread: no architect real-time review is needed for this stage.

**Test hook.** The driver lives in the Studio view (StudioTest.cpp:32; a test copy with `LIVEROOM_STUDIO_TEST` opens the Studio at launch, cpp:3055). Add to its `do` list (StudioTest.cpp:283): `do mixertab <words>` calls a new public `String MainComponent::testMixer (const StringArray&)`, which shows the Mixer tab if needed and returns `mixer->test (words)`; a non-empty answer is appended to `errors`. Words: `mix <id|0>`, `view strips|overview`, `width wide|narrow`, `inspector on|off`, `select <channel id|mix|none>`, `fold <owner id> on|off`, `section input|effects|sends open|closed`, `fader <channel id> <dB>` and `send <channel id> <mix id> <dB>` (through the strip's own callbacks, as a drag would), `moreme <dB>`, `copy <from id>`, `undocopy`, `key <description>`, `dump <file.json>` (the chosen mix, and per strip: id, name, tag, fader dB, standby, quiet, letters, rows with values, and its fader's rectangle in window coordinates). Real drags already work with `mouse window down|drag|up x y` (StudioTest.cpp:85, 120-150) using rectangles from `dump`; `shot <file.png>` takes the whole window. Screenshots go to `Design/build/stage2/` and are compared with `Design/previews/mixer.png`.

## 4. Phone sync

- **Mac to phone.** `Remote::timerCallback` rebuilds `/state` from the engine ten times a second whatever happened (Remote.cpp:1437-1442); phones poll it every 200 ms. Any change made with the engine's setters reaches phones within about 300 ms. The panel must change mix state only through those setters; then it needs nothing more.
- **Phone to Mac.** `/cmd` is queued to the message thread (Remote.cpp:1408); `send`, `mixLevel`, `volume`, `mute` call the setter then `engine.sendChangeMessage()` (Remote.cpp:1813-1825, 2111-2120); `mixClick` and `mixOutput` reach it through `touch()`. That lands in `changeListenerCallback` and `mixer->refresh()`. With the stale-then-tick rule the fader follows the phone within a frame or two, unless that same fader is being dragged on the Mac (last write wins, as today).
- **Needs nothing new.** No protocol change in stage 2. Known gaps, left as they are: a phone cannot set the Song level (`/state` sends omit it, `docs/protocol.md` section 5), so the Song strip is desktop-only; More me on the phone (stage 5) must use the same definition as here or the stored offset, decided before then.
- **Found on the way, for audio-engine:** `Engine::addSavedMember` drops a returning player's Song send, because id -2 is neither renumbered nor a member (Engine.cpp:1448-1455). Not a blocker; worth fixing before the Song strip is relied on.

## 5. Build order

Each step builds in `build-drums` and is committed on `redesign` on its own. Owners: ux-designer builds (desktop UI code), qa-tester tests, beginner-advocate reviews after steps 6 and 10.

1. **Strip compiles in the app.** `CMakeLists.txt`: add `ChannelStrip.cpp`. Make the `contentChanged()` fix. No visible change.
2. **The swap, at parity with today.** Delete the old `FaderStrip` and `MixerPanel`; add `MixerPanel.cpp` with: toolbar (mix buttons, Wide/Narrow), plain band (name, facts, the three warnings), one strip per channel (fader, meter, clip, value, M in the Main mix, plate, standby and muted dimming), the pinned strip (fader, meter, Output row, Click row, Lim light), empty state, keys 0-9. All of section 3. Trim the header to what this uses.
3. **Test hook** (`do mixertab`, `dump`), then qa-tester's first test (below).
4. **Editing a mix.** Tinted band with "Editing" and Back to Main mix, washes, **me** tags, group headers, sideways scrolling, the 500 px fader cap.
5. **Sections.** Sends bars (Main mix), Input slot, Effects slot, collapsing sections, the narrow layouts, the Song strip.
6. **More me and Copy mix from** with Undo copy. beginner-advocate review.
7. **Keyboard and groups.** Left/Right, Up/Down, Return, M; Option-click M and clip lights; folded group summary strips.
8. **Send overview** (G).
9. **Inspector** (I), backed rows only.
10. **Close.** Screenshots against the mockup; update `docs/architecture.md` section 9, `docs/redesign-status.md` and this file; beginner-advocate final pass.

Steps 8 and 9 can each be cut to a later commit without leaving anything half-drawn, if the stage must close early.

**Tests today.** No test opens the Mixer tab or sends `send`, `mixLevel`, `mixClick` or `mixOutput`. Near it: `Tests/track_main_level.py` uses `volume` (the Main-mix fader's value); `--test-mix` (Main.cpp:673) checks monitor-mix routing in the engine without a device; `Tests/track_colours.py` and `Tests/nested_folders.py` show how to drive `run.txt` and take pictures. The seven regression tests of stage 1 are not named in `docs/redesign-status.md`; qa-tester should name them there and rerun them after steps 2 and 10.

**New test for qa-tester: `Tests/mixer_tab.py`** (silent; a band with at least two players). After step 3:
- Main mix: `do mixertab fader <id> -12`, then `/state` shows that rig's `db` = -12; a real `mouse window` drag on the fader rectangle from `dump` changes `db`; M sets `muted`.
- A player's mix: the same fader now changes `mix.sends[].db` for that player and leaves `rig.db` and every other player's sends alone.
- Phone to Mac: `cmd(a='send', owner, id, db=-20)`, then `dump` shows -20 on that strip within 0.5 s; the same for `mixLevel`, `mixClick` and `volume`.
- Pinned strip: mix level, click and output change `/state`; with the output set to -1 the band shows the "off" warning; two mixes on one output show the sharing warning.
- Removing the player whose mix is open falls back to the Main mix without a crash; typing a value and Escape leaves the level alone.
- Later steps add: More me (own sends move by the same amount, others do not, clamped channels keep their differences, a move there and back restores every level); Copy mix then Undo copy restores every send; a Sends bar on a Main-mix strip sets that player's send; the Song strip sets send -2 and it survives a restart; the overview's cells agree with `/state`.
