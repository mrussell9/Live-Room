# Studio tab, main window: design spec

Mockups: `Design/mockups/studio.html` (frames a to m; built by `Design/mockups/build-studio.py`, which is only a generator and not part of the design). Rules this follows: `Design/02-direction.md`. The lower zone's contents (Song mixer, editor, effect chain, export and settings sheets) are specified by the lower-zone designer in `studio-lower.html`; this document only reserves the region and its tab bar.

Words are the glossary's: song, take, wet, dry, MIDI, bus, Song master, effects, click, player.

Marks in the first draft's sections (**New**, **Moved**) are kept where still true; the status of every control is in the table of revision 2, which replaces them.

---

## Revision 2 (2026-12-13): what changed since the first draft

Pictures: `Design/previews/stage4/` (song, mixer, effects, recording and empty song at 1440 x 900 and at the smallest window, 1240 x 660; take lanes at 1440 x 900). Mockup: `Design/mockups/studio.html`, frames a to m, built by `build-studio.py`, which draws the Song mixer and Effects panel with the code of `studio-lower.gen.py` so the two cannot disagree.

**Where a section below disagrees with this one, this one wins.** Sections 2, 4, 8 to 11, 14, 17 and 18 have been brought up to date; the others keep their detail and are marked where a control was left out.

What changed, and why:

1. **Every control now carries a status** (table below): **Built** (in the app today, restyled or moved at most), **Backed** (the engine and the song file already hold it; only the screen is new), **Needs work: agent** (names who must build the engine part first), **Left out** (not drawn; listed so nothing is forgotten). Nothing that is neither built nor backed is drawn without its mark.
2. **One home for every setting, inside the Studio too.** The shell's tabs are Stage, Mixes, Studio. Input, plugin, the live level and pan, and each player's mix belong to the Stage and the Mixes tab; the Studio shows them only as readings with a link ("Open on the Stage"). Inside the Studio: the track header owns R, M, S, name, height, take lanes and automation; the Song mixer strip owns pan, effects rows, sends and output; the effects panel (D) owns effect order and on/off. The one control on both header and strip is the track's level (open question 1).
3. **Pan left the track header**; it is the Song mixer's. Medium headers now hold take lanes, Dry (or MIDI), automation and the level.
4. **No I (input monitor) anywhere in the Studio.** Players already hear themselves live through their own mixes; a second way to hear an input would be a second home, and the engine has none.
5. **The inspector holds no fader.** It explains the selected track in readings: what it is, which take, the ways it was kept (wet playing, dry muted, with "Hear dry"), where its sound comes from (player, input, sound, with "Open on the Stage"), what the song does with it (level, effects, plays into, sends, and, on a wet track, the player's Main mix level it was recorded at). It is the home of the track's colour only.
6. **The band take records one row per instrument.** The dry copy (or MIDI, for an instrument played through a MIDI plugin) folds behind a small **Dry** / **MIDI** button on the wet track's header. A row with nothing in the chosen take says "Not in Take 3".
7. **Record shows what it will record**: "Band" when nothing is armed (Record take), "1 track" or "3 tracks" when tracks are armed. With an instrument left out of the band take (no input chosen), an orange **1 left out** sign sits after it; during the take it sits beside the shell clock, and the row says why.
8. **Doubled takes.** A take recorded with the Doubler on says "doubled" in its kind line, and when the Main mix plays through one output the help line says "Recorded with the Doubler. Through one output the two copies play together: thicker, not wider." (Design/07 N4, reworded by the beginner review). Needs the take to remember it was doubled (studio-features, plugin-host).
9. **Tools are Pointer and Split only.** Range, Pencil and Eraser are left out of stage 4.
10. **The lower zone is real**: Song mixer (X), Editor (E), Effects (D). The Effects tab is the effects panel built in 3e, moved into the zone (`06-studio-lower.md` section 4).
11. **Type is one step larger** throughout (`ui::typeStep`); the mockups use the tokens' sizes, 12 px the smallest.
12. **The smallest window is 1240 x 660** (the 1100 px frame is gone). At that size song tabs become one menu, the time counter and zoom buttons go to the overflow, and only one side panel opens at a time.
13. **Browser**: Effects and Song files tabs; the Finder tab and preview playback are left out.

### Revision 2b (2026-12-13): the beginner-advocate's review, applied

- **Record take names its target**: "● Record take · Band" / "● Record take · 2 tracks"; "● Band" / "● 2 tracks" at 1240 px, the full name in the help line. The empty song's button and the phone's Record take use the same words. The help texts are in section 15.
- **Changing what is recorded is visible**: when the first R lights, the help line says "Record take now records only Electric solo. Turn R off to record the whole band." During a band take the R of each track being recorded lights and goes out at Stop. The shell says "● Take 4 · Band" or "● Electric solo, take 4". Stopping a recording puts the playhead back where the take began.
- **The Main mix row in the inspector**: superseded by revision 2c. A wet track reads "Recorded at Yash's Main mix level, −3.0 dB"; a dry track has no such row. No "he" or "his" in any text: the player's name.
- **Song mixer strips**: the player line of a plate is never cut (Effects or Sends close first); where band-take tracks share an instrument name the plates read "Vocals · Yash" / "Vocals · Mason", on two lines when needed. Scale "+12 +6 0 −6 −12"; a dim "dB" and "peak" caption over the two read-outs; the Output section hidden by default; the folder strip named "Full band takes".
- **Dry / MIDI is a disclosure**: "▸ Dry" / "▾ Dry", greyed on a row that is "Not in Take n". **Hear dry** swaps what plays: the kind line reads "Yash · wet · muted, dry playing", the button "▸ Dry · playing", and the inspector's button becomes **Hear wet**. Note for studio-features: S on the wet row solos what is actually heard.
- **Plain words for dry**: "plain, before the amp" (inspector) and, in the empty song, "Each instrument is kept twice: as you heard it, and plain (as notes for drums and keys), so its sound can still be changed later."
- **Doubled**: the plate says "Yash's electric as heard, after the amp. Doubled: what Yash played on the left, a copy just behind on the right." Its pan reads "pan doubled", in the inspector and on the Song mixer strip: like the Mixes tab, a doubled recording plays on both sides and its pan is not used (the stored pan is kept). Through one output: "Recorded with the Doubler. Through one output the two copies play together: thicker, not wider."
- **Comping words**: the comped clip is "Solo · from takes 1, 2, 3"; each take lane has **Use all**. Option-click a take lane hears that take alone (Needs work: studio-features).
- **Cut, copy and paste of clips** are in stage 4 as Needs work: studio-features; until built, Cmd C says "Copy is not here yet: Option-drag a clip to copy it".
- **Rows that were not recorded say why**: during a take "Not being recorded: no input chosen. After Stop, choose one on the Stage."; after it "Not in Take 3: no input was chosen".
- **A track recorded alone keeps its wet copy too**: "Record a player" makes wet and dry (wet and MIDI for a MIDI instrument) (`Studio::tracksFor`), so Electric solo is drawn as "Yash · wet" with its Dry copy; there is no dry-only track in the mockup.
- **Consistent frames**: every song frame shows "1 left out" (Mason's vocals still have no input). The empty song has one button, Record take · Band, and no New track... until the first take; its save note reads "Not saved yet: your first take saves the song." "Auto · beat" stays visible at 1240 px.

### Revision 2c (2026-12-13): the owner's answers

The owner answered the open questions of section 18 and of `06-studio-lower.md` section 11. Every one is marked **Decided (owner, 2026-12-13)** there. What they change here:

- **A recording keeps the level and pan it was made at (wet only).** The owner's words: "the 'wet' track should, the 'dry' track shouldn't". **This is the designer's reading of those words, to be corrected if it is wrong:**
  - A **wet** track (and the wet audio of a MIDI drum or keys instrument) takes the player's Main mix level and pan at the moment it is recorded, and from then on no longer follows the live mix. Turning Yash down on the Mixes tab tonight changes what the band hears tonight, not last week's song.
  - A **dry** track does not take the Main mix level or pan. It is the plain input, recorded at 0 dB and centre, ready to be used again later.
  - **Existing songs:** on migration each wet track is given the player's Main mix level and pan as they are on that day, so nothing jumps.
  - The inspector's row on a wet track becomes **"Recorded at Yash's Main mix level, −3.0 dB"** (a reading; no Mixes › link, since changing the Mixes tab no longer changes it). A dry track shows no such row. The interim row "Also follows Yash's Main mix level: −3.0 dB · Mixes ›" and its help text are removed, and so is "Yash's level on the Mixes tab changes it too." from the Song mixer fader's help.
  - Status: **Needs work: studio-features + audio-engine.** Today every audio track of a player, dry ones included, plays at the player's Main mix volume and pan as they are now (`setMainGainOf` in `Studio.cpp`, applied in `Timeline.cpp`). **Corrected in revision 2d (architect's ruling, `docs/stage4-plan.md` section 1.1):** the track's own level and pan *start at* the recorded values, and from then on are the Studio's. There is no second, hidden stage: a wet track plays at its own level and pan and nothing else, so the Song mixer fader and the header level show the true level the track plays at, and a track recorded panned left can be brought to the centre. The inspector's row "Recorded at Yash's Main mix level, −3.0 dB" stays: it reads where the fader started. (Until the Studio first changes a track's level or pan, a new band take gives it the player's values again: rule K3 of the plan.)
  - For engineering and the owner to confirm (not decided by the owner's words; the architect's answers are in `docs/stage4-plan.md` section 1.1, K2, K6 and question 2): (a) existing **dry** tracks today follow the mix too; under this reading they stop following on migration and play at 0 dB and centre, which changes how they sound when heard (they are muted unless Hear dry is on). (b) A **MIDI** track plays through the player's live plugin and its volume stage, so it is live by nature; under this reading it is treated like dry (it is the plain playing) and keeps following until engineering says otherwise.
- **During a take** level, pan, M and S stay live; arming, effects, tools and song changes lock (section 12), as recommended. Engineering (studio-features, audio-engine; architect to review) confirms it is safe.
- **The track's level in two places**: header and Song mixer strip, the one exception to one home.
- **Dry and MIDI copies folded by default** behind the Dry / MIDI disclosure.
- **One record button that names its target**: "Record take · Band" / "Record take · 2 tracks".
- Every other open question takes its recommended answer, including a Song master for every song.

Pictures changed by 2c: `song-1440.png`, `song-1240.png` (the inspector row) and `mixer-1440.png`, `mixer-1240.png` (the fader's help line), in `Design/previews/stage4/`.

### Revision 2d (2026-12-13): the architect's ruling on recorded levels

From `docs/stage4-plan.md` section 1.1 and section 5. Two corrections; no picture changes.

- **One level, not two.** Revision 2c said the recorded level and pan are kept apart with the track's own level and pan "on top". That is wrong: the track's own level and pan **start at** the player's Main mix level and pan when it is recorded, and from then on belong to the Studio. The fader shows what the track plays at; nothing hidden is multiplied in. The inspector row "Recorded at Yash's Main mix level, −3.0 dB" stays and reads where the fader started. Corrected in the 2c bullet above and in `06-studio-lower.md` revision 2c.
- **Dragging a time range in an empty lane is Left out** (section 5.2, zone 9, and Cmd T "at both ends"). It is the Range tool's selection and has no model behind it. A click in the upper half still moves the playhead.

### Status of every control

| Area | Control | Status |
|---|---|---|
| Shell | Stage / Mixes / Studio tabs, recording state and clock, Stop, engine status, Output master with limiter, gear | Built |
| Shell | **1 left out** sign beside the clock during a take | Backed (`wouldRecordInBandTake`, `notChosen`) |
| Toolbar | Song tabs, +, reopen menu; rename, close | Built |
| Toolbar | Go to start, Stop, Play | Built (Stop's second press returns, as today) |
| Toolbar | Record take with its target ("Record take · Band" / "Record take · 2 tracks") | Needs work: studio-features (one button choosing `recordBand()` or `record()`; both exist) |
| Toolbar | **1 left out** sign after Record | Backed |
| Toolbar | Counter bars and time, tempo, time signature | Built; typing a position Backed (`locate`) |
| Toolbar | Tap tempo | Left out |
| Toolbar | Loop, Punch, Click, Count-in menu | Built |
| Toolbar | Pointer (smart zones), Split | Built |
| Toolbar | Range, Pencil, Eraser, number keys for tools | Left out |
| Toolbar | Snap, grid menu, Follow | Built; "Auto" grid Needs work: studio-features (view only) |
| Toolbar | Zoom out / fit / in | Built (moved from the foot) |
| Toolbar | Panel buttons: inspector, lower zone, browser | Backed (new panels) |
| Toolbar | Export | Built |
| Ruler | Bars, time, loop bar, punch bar, markers lane, add / previous / next marker | Built |
| Ruler | Drag a marker, click a flag to go there, double-click loop or punch to switch | Needs work: studio-features |
| Header | Stripe, name, player and kind, meter with clip light | Built |
| Header | R arm, M, S | Built |
| Header | I input monitor | Left out |
| Header | Solo-safe (Shift-click S) | Left out |
| Header | Take lanes button with count | Built |
| Header | **▸ Dry** / **▸ MIDI** disclosure showing the folded copy; "dry playing" state | Needs work: studio-features (presentation; the tracks exist) |
| Header | Automation button | Built |
| Header | Level fader and typed value | Built |
| Header | Pan | Moved to the Song mixer strip |
| Header | Reading of where the sound comes from (large height) | Backed |
| Header | MIDI track: "plays through Superior Drummer 3", no fader | Backed (MIDI plays through the player's plugin) |
| Header | Band folder take chooser (previous, menu, next) | Built |
| Header | "Not in Take 3" on an empty row | Backed (clips carry their band take) |
| Header | "doubled" in the kind line, and the one-output help line | Needs work: studio-features, plugin-host (the take remembers the Doubler; the Engine already knows `isDoubled` and `mainIsMono`) |
| Header | Song master pinned at the foot | Backed (every song gets one: decided, open question 3) |
| Clips | Move, trim, fades, gain handle, take badge, rename, duplicate, mute, split | Built |
| Lanes | Drag a time range in an empty lane (5.2 zone 9; Cmd T at both ends) | Left out (revision 2d: no model behind it; it is the Range tool's selection) |
| Clips | Cut, copy, paste (Cmd X / C / V) | Needs work: studio-features (`duplicateClip` exists; a clipboard does not) |
| Takes | Take lanes, swipe comping, All, flatten | Built |
| Takes | Hear one take alone (Option-click its lane) | Needs work: studio-features |
| Automation | Volume and pan lanes, points, typed value | Built |
| Automation | Read / Off, Touch, Latch | Left out |
| Inspector | Plate with R M S and the kind sentence | Backed |
| Inspector | Take n, wet / dry or wet / MIDI readings, Hear dry / Hear wet | Backed (it mutes one and unmutes the other) |
| Inspector | Where it comes from: player, input, sound; Open on the Stage | Backed |
| Inspector | In the song: level and pan ("pan doubled"), effects, plays into, sends; links Song mixer X, Effects D | Backed |
| Inspector | Wet track: "Recorded at Yash's Main mix level, −3.0 dB" (no such row on a dry track) | Needs work: studio-features + audio-engine (keep the level and pan at recording; migration) |
| Inspector | Colour swatches and Auto | Built (the track's colour and the scheme exist) |
| Inspector | Clip: start, length, gain, fades; Split at playhead, Remove fades | Built |
| Inspector | Track notes | Left out |
| Browser | Effects tab: search, by maker, AU / VST3; drag or Return to add | Backed (the Add effect list) |
| Browser | Song files tab: recordings by take | Backed (listing); placing a file on a lane Needs work: studio-features |
| Browser | Finder tab, preview playback, import | Left out |
| Lower zone | Song mixer (X), Editor (E), Effects (D) | See `06-studio-lower.md` |
| Menus | + Track: Record a player, Audio, MIDI, Folder, Bus, Song master, a track for each drum output | Built |
| Menus | Track right-click: Rename, Colour, Arm, Mute, Solo, Show the dry copy, Hear the dry instead, Show automation, Show take lanes, Flatten takes, Effects, In the Song mixer, Open on the Stage, Delete | Built, but Show the dry copy and Hear the dry instead: Needs work: studio-features (presentation) |
| Menus | Clip right-click: Split, Duplicate, Mute, Rename, Take, Remove fades, Loop the selection, Zoom to the selection, Delete | Built |

---


## 1. The window at a glance

```
shell strip 36 px             Stage | Mixes | Studio      recording state · engine · Output master · gear
Studio toolbar 32 px          song tabs | transport, Record take (target) [1 left out] | counter | loop punch click count-in | Pointer Split | snap grid follow | zoom | panels | Export
+-----------+-----------------+-----------------------------------------------+-----------+
| Inspector | + Track  15     | bars ruler 20 px (loop bar on its top edge)   | Browser   |
| 240 px    | Markers  < + >  | time ruler 14 px (punch bar on its bottom)    | 240 px    |
| key I     |                 | marker lane 16 px                             | key B     |
|           +-----------------+-----------------------------------------------+           |
|           | track headers   | lanes: clips, take lanes, automation lanes    |           |
|           | 268 px          |                                               |           |
|           +-----------------+-----------------------------------------------+           |
|           | Song master (pinned at the foot, always visible)                |           |
|           +-----------------------------------------------------------------+           |
|           | lower zone: 5 px divider + 22 px tab bar (Song mixer X, Editor E,|           |
|           | Effects D); open height: see the zone heights in 06 section 1  |           |
+-----------+-----------------------------------------------------------------+-----------+
hover-help line 22 px
```

| Region | Size | Resizes | Notes |
|---|---|---|---|
| Studio toolbar | 32 px high | no | Section 2 |
| Inspector (left) | 240 px wide, 200 to 360 | drag its right edge | Key I. Closed by default for a new user |
| Track headers | 268 px wide, 200 to 400 | drag the line between headers and lanes | Below 232 px the level value hides |
| Ruler block | 50 px high: bars 20, time 14, markers 16 | no | Section 3 |
| Lanes | everything left over | | Never hides |
| Song master row | one track row, pinned | follows its own track height | Section 4.5 |
| Scrollbars | 12 px along the bottom, 10 px at the right | | |
| Lower zone, collapsed | 5 + 22 px | | Its tab bar is always visible, so the Song mixer is one click or one key away |
| Lower zone, open | Default the larger of 258 px and 40 % of the window (about 330 px at 900, 280 px at 660); minimum 258 px; maximum the whole Studio area (Shift X / E / D). The same numbers as `06-studio-lower.md` section 1 | drag the 5 px divider | One occupant at a time |
| Browser (right) | 240 px wide, 200 to 360 | drag its left edge | Key B |

Chrome is 36 + 32 + 22 = 90 px, plus the 50 px ruler block. Today the same things take 194 px.

At 1440 x 900 with both panels closed and medium tracks, 15 tracks fit without scrolling (7 today). At small height, 28 fit.

---

## 2. Studio toolbar

Left to right. Every control is 22 px high except the four transport buttons and the counter (26 px).

| # | Control | What it does | States | Key |
|---|---|---|---|---|
| 1 | **Song tabs** | One tab per open song. Click switches. Double-click renames. Drag reorders. The cross on the current tab puts the song away (it is kept). Right-click: Rename, Put away, Show song files in Finder (all also in the File menu) | Current tab has the light top line. All tabs are grey and dead while recording or exporting | Cmd N new, Cmd W put away |
| 2 | **+** tab | New song: the tab turns into a name field; Return makes it, Escape cancels | | Cmd N |
| 3 | **Down arrow** tab | Menu "Open a song again": every song that has no tab | | Cmd O |
| 4 | **Go to start** | Playhead to bar 1 | | Return |
| 5 | **Stop** | Stops playing or recording. Stopping a recording puts the playhead back where the take began. Stopped already: a second press returns to where play began | | Space |
| 6 | **Play** | Plays from the playhead | Green while running | Space |
| 7 | **Record take** (revision 2, beginner review) | Says what it will record: "● Record take · Band" with nothing armed, and it records the band take (`recordBand`); "● Record take · 2 tracks" with tracks armed, and it records those (`record`). At 1240 px: "● Band", "● 2 tracks", the full name in the help line. The empty song's button and the phone's Record take use the same target words. Needs work: studio-features (one button choosing between the two) | Red glyph idle; blinking during count-in; filled red while recording | R |
| 7a | **1 left out** sign (revision 2) | Orange, after Record, only when an instrument of the band would be left out of a band take (no input chosen). Click: a short list of who and why, each with "Choose on the Stage". Backed | Moves beside the shell clock during the take | |
| 8 | **Counter: bars.beats** | Where the playhead is. Drag up or down, or double-click to type a position (**New**: typing) | Digits red while recording | |
| 9 | **Counter: time** | Same position in minutes:seconds.tenths. Double-click to type (**New**) | | |
| 10 | **Tempo** | The song's tempo. Drag up or down (Shift = 0.1), double-click to type. With audio in the song it asks first, as today | Disabled while recording | Shift T taps (**New** in Studio) |
| 11 | **Time signature** | Menu: beats in a bar | Disabled while recording | |
| 12 | **Loop** | Loop on or off. The range is the light bar in the ruler | Lit neutral when on | L; Cmd L loops the selection |
| 13 | **Punch** | Record only inside the punch range (the red bar in the ruler). With no range yet, the help line says how to draw one | Lit neutral when on; the bar in the ruler turns bright red | Shift P |
| 14 | **Click** | Click on or off | Lit neutral when on | K |
| 15 | **Count-in** | Menu: None, 1 bar, 2, 3, 4 bars | Disabled while recording | |
| 16 | **Tools** (revision 2: two) | Smart pointer and Split, both built. Range, Pencil and Eraser are left out of stage 4 | Current tool lit neutral; both disabled while recording | 1 pointer, 4 split (the numbers of the first draft are kept free for later tools) |
| 17 | **Snap** | Snap to the grid on or off | Lit neutral when on | N; hold Shift while dragging to ignore snap |
| 18 | **Grid** | Menu: Auto (follows zoom; **New**), Bar, Beat, 1/2 beat, 1/4 beat. The button shows the value in force, for example "Auto · beat" | | |
| 19 | **Follow** | The view follows the playhead | Lit neutral when on | F |
| 20 | **Zoom out / fit / in** (**Moved** from the status line) | Timeline zoom. Fit shows the whole song | | Cmd -, Shift Z, Cmd =; Z zooms to the selection |
| 21 | **Panels** (three, Backed) | Inspector, lower zone, browser. Each icon shows which edge it opens on. Below 1300 px wide only one side panel opens at a time | Lit neutral when open | I, X or E or D, B |
| 22 | **Export** | Opens the export sheet (lower-zone designer) | Disabled while recording | Cmd E |

Key (musical key) is left out: nothing in the app uses it yet.

The toolbar never wraps. At the smallest window, 1240 x 660 (frames b, d, f, h, j), it gives things up in this order, and each one stays reachable: the song tabs become one song menu; the time counter hides (click the bars counter to swap); the zoom buttons go into the overflow menu at the right end (keys and pinch still work).

---

## 3. Ruler block

Three rows, each with one job, so nothing is hidden behind a modifier.

| Row | Height | Shows | Mouse |
|---|---|---|---|
| **Bars** | 20 px | Bar numbers (every bar when a bar is 30 px or wider, else every 4), ticks, the **loop bar** on the top 6 px with a short leg at each end | Click: move the playhead. Drag in empty ruler: draw the loop. Drag a loop end: resize. Drag the loop's middle: move it. Double-click the loop: on / off (**New**) |
| **Time** | 14 px | Minutes:seconds. The **punch bar** on the bottom 4 px, dim red when off, bright red when on | Drag in this row: draw the punch range (**Moved**: today Alt-drag in the bars ruler, which still works). Drag an end: resize (**New**). Double-click: punch on / off (**New**) |
| **Markers** | 16 px | One flag per marker with its name | Double-click empty lane: add a marker and type its name. Double-click a flag: rename. Drag a flag: move (**New**). Select and Delete: remove. Click a flag: playhead goes there (**New**) |

Left of the ruler, above the headers:
- **+ Track** (menu, section 8), the track count, **track height** shorter / taller (**Moved** from the status line; the icon beside them opens Small / Medium / Large for all tracks).
- A "Markers" label with **previous marker**, **add marker at the playhead**, **next marker** (keys `,` Shift M `.`).

When loop is on, the looped stretch is tinted very lightly down the lanes. When punch is on, the punch stretch is tinted red down the lanes. The playhead is a 1 px light line with a triangle cap in the ruler; red while recording.

Right-click anywhere in the ruler block still gives: Loop, Loop the selection, Punch in/out, Punch range to the loop, Punch range to the selection, Clear punch range, Add marker here, Rename marker, Delete marker. Every one is also in the Transport menu.

---

## 4. Track headers

A header is the shared compact strip, reflowed by height. Nothing shrinks; rows appear.

### 4.1 Three heights (frame l)

| Height | Rows | What is visible |
|---|---|---|
| **Small**, 24 px | 1 | Colour stripe · name · player and kind · R M S · meter with clip light |
| **Medium**, 44 px (default) | 2 | Row 2 adds: take-lanes button with the number of takes · **▸ Dry** or **▸ MIDI** (a disclosure: shows the copy kept beside a band-take track; greyed on a "Not in Take n" row) · automation button · level fader with its dB value. No pan: it is the Song mixer's |
| **Large**, 66 px and up | 3 | Row 3 adds one grey reading: where the sound comes from ("Input 3 · Neural Amp Modeler"). It is changed on the Stage |

A MIDI track's row 2 has no fader: it plays through its player's plugin at the player's level in the Main mix, and says so ("plays through Superior Drummer 3").

Drag a header's bottom edge to set that track's height (30 to 400 px, as today). Opt Cmd = / Opt Cmd - and the two buttons above the headers change all tracks. Cmd-Opt-scroll also changes all, as today.

### 4.2 Controls

| Control | Does | Gestures | Key |
|---|---|---|---|
| Colour stripe, 3 px | Identity colour (by instrument, by player or the track's own, from Settings > Appearance) | | |
| Disclosure triangle (folders) | Opens or closes the folder. Double-click the folder header does the same | | |
| Name | Double-click to rename | Return accepts, Escape cancels | |
| Player and kind | Plain grey text: "Mason · wet", "Yash · dry", "Mason · MIDI", "Mason · output 3/4", "bus", "to Main mix" (Song master). Not clickable and does not look it | Hover: the help line gives the one-sentence meaning | |
| **R** arm | Record this track when Record is pressed | Red when armed; blinks in count-in; row turns red while recording. Disabled, with a reason in the help line, when the player is not in the room | Shift R |
| **M** mute | | Blue. Dim blue when muted by someone else's solo. Opt-click: all | M |
| **S** solo | | Yellow. Cmd-click: only this one. Opt-click: clear all. (Solo-safe left out) | S; Opt S clears all |
| Take lanes button | Shows or hides this track's take lanes. Shows the number of takes; disabled when there is only one | Lit neutral when open | Shift A |
| Automation button | Shows or hides the automation lane (volume first; pan from the lane's own menu) | Lit neutral when open | A |
| **▸ Dry** / **▸ MIDI** (revision 2b) | Shows or hides the copy kept beside this band-take track, folded under it. Reads "▸ Dry · playing" while Hear dry is on | ▾ and lit neutral when shown; greyed on a "Not in Take n" row | |
| Level | Horizontal fader, same law as every fader. The same value as the Song mixer strip's fader (open question 1) | Drag; Shift fine; double-click 0 dB; scroll 0.5 dB | |
| Level value | Typed dB field | Click to type | |
| Where it comes from (large) | Grey reading: the player's input and sound. Read-only here; changed on the Stage | | |
| Meter | Two 3 px bars, same scale and colours as every meter, 1 px peak hold, latching clip light on top | Click the clip light to clear; Opt-click clears all | |
| The whole header | Click selects the track (and fills the inspector). Cmd-click adds to the selection (**New**). Drag up or down moves it; at the foot of an open folder, further right drops it inside | | Up / Down arrows move the selection (**New**) |

M and S always sit in the same two columns, whatever else the row holds. R is to their left; a kind that has no R leaves the space empty.

### 4.3 Which kinds get which buttons

| Kind | R | M | S | Level on header | Song mixer strip (pan, effects, sends, output) | Lane shows |
|---|---|---|---|---|---|---|
| Wet audio | yes | yes | yes | yes | yes | Waveform |
| Dry audio | yes | yes | yes | yes | yes | Waveform. Folded under its wet track and muted to begin with |
| MIDI | yes | yes | yes | no: "plays through" reading | no strip: it plays through the player's plugin | Notes. Folded under its wet track and muted to begin with |
| Output (one output pair of a drum plugin) | yes | yes | yes | yes | yes | Waveform |
| Folder | | yes | yes | | folder strip | One thin bar per track inside, in that track's colour, where it has clips |
| Band folder | | yes | yes | | folder strip | Same, plus the **take chooser** in its header: previous, a menu of takes (choose, rename, delete), next |
| Bus | | yes | yes | yes | yes | Hatched: it holds no clips. Its automation lane can open |
| Song master | | yes | | yes | yes | Hatched |

### 4.4 Folders

Folders nest. Each level indents the name by 12 px; the colour stripe stays at the far left so colours still line up. A folder's M or S is dim when a track inside is muted or soloed.

### 4.5 Song master

Always the last track and always visible: it is pinned at the foot of the track list while the rest scrolls, as the Song mixer pins it at the right. Every song gets one (open question 3, decided by the owner 2026-12-13): made with the song, and given to existing songs when they are opened. Until that is built, if the song has none, the pinned row is absent and "+ Track > Song master" adds it.

---

## 5. Clips and the pointer

### 5.1 What a clip looks like

- Body in a dark shade of the track's colour, waveform in the full colour, drawn from the real audio. Clip gain scales the drawn waveform.
- A 13 px header strip in the track's colour with the clip's name, and after it in lighter type the take ("take 2") when the clip has takes beneath it. At small track height the header strip is dropped and the body is all waveform.
- MIDI clips draw their notes; drum clips place them by drum.
- **Selected**: lighter body and a 1 px selection outline. **Muted**: grey. **Recording**: red, growing with the playhead.
- On a selected or hovered clip, at medium height or taller: a square **fade handle** at each top corner with the fade curve drawn over the waveform; the **clip gain handle** at the top centre showing the value ("−2.0 dB") with a thin line across the clip at that level; a **takes badge** at the bottom left with the number of takes.

### 5.2 Smart pointer zones (tool 1, the default)

The pointer's job depends on where it is. The cursor changes and the help line names the zone.

| # | Zone | Where | Drag | Click / double-click |
|---|---|---|---|---|
| 1 | Fade in | Top-left corner, 12 px | Sets the fade-in length | Double-click: remove this fade |
| 2 | Fade out | Top-right corner, 12 px | Sets the fade-out length | Double-click: remove this fade |
| 3 | Clip gain | Handle at the top centre | Up or down: gain. Shift fine | Double-click: 0 dB. Click the number to type |
| 4 | Trim start | Left edge, 6 px, below the fade corner | Moves the start without moving the sound | |
| 5 | Trim end | Right edge, 6 px, below the fade corner | Moves the end | |
| 6 | Header strip | The name strip | Moves the clip (to another track of the same kind too) | Double-click: rename |
| 7 | Body | Everything else | Moves the clip | Click selects. Double-click a MIDI clip: opens the editor (E). Double-click an audio clip: opens it in the inspector (**New**) |
| 8 | Takes badge | Bottom-left | | Click: open the take lanes |
| 9 | Empty lane, upper half | | **Left out of stage 4** (revision 2d): drawing a time range across the tracks it crosses has no model behind it (it is the Range tool's selection). A drag here does nothing | Click: playhead goes there (**New**; today double-click, which still works) |
| 10 | Empty lane, lower half | | Draws a box that selects clips | Click: deselect |

At small track height only zones 4 to 7 exist (move and trim); fades and gain need medium height, as in other DAWs. They stay reachable in the inspector at any height.

### 5.3 Modifiers (shown in the help line; the held one lights up)

| Hold | While | Effect |
|---|---|---|
| Shift | dragging anything on the timeline | Ignore snap |
| Shift | dragging a fader, gain handle or automation point | Fine (one tenth) |
| Shift | clicking a clip | Add to or remove from the selection |
| Shift | drawing a selection box | Add to the selection |
| Option | dragging a clip | Copy |
| Option | clicking an automation point | Delete it |
| Option | clicking M, S, R or a clip light | Apply to all |
| Option | clicking a take lane | Hear that take alone (solo it), Needs work: studio-features |
| Cmd | clicking a header (**New**) | Add the track to the selection |
| Cmd | clicking S | Solo only this one |
| Cmd | scroll or pinch | Zoom the timeline at the pointer |
| Cmd Option | scroll | Track height |
| Shift | scroll | Scroll sideways |
| A tool's number key | dragging | Use that tool for this drag only (**New**) |
| Escape | any drag | Cancel it. Otherwise: back to the smart pointer, then deselect |

### 5.4 Explicit tools

Revision 2: only 1 (Smart pointer) and 4 (Split) are in stage 4. Range, Pencil and Eraser are left out and kept here for later.

| Key | Tool | Does |
|---|---|---|
| 1 | Smart pointer | Section 5.2 |
| 2 | Range (**New**) | Drag anywhere, over clips too, to select a stretch of time on the tracks crossed. Then Delete, Cmd D, Cmd L, Z, Cmd T (splits at both ends) act on the range |
| 3 | Pencil (**New** in the arrange view) | Drag in an empty MIDI lane: new empty clip. Click in an automation lane: add a point; drag: draw points. In the editor: add notes (replaces Cmd-click) |
| 4 | Split | Click a clip to cut it there; a line follows the pointer. This is today's T tool |
| 5 | Eraser (**New**) | Click a clip, automation point or marker to delete it; drag to delete everything touched |

### 5.5 Snap and grid

Snap on (N) pulls every timeline drag to the grid. Grid values: Auto, Bar, Beat, 1/2 beat, 1/4 beat. **Auto (New)** picks the finest of those whose lines are at least 12 px apart at the current zoom, and the button always shows the result. Beat lines are drawn in the lanes only when a bar is 48 px or wider.

---

## 6. Take lanes and comping (frame k)

Open with the take-lanes button on the header, the takes badge on a clip, Shift A, or Track > Show take lanes.

- The track's own lane shows **the comp**: what is heard. Each piece carries the number of the take it comes from, and a small cross mark where one take hands over to another (the automatic crossfade that exists today).
- Under it, one 26 px lane per take, newest at the top. The parts in use are bright; the rest is dim.
- Each take lane's header: "Take 3", its name in grey if it has one (double-click to name it), and **All** (use this take throughout).

| Gesture in a take lane | Result |
|---|---|
| Drag across | That stretch of this take becomes what is heard (the swipe is shown as a selection band while dragging) |
| Click a dim piece | Use that piece |
| Double-click | Use the whole take |
| Option-click | Hear the take alone: it is soloed in place of what the comp uses, until the next click. Needs work: studio-features (take groups exist; the audition is new) |
| Select the take's header, Delete | Delete the take (asks first) |

"Flatten takes" (keep only what is heard) is in the Track menu, the track's right-click menu and the inspector's Take row. Hiding the lanes is the same button, Shift A, or Escape.

The band folder's whole-band takes are chosen in the folder's header (previous / menu / next), not as lanes: one take there switches every track at once.

---

## 7. Automation lanes (frame k)

Open with the automation button on the header, key A, or Track > Show automation. One lane per parameter (volume, pan), 57 px high, under the track and its take lanes.

- Lane header: parameter menu (Volume / Pan), the value at the playhead (typed field), mode (Read / Off, **New**), and **+** to open the other parameter's lane as well.
- The lane: the curve in the track's colour over a dim ghost of the clip, a dashed 0 dB line, +6 and −∞ at its edge. Points are small squares; the selected one is filled, and its position and value are shown beside it while it is dragged.

| Gesture | Result |
|---|---|
| Click the curve or empty lane | Add a point (as today) |
| Drag a point | Move it; Shift fine; a tag shows position and value |
| Option-click or right-click a point | Delete it (as today) |
| Pencil tool, drag | Draw points along the grid (**New**) Left out of stage 4 |
| Range tool, then drag the curve inside the range | Raise or lower that stretch, adding four points (**New**) Left out of stage 4 |

When a track has automation its header fader moves with the curve, and the fader's value field shows a small "A" tint so that dragging it is understood as an offset. Today the thumb turns amber; amber is gone from the chrome, so it is drawn in the track's identity colour instead.

---

## 8. Menus (frame m)

**+ Track menu**: "Record a player" with one tick row per player in the room (ticks make their tracks and arm them, as today) · Audio track (Shift Cmd T) · MIDI track (Opt Cmd T) · Folder · Bus · Song master (greyed with "in this song" when one exists) · A track for each drum output in use (n). All built. Import is left out.

**Track right-click**: Rename · Colour > · Arm · Mute · Solo · Show the dry copy · Hear the dry instead · Show automation · Show take lanes · Flatten takes · Effects (D) · In the Song mixer (X) · Open on the Stage · Delete track. Commands only: no values live in it.

**Clip right-click**: Split at (position) · Duplicate · Mute · Rename · Take > · Remove fades · Loop the selection · Zoom to the selection · Delete. Clip gain is the handle on the clip (click its number to type).

**Empty-lane right-click**: Move the playhead here · Select all · Snap · Zoom to fit.

Not in any menu, because each has one home: output, sends and pan (the Song mixer strip); effects (the Effects tab's Add effect); input, plugin, live level and pan and mute in mixes (the Stage and the Mixes tab). Every row of every right-click menu is also in the menu bar (Track, Edit, Transport, View).

---

## 9. Inspector (key I, left; frame a)

Revision 2: the inspector explains; it does not hold a second set of controls. Every value in it is a reading, and each reading's home is one click away. It is the home of one thing only, the track's colour. Shows the selected track, and under it the selected clip. With nothing selected: "Nothing selected. Click a track or a clip."

| Section | Contents | Status |
|---|---|---|
| **Plate** | Colour stripe, name (double-click to rename), R M S, one sentence on what the track is ("Yash's electric as heard, after the amp. Doubled: what Yash played on the left, a copy just behind on the right.") | Backed; "Doubled" Needs work (studio-features, plugin-host) |
| **Take** | "Take 3 of 3 · today 20:02". The ways it was kept, one row each: "Wet  as heard · playing", "Dry  plain, before the amp · muted" (or MIDI, "the notes played"). **Hear dry** swaps which one is muted and becomes **Hear wet**; the kind line then reads "Yash · wet · muted, dry playing". **Take lanes** opens them | Backed |
| **Where it comes from** | Player, input, sound (the amp, or the plugin a MIDI track plays through). **Open on the Stage** | Backed |
| **In the song** | Level and pan ("pan doubled" for a doubled recording), effects, plays into, sends with levels, and on a wet track the reading "Recorded at Yash's Main mix level, −3.0 dB" (help below; a dry track has no such row: it was recorded plain, at 0 dB and centre). Links **Song mixer X** and **Effects D** | Backed; the recorded-at row Needs work: studio-features + audio-engine (revision 2c) |
| **Colour** | The palette of the current scheme, and Auto | Built |
| **Clip** | Start and length, gain, fades. **Split at playhead**, **Remove fades**. Values are changed on the clip's own handles | Built |

Left out: Input monitor, effect slots, sends and output controls (the Song mixer's), automation mode, notes.

---

## 10. Browser (key B, right; frame e)

| Tab | Shows | Actions | Status |
|---|---|---|---|
| **Effects** | Search field. Installed effect plugins grouped by maker, "Built into macOS" first; each row says AU or VST3 | Drag onto a track header or lane, or Return, to add it to the end of that track's effects. While dragging, the target track gets the selection outline and the help line names it | Backed (today's Add effect list) |
| **Song files** | Every recording in this song's folder, grouped by take, with the player's colour and the ways it was kept | Drag onto a lane to place it | Listing Backed; placing Needs work: studio-features |

Left out: the Finder tab, preview playback, importing files from outside the song.

---

## 11. Lower zone

- Collapsed: a 5 px divider with a grip mark and a 22 px bar holding three small tabs, **Song mixer** (X), **Editor** (E), **Effects** (D), and an expand arrow at the right.
- Open: the same bar on top; the current tab has the light top line; the context text and view buttons to the right of the tabs belong to the occupant. Drag the divider to resize; double-click it to collapse.
- Pressing the key of the occupant that is showing closes the zone; pressing another's key swaps occupant. One occupant at a time.
- The Effects tab is the effects panel built in stage 3e, moved here unchanged (`06-studio-lower.md` section 4).

---

## 12. States

| State | What changes |
|---|---|
| **Stopped** | Play unlit. Meters empty, peak-hold lines and clip lights keep their last values until clicked |
| **Playing** | Play green. Playhead moves; the view follows if Follow is on |
| **Armed** | R red on those headers, and Record reads "Record take · 1 track". When the first R lights the help line says "Record take now records only Electric solo. Turn R off to record the whole band." |
| **Band take recording** | The R of every track being recorded lights while the take runs and goes out at Stop: a band take arms nothing that stays armed |
| **Count-in** | Record button and every armed R blink twice a second; the bars counter counts −1.1, −1.2...; the click sounds whatever the Click button says |
| **Recording** (frame g) | Record filled red; counter digits red; playhead red; recording rows carry the red wash; a red clip grows on each with its waveform drawn as it arrives; the shell strip shows the red dot and what is recording ("● Take 4 · Band", or "● Electric solo, take 4"), the song, a clock, the **1 left out** sign when there is one, and Stop. A row left out says why: "Not being recorded: no input chosen. After Stop, choose one on the Stage." Pointing at M, a level or pan during a take: "Changes what you hear, not what is recorded." Stop puts the playhead back where the take began |
| **After a take** | A row left out says "Not in Take 3: no input was chosen" where the reason is known, else "Not in Take 3" |
| **Locked while recording** | Song tabs, +, reopen menu · tempo, signature, count-in · tools (the pointer still selects) · + Track · the band take chooser · arm buttons on tracks that are not recording · inputs · effects add / remove / reorder · undo and redo · Export. They are drawn disabled; pointing at one shows "Not while recording: press Space or Stop first" at the right of the help line |
| **Still live while recording** | Stop, Space, Click, Loop, Follow, zoom and scrolling, panel toggles, track heights, M, S, level and pan (open question 6, decided) |
| **Punch on** | Punch button lit; punch bar bright red; red tint down the lanes; recording starts and stops at its ends |
| **Loop on** | Loop button lit; loop bar light; faint tint down the lanes |
| **Track selected** | Header one step lighter with the selection outline; its lane very slightly lighter; inspector shows it; its Song mixer strip is selected too |
| **Clip selected** | Lighter body, selection outline, handles shown |
| **Time range** | Translucent selection band across the tracks it covers |
| **Muted / muted by solo / soloed / clipped** | As direction section 7; muted tracks also draw their clips grey |
| **Player not in the room** | That player's R is disabled; MIDI tracks say "silent: its player is not in the room" in the kind line |
| **Effect failed to load** | Its slot shows the reason in the warning colour; the track still plays without it |
| **Drag from the browser** | The row under the pointer gets the selection outline; a tag with the item's name follows the pointer |
| **Empty song** | Section 14 |

---

## 13. Studio keyboard map

Global keys (Space, R, K, Return, Cmd Z, Cmd 1/2/3, `?`, Cmd ,, Cmd .) are in direction section 10 and work here.

| Key | Action |
|---|---|
| **Transport** | |
| Space | Play / stop; stops a recording |
| R | Record (one-second guard against a double press) |
| Return | Go to start |
| Left / Right | Playhead one beat back / forward (Shift: one bar) |
| , / . | Previous / next marker |
| Shift M | Add a marker at the playhead |
| L | Loop on / off |
| Cmd L | Loop the selection |
| Shift P | Punch on / off |
| K | Click |
| Shift T | Tap tempo |
| F | Follow playhead |
| **Panels** | |
| I | Inspector |
| B | Browser |
| X | Song mixer in the lower zone |
| E | Editor in the lower zone |
| D | Effects in the lower zone (built in 3e) |
| ? | Hover-help line |
| **Tools and grid** | |
| 1, 4 | Smart pointer, Split (2, 3, 5 kept free for tools left out of stage 4) |
| N | Snap on / off |
| Shift (held) | Ignore snap; fine on values |
| Escape | Cancel the drag; else back to the smart pointer; else deselect |
| **Tracks** | |
| Up / Down | Select the track above / below |
| M / S | Mute / solo the selected tracks |
| Opt S | Clear all solos |
| Shift R | Arm |
| A | Show / hide automation |
| Shift A | Show / hide take lanes |
| Opt Up / Opt Down | Move the track up / down |
| Shift Cmd T / Opt Cmd T | New audio / MIDI track |
| Cmd Delete | Delete track |
| **Clips and editing** | |
| Cmd Z / Shift Cmd Z | Undo / redo |
| Opt Cmd Z | Undo history |
| Cmd X / C / V | Cut / copy / paste of clips. Needs work: studio-features. Until it is built, Cmd C says "Copy is not here yet: Option-drag a clip to copy it" |
| Cmd D | Duplicate |
| Cmd A | Select all |
| Delete | Delete the selection |
| Cmd T | Split at the playhead (a range at both ends: Left out with the range, revision 2d) |
| 0 | Mute the selected clips |
| Q | Quantise (MIDI) |
| **View** | |
| Cmd = / Cmd - | Zoom in / out |
| Z | Zoom to the selection |
| Shift Z | Zoom to fit the song |
| Opt Cmd = / Opt Cmd - | Taller / shorter tracks |
| Cmd scroll, pinch | Zoom at the pointer |
| Shift scroll | Scroll sideways |
| **Song** | |
| Cmd N / Cmd O / Cmd W | New song / open / put away |
| Cmd E | Export |

Single letters act only when the Studio has the keyboard and no text field is open, as today.

Changed from today: M mutes the selected track, and clip mute moves to 0; the split tool moves from T to 4. Both are the direction's decisions.

---

## 14. Beginner and expert paths

### Beginner: the first take needs no knowledge of tracks (frames i, j)

1. A new song opens with panels closed (frames i, j). The middle says "Nothing recorded in this song yet", one sentence on what a take keeps, and one button, **Record take · Band** (R); New track... is in + Track and appears here only after the first take. Under them: who will be recorded (with their colours); then, when someone would be left out, the orange **1 left out** sign, who and why ("Mason's vocals: no input chosen") and **Choose on the Stage**; then what will happen: "Click on · 1 bar count-in · 120 bpm · Space stops".
2. If nobody is in the room, the sentence becomes "There is no one in the room yet" and the first button becomes **Go to Stage**.
3. Press **Record take · Band** or R. The Record button blinks, the counter counts the bar in, then everything turns red and the tracks appear on their own, one per player, with waveforms growing.
4. Space stops. The take is "Take 1" inside the folder "Full band takes", which is left **open** this first time so the result is visible. The help line says: "Take 1 recorded. Space plays it back. R records another take."
5. Later takes: R again. The folder's take chooser (previous / next) switches between them. No lanes, no arming, no routing needed.

A beginner never has to open the inspector, browser or lower zone, pick a tool, or right-click. The smart pointer does move, trim, fade and gain by position, and the help line says which.

### Expert

- Everything on the keyboard (section 13), and every command in the menu bar with its key.
- Typed values everywhere: counter, tempo, clip gain, levels, pan, send levels, automation value.
- The Song mixer (X) and the Effects tab (D) for everything a channel strip does; the inspector to read a track at a glance.
- Modifier grammar is always written in the help line for the thing under the pointer, and the held modifier lights up.

---

## 15. Hover-help text

Format: **Name**. Description. Then actions. While dragging, the description is replaced by the live value.

| Under the pointer | Help line |
|---|---|
| Song tab | **Quiet 8856**. A song. Click open · Double-click rename · Drag reorder · Cross put away (it is kept) |
| + tab | **New song**. Starts an empty song at the band's tempo. Cmd N |
| Go to start | **Go to start**. Return |
| Stop | **Stop**. Space. After a recording the playhead goes back where the take began. Again: back to where play began |
| Play | **Play**. From the playhead. Space |
| Record take, tracks armed | **Record take · 2 tracks**. Records only Electric solo and Vocals. Turn their R off to record the whole band. R |
| Record take, nothing armed | **Record take · Band**. Records everyone in the band after one bar of click. Press R on a track to record only that track. R |
| 1 left out | **1 left out**. Mason's vocals will not be recorded: no input chosen. Choose an input on the Stage. Click see who, and why |
| Bars counter | **Position**. Bars and beats. Drag change · Double-click type |
| Time counter | **Position**. Minutes and seconds. Double-click type |
| Tempo | **Tempo**. The song's tempo; the click and the Stage use it too. Drag change · Shift-drag 0.1 · Double-click type · Shift T tap |
| Signature | **Time signature**. Beats in a bar |
| Loop | **Loop**. Plays the light bar in the ruler round and round. L · Cmd L loop the selection |
| Punch | **Punch in/out**. Records only inside the red bar in the ruler. Shift P · Drag in the time ruler to draw the range |
| Click | **Click**. K |
| Count-in | **Count-in**. Bars of click before recording starts |
| Smart pointer | **Smart pointer**. Moves, trims, fades and sets gain depending on where you point at a clip. 1 |
| Split | **Split tool**. Click a clip to cut it. 4 · Cmd T splits at the playhead |
| Snap | **Snap**. Drags stick to the grid. N · Hold Shift to ignore it |
| Grid | **Grid**. Auto follows the zoom |
| Follow | **Follow**. The view keeps up with the playhead. F |
| Zoom | **Zoom**. Cmd = in · Cmd - out · Shift Z fit the song · Z the selection |
| Panel buttons | **Inspector** I · **Lower zone** X E D · **Browser** B |
| Export | **Export**. A mix of the song, and a file per track if you want. Cmd E |
| Bars ruler | **Ruler**. Click move the playhead · Drag draw the loop · Shift ignore snap |
| Loop bar | **Loop range**. Bars 37 to 45. Drag ends resize · Drag middle move · L on / off · Cmd L loop the selection |
| Time ruler | **Time ruler**. Drag draw the punch range |
| Punch bar | **Punch range**. Bars 41 to 45. Drag ends resize · Shift P on / off |
| Marker lane | **Markers**. Double-click add · Shift M add at the playhead |
| Marker | **Marker · Chorus**. Click go there · Drag move · Double-click rename · Delete remove |
| + Track | **Add track**. A player's tracks, an empty track, a folder, a bus |
| Track height | **Track height**. Opt Cmd = taller · Opt Cmd - shorter · Drag a header's bottom edge for one track |
| Header | **Electric solo**. Yash's electric, as heard. Click select · Drag move · Double-click the name rename · Drag the bottom edge height |
| Kind "wet" | **Wet**. The sound as it was heard when recorded, after the player's plugin |
| Kind "dry" | **Dry**. The plain recording, before the amp. Add effects to build a new sound from it. Muted to begin with, because the wet track already holds the sound |
| Dry / MIDI button | **Dry copy**. Shows the plain recording kept under this track. Muted, so you hear the amp. Click show or hide |
| Hear dry (inspector) | **Hear dry**. Plays the guitar as it came in, with no amp. Hear wet brings the amp back |
| Kind "MIDI" | **MIDI**. The notes that were played. They play the player's plugin as it is set now, so the sound can still be changed |
| Kind "output 3/4" | **Output track**. One output pair of the drum plugin, recorded on its own |
| Kind "bus" | **Bus**. Other tracks play into it or send to it, to share a level or an effect |
| Song master | **Song master**. Everything in the song passes through it last, on its way to the Main mix |
| R | **Arm**. Record this track when Record is pressed. Shift R · Opt-click all |
| R, disabled | **Arm**. This track's player is not in the room: add them on the Stage |
| Where I was (no I button) | Players hear themselves through their own mixes (Mixes tab) |
| M | **Mute**. M · Opt-click all |
| S | **Solo**. Hear only soloed tracks. S · Cmd-click only this · Opt S clear all |
| Take lanes button | **Take lanes**. 3 takes. Shows them under the track so you can choose the best parts. Shift A |
| Automation button | **Automation**. Shows the volume curve under the track. A |
| Level | **Electric solo level**. −2.0 dB. Drag change · Shift-drag fine · Double-click 0 dB · Click the number type |
| Meter / clip light | **Level**. Peak −6.1 dB. Click the red light to clear · Opt-click clear all |
| Folder triangle | **Folder**. Shows or hides the tracks inside |
| Band take chooser | **Band take**. Which take of the whole band is heard. Arrows previous / next · Menu choose, rename, delete |
| Clip body | **Clip · Solo**. Body. Drag move · Opt-drag copy · Shift-drag ignore snap · Double-click the name rename · 0 mute · Cmd T split at the playhead |
| Clip fade corner | **Clip · Solo**. Fade in, 350 ms. Drag change · Double-click remove |
| Clip gain handle | **Clip · Solo**. Gain −2.0 dB. Drag change · Shift-drag fine · Double-click 0 dB |
| Clip edge | **Clip · Solo**. Start. Drag trim · Shift-drag ignore snap |
| Takes badge | **Takes**. 3 takes of this stretch. Click show them |
| Empty lane, upper half | **Lane**. Click move the playhead (drag to select time: Left out of stage 4, revision 2d) |
| Empty lane, lower half | **Lane**. Drag select clips · Double-click move the playhead |
| Take lane | **Take 3 · best ending**. Drag across use this stretch · Click a piece use it · Double-click use the whole take · Opt-click hear this take alone |
| Comped clip | **Solo · from takes 1, 2, 3**. What you hear, pieced together from the takes below |
| Use all | **Use all**. Use this take for the whole stretch |
| Automation lane | **Volume of Vocals double**. Click add a point · Drag a point move · Opt-click a point delete · Shift-drag fine |
| Browser effect | **NBandEQ**. Effect, built into macOS. Drag onto a track · Return add to Electric solo |
| Browser file | **Solo take 2**. 0:16, recorded today. Drag onto a lane |
| Inspector Main mix row (wet track) | **Recorded at Yash's Main mix level**. Yash's level and pan when this was recorded. It stays with the recording: the Mixes tab no longer changes it |
| Doubled (kind line) | **Doubled**. Recorded with the Doubler: what Yash played on the left, a copy just behind on the right. Through one output: "Recorded with the Doubler. Through one output the two copies play together: thicker, not wider." |
| Lower zone tab | **Song mixer**. Levels of the recorded song. What the band hears live is on the Mixes tab. X |
| Anything locked | (name). Not while recording: press Space or Stop first |

Right end of the line: the last thing done ("Trimmed Solo"), then the save state ("All changes saved", "Not saved yet: your first take saves the song."). Clicking the last-thing text opens the undo history.

---

## 16. Where every existing function goes

Nothing the Studio does today is removed. "Menu" means the macOS menu bar.

### Song tabs

| Today | New home |
|---|---|
| Click a tab to switch | Same |
| Double-click a tab to rename | Same; File > Rename song |
| Drag a tab to reorder | Same |
| Cross: put the tab away | Same, on the current tab; File > Put song away (Cmd W) |
| "+": new song with an inline name field | Same; File > New song (Cmd N) |
| Chevron menu "Open a song again" | Down-arrow tab; File > Open song, Open recent |
| Right-click: Rename, Put away, Show its files in Finder | Same menu; all three in File |
| Tabs dead while recording, with a tooltip | Tabs greyed; reason in the help line |

### Transport bar

| Today | New home |
|---|---|
| Back to start (Return) | Toolbar button; Return |
| Play / stop (Space); second stop returns to where play began | Play and a separate Stop button; Space |
| Record (R), with the one-second guard | Toolbar; R |
| Position: bar | Bars counter |
| Position: time | Time counter |
| Tempo: drag, Shift-drag 0.1, double-click to type; warning when audio exists | Tempo field in the counter, same gestures and same warning |
| Meter: menu of beats in a bar | Signature field, same menu |
| Loop (L) | Toolbar; L |
| Punch button; hint "Alt-drag in the ruler" when no range | Toolbar; Shift P; the time ruler row draws the range by plain drag (Alt-drag in the bars ruler kept) |
| Click (K) | Toolbar; K |
| Count-in menu: None, 1 to 4 bars | Toolbar menu; Transport > Count-in |
| Snap (N) | Toolbar; N |
| Grid menu: Bar, Beat, 1/2, 1/4 | Toolbar menu, plus Auto; Edit > Grid |
| Split tool (T) | Tool 4 in the tool group |
| Follow playhead (F) | Toolbar; F |
| Export (Cmd E) | Toolbar; File > Export |

### Track column header and status line

| Today | New home |
|---|---|
| "TRACKS" caption | Removed (a caption, not a function); the track count takes its place |
| Gear: Studio settings (colour tracks by instrument / player / own; six colour schemes) | Settings > Appearance; per-track colour and "Auto" in the inspector; Track > Colour |
| "+ Track" menu: Record a band member (tick list) | + Track menu, first group |
| "+ Track": Audio track, MIDI track, New folder | + Track menu; Track menu |
| "+ Track": Bus, Master track | + Track menu ("Bus", "Song master"); Track menu |
| Status line: last action / next undo | Right end of the help line; Edit > Undo (action) and Undo history |
| Status line: save state | Right end of the help line |
| Status line: Mixer button (X) | Lower zone tab "Song mixer"; toolbar panel button; X |
| Status line: HEIGHT − + | Buttons above the headers; Opt Cmd = / - |
| Status line: WIDTH fit − + | Toolbar zoom group; Cmd = / -; Shift Z |
| Refusals shown as status text ("Not while recording: stop first") | Right end of the help line with a red dot, and kept in Window > Messages |

### Ruler

| Today | New home |
|---|---|
| Click: move the playhead | Same, bars row |
| Drag: set the loop range | Same |
| Drag a loop end / the loop's middle | Same; the bar now always has visible legs |
| Alt-drag: set the punch range | Plain drag in the time row; Alt-drag in the bars row kept |
| Shift while dragging: ignore snap | Same |
| Right-click: Loop on/off | Loop button; L; double-click the loop bar; same right-click |
| Right-click: Set loop to selection | Cmd L; Transport > Loop selection; clip right-click |
| Right-click: Record only inside the punch range | Punch button; Shift P |
| Right-click: Set punch range to the loop / to the selection | Transport > Punch in/out submenu; ruler right-click |
| Right-click: Clear punch range | Select the punch bar and Delete; Transport; ruler right-click |
| Right-click: Add a marker at... | Marker lane (double-click); + above the headers; Shift M |
| Right-click: Rename this marker | Double-click the flag |
| Right-click: Delete this marker | Select the flag, Delete |
| , and . previous / next marker | Same keys; arrows beside "Markers" |

### Track header

| Today | New home |
|---|---|
| Colour bar | 3 px stripe |
| Name; double-click to rename | Same |
| FX button (lit when the track has effects): opens the effects menu | Lower zone Effects (D); the Song mixer strip's Effects section; track right-click > Effects |
| FX menu: Open | Double-click a slot |
| FX menu: Turn on / off | The slot's light; Opt-click the slot |
| FX menu: Move earlier / later | Drag the slot |
| FX menu: Remove | Select the slot, Delete; slot right-click |
| FX menu: Add effect > plugins by maker, "Built into macOS" | Add effect in the Effects tab (same list); browser Effects tab by drag |
| FX status ("Loading...", an error) | Shown in the slot |
| Takes icon: show take lanes | Take-lanes button with count; Shift A; clip badge |
| Automation icon: menu Volume / Pan | Automation button (A); the lane's parameter menu and + |
| Kind chip WET / DRY / MIDI / BUS / MAIN / OUT | Plain text after the player's name |
| Sentence ("Sound as it was recorded"...) | Help line; inspector name plate |
| Long tooltip explaining wet / dry / MIDI / bus / master | Help line on the kind text |
| R, M, S | Same letters; M now blue, S yellow, R red |
| R disabled when the player is not in the room, with a message | Same, reason in the help line |
| Volume slider (double-click 0 dB, Shift fine) | Fader with value, same gestures, plus typing |
| Pan slider (double-click centre) | Pan bar with value |
| Amber thumb when automated | Thumb in the track's colour and an "A" on the value |
| Meter | Meter with peak hold and clip light |
| Red wash when armed | Red wash only while recording; armed is the red R (direction section 7) |
| Folder: triangle, double-click to open or close | Same |
| Folder: M, S | Same |
| Band folder: take chooser, previous / next, menu (choose, Rename this take, Delete this take) | Same, in the folder header |
| Drag a header to reorder; drop into a folder at its foot | Same; Opt Up / Opt Down; Track > Move up / down |
| Drag the bottom edge: track height | Same |
| Right-click: Rename | Same; double-click; Track menu |
| Right-click: Colour > (or "by instrument (Studio settings)") | Inspector > Colour; Track > Colour; same right-click |
| Right-click: Effects... | Same: opens the Effects tab (D) |
| Right-click: Output: main mix / bus | Song mixer strip (its one home); the inspector reads it |
| Right-click: Sends > bus > Off or a fixed dB level | Song mixer strip, any level; the inspector reads them |
| Right-click: Separate outputs > Add a track for each output in use | + Track menu |
| Right-click: Separate outputs > Out n/m | + Track > A track for each drum output in use |
| Right-click: Move up / Move down | Same right-click; Track menu; Opt Up / Down |
| Right-click: Delete track / Delete folder (with its confirmation) | Same right-click; Track > Delete track (Cmd Delete); same confirmation |
| Right-click on a take's name in the header: the take menu | Take lane header buttons and the same right-click |
| Controls disabled while recording | Section 12 |

### Lanes and clips

| Today | New home |
|---|---|
| Drag a clip: move (other tracks of the same kind too) | Same |
| Alt-drag: copy | Same (Option) |
| Drag an edge: trim | Same |
| Fade handles | Same, at the top corners, with the curve drawn |
| Clip-gain read-out; drag it | Gain handle at the top centre (click the number to type); the inspector reads it |
| Shift: ignore snap | Same |
| Rubber band to select; Shift adds | Lower half of an empty lane; Shift adds |
| Click a clip; Shift-click adds or removes | Same |
| Double-click an empty lane: playhead there | Same, plus single click in the upper half |
| Double-click a MIDI clip: piano roll | Same (opens the Editor tab of the lower zone) |
| Takes badge on a clip: takes menu | Badge opens the take lanes; clip right-click > Take; inspector > Take |
| Right-click: Split at (position) | Same; Cmd T; Split tool |
| Right-click: Duplicate | Same; Cmd D |
| Right-click: Mute / Unmute | Same; key 0 |
| Right-click: Rename | Same; double-click the clip header |
| Right-click: Clip gain > Louder by 1 dB / Quieter by 1 dB / Back to 0 dB | Gain handle (drag, double-click for 0 dB, click to type); Edit > Clip gain keeps the three commands |
| Right-click: Remove fades | Same; inspector button; double-click a fade handle; Edit menu |
| Right-click: Takes > Take n; Show the takes as lanes | Clip right-click > Take; Shift A |
| Right-click: Loop the selection | Same; Cmd L |
| Right-click: Zoom to the selection | Same; Z |
| Right-click: Delete / Delete n clips | Same; Delete key |
| Empty-lane right-click: Move the playhead here | Same; click in the upper half |
| Empty-lane right-click: Select all clips | Same; Cmd A |
| Empty-lane right-click: Split tool | Tool group; key 4; right-click > Tool |
| Empty-lane right-click: Snap to the grid | Toolbar; N |
| Empty-lane right-click: Zoom to fit everything | Toolbar; Shift Z |
| Take lanes: drag across a take | Same |
| Take lane right-click: Use this take throughout | "All" on the lane header; double-click the lane |
| Take lane right-click: Name this take | Double-click its name in the lane header |
| Take lane right-click: Delete this take | Select the lane header, Delete; same right-click |
| Take lane right-click: Flatten | Track menu; track right-click; same right-click |
| Take lane right-click: Hide the take lanes | The take-lanes button; Shift A |
| Automatic crossfade where takes meet | Kept; now drawn as a cross mark |
| Automation lane: click to add, drag, Alt- or right-click to remove | Same |
| Folder lane: overview of the tracks inside | Same, one bar per track |
| Growing waveform while recording | Same, red |
| Inline rename box | Same |

### Keys and wheel

| Today | New |
|---|---|
| Space, Return, R, L, K, N, F, X | Same |
| T split tool | 4 |
| M mute the selected clips | 0 (M now mutes the selected track) |
| Z, Shift Z | Same |
| , and . | Same |
| Left / Right (Shift: a bar) | Same |
| Delete; Escape (cancel drag, leave the tool, deselect) | Same |
| Cmd Z, Shift Cmd Z, Cmd D, Cmd T, Cmd A, Cmd E, Cmd =, Cmd - | Same |
| Wheel: Cmd zoom width; Cmd Alt zoom height; Shift sideways; pinch | Same |

### Empty state

| Today | New home |
|---|---|
| "Nothing recorded yet" and a sentence | Section 14 |
| One arm button per player | "+ Track > Record a player"; "New track..." in the empty state opens that menu |
| "Add an empty track" | "New track..." |
| "Ready. Press Record (R)..." line once armed | Help line |

### Song mixer pane, piano roll, sheets

Reached from here by the lower zone tabs (X, E, D), double-clicking a MIDI clip, the Export button and Settings. Their own functions are mapped in the lower-zone spec.

---

## 17. New work this design asks of engineering

Revision 2. Most of stage 4 is presentation of things the engine already does; the screens themselves are built by studio-features with ux-designer's components.

| # | Work | Owner |
|---|---|---|
| 1 | Inspector (readings), browser (Effects, Song files), panel buttons | studio-features |
| 2 | Record take choosing band take or armed tracks, with its label; the **1 left out** sign in toolbar, shell and empty song | studio-features |
| 3 | Band folder: one row per instrument, its dry or MIDI copy folded behind Dry / MIDI; "Not in Take n" rows; Hear dry | studio-features |
| 4 | A take remembers it was recorded doubled; kind line and one-output help line | studio-features, plugin-host |
| 5 | Every song gets a Song master, pinned at the foot (decided, open question 3) | studio-features |
| 6 | Wet tracks (and the wet audio of a MIDI instrument) keep the player's Main mix level and pan from the moment of recording and stop following the live mix; dry tracks are recorded at 0 dB and centre and take neither; migration gives existing wet tracks today's values; the inspector's "Recorded at ..." row (decided, open question 5; revision 2c) | studio-features, audio-engine; architect to review the migration |
| 7 | Level, pan, M and S stay live while recording; arm, effects, tools and song changes lock (decided, open question 6) | studio-features, audio-engine; architect to review |
| 8 | Effects panel into the lower zone; Song mixer strips without arm or monitor buttons, no strip for MIDI tracks | studio-features |
| 9 | Placing a song file on a lane; marker drag and click-to-go; Auto grid; typed counter | studio-features |

| 10 | Hear one take alone (Option-click a take lane); cut, copy and paste of clips | studio-features |

Left out of stage 4 (not drawn): input monitoring, Range / Pencil / Eraser tools, dragging a time range in an empty lane (5.2 zone 9), solo-safe, automation modes, track notes, import, browser preview and Finder tab, audio clip editor.

---

## 18. Open questions for the owner

Revision 2c: all answered. Each question keeps its recommendation and the owner's answer, so the reasoning stays on record. Settled before revision 2: the Effects tab's key is D (built in 3e); double-click on an audio clip selects it and shows it in the inspector (no audio editor in stage 4); only Read automation, no modes, in stage 4; the smallest window is 1240, not 1100.

1. **A track's level in two places.** The one-home rule would put the level only on the Song mixer strip. Every DAW shows it on the track header too, and the Studio is mostly used with the mixer closed. **Recommended:** the level (with M and S) on both header and strip, the same value, as the one exception, like the Main mix level in a player's Stage header. Pan, effects, sends and output stay on the strip only. **Decided (owner, 2026-12-13):** yes, header and Song mixer strip.
2. **Dry and MIDI copies folded** (redesign-status decision 3). **Recommended:** folded behind a small Dry / MIDI button on the wet track, so a beginner sees one row per instrument; the expert opens the ones they want, and the inspector says what each copy is. **Decided (owner, 2026-12-13):** yes, folded by default.
3. **Every song gets a Song master** (decision 4). **Recommended:** yes, made with the song and pinned at the foot; it costs nothing when its fader sits at 0 dB. **Decided (owner, 2026-12-13):** as recommended.
4. **One record button that says its target.** **Recommended:** one button, "Band" or "n tracks", rather than two buttons (Record take and Record armed). Arming a track is the act that changes it, and the label shows the change before anyone presses. **Decided (owner, 2026-12-13):** as recommended.
5. **Recordings follow the player's live Main mix level and pan.** Today a recorded track plays at the player's current Main mix level and pan times its own. Turn someone down in the room tonight and last week's song changes too. **Recommended:** copy the level and pan into the new tracks when they are recorded and stop following; on migration, existing songs take today's values, so nothing jumps. **Decided (owner, 2026-12-13):** "the 'wet' track should, the 'dry' track shouldn't". The designer's reading, which the owner may correct: a wet track (and the wet audio of a MIDI drum or keys instrument) takes the player's Main mix level and pan at the moment it is recorded and no longer follows the live mix; a dry track takes neither and is the plain input at 0 dB and centre, ready to be used again later; existing wet tracks are given today's values on migration. The inspector reads "Recorded at Yash's Main mix level, −3.0 dB" on wet tracks and shows no such row on dry ones; the interim "Also follows ... Mixes ›" row and the "changes it too" sentence are gone. **Needs work: studio-features + audio-engine.** Two points the answer does not settle are in revision 2c (existing dry tracks, MIDI tracks).
6. **What stays live while recording.** **Recommended:** level, pan, M and S stay live (they change what is heard, not what is recorded); arm, effects, tools and song changes lock. Engineering to confirm it is safe. **Decided (owner, 2026-12-13):** as recommended.
7. **One side panel at a time below 1300 px.** **Recommended:** yes; at 1240 opening the browser closes the inspector. **Decided (owner, 2026-12-13):** as recommended.
8. **Where "doubled" shows.** **Recommended:** the word "doubled" in the kind line always (a fact about the take), "pan doubled" where its pan would be, and the sentence "Recorded with the Doubler. Through one output the two copies play together: thicker, not wider." only when the Main mix plays through one output. **Decided (owner, 2026-12-13):** as recommended.
9. **Return** is always "go to start"; renaming is by double-click or the menu, so a drummer pressing Return never lands in a text field. **Recommended:** keep. **Decided (owner, 2026-12-13):** keep.
10. **Click in the upper half of an empty lane moves the playhead** (today double-click). **Recommended:** keep, as Pro Tools and Logic do. **Decided (owner, 2026-12-13):** keep.
11. **Armed is a red R.** **Recommended:** keep the red R and the red Record label "n tracks"; the row turns red only while recording. **Decided (owner, 2026-12-13):** keep.
12. **Header width 268 px.** With pan gone, 268 gives the level fader its length. **Recommended:** keep 268. **Decided (owner, 2026-12-13):** keep 268.

---

## Revision S1 (2026-12-17): the Stage's treatment, mock-up

The owner, after the Studio's restyle: "Should the Studio's layout get the same treatment as the Stage, with simpler mixer strips, fewer words and less empty space?" "Mock it up." Mock-up only, nothing built: `Design/mockups/studio-simple.html` (review bar: screen, window size; hover anything for its tip). Pictures at 2x, all looked at: `Design/mockups/img/studio-simple-arrange.png`, `-mixer.png`, `-chain.png`, `-source.png`, `-editor.png`, `-empty.png` (1440 x 900), `-mixer-1240x760.png`. The arrange stays a real timeline (rulers, markers, loop, clips, waveforms, snap, zoom, tools).

**What moved**
- **Top bar** (the shell) now holds the transport: go to start, stop, play, **Record take · Band**, one counter (bars, time, tempo, 4/4); the time hides below 1400 wide. "Not recorded" and the Output master (meter, dB) at the right. The engine status ("Audio interface · 48 kHz · 5.8 ms") and the gear go to the footer, as on the Stage; "Not recording" goes (the Record button and the clock show recording).
- **Toolbar**: icons with hover tips for loop, punch, click, pointer, split, snap, follow, zoom, the three panels; words kept only where a value is shown (song tabs, **1 bar** count-in, **1/4** grid) and on **Export**.
- **Track header** (268 wide, 240 below 1400): colour stripe, player icon, NAME and player; arm (grey dot, red when armed), mute (speaker icon, as the Stage's mute node), S; a thin meter. Row 2 is a **mini chain**: WET / DRY / MIDI as plain text → the effects' icons in one block (dashed + if none) → a ring when it sends → arrow on to the Song master. A click on it opens the Effects tab on that track. Level is a thin line along the header's foot (drag; value in the tip and while dragging). Status only when wrong, one word after the chain (**SILENT** with its reason in the tip). The "Mason · wet" kind line and the warning sentence go to tips.
- **Song mixer**: strips share the width evenly (a grid: tracks get equal columns, the bus and the Song master fixed at the right after a line), so there is no empty middle. Each strip: colour bar, icon, name, player; a drawn chain (source → effect blocks → send knob → output) replaces the WET / EFFECTS / SENDS / OUTPUT text rows; then the fader with scale and meter on the left, pan knob, mute, solo and the dB value on the right.
- **Effects tab = the track's chain**, left to right like the Stage: the recording (Wet · take 3, Yash · In 3) → each effect (light, icon, word, plugin) → **+** → Send → Level · pan → Output. The chosen block joins the panel under it. An effect's panel: on switch, name, move earlier / later, bigger, own window, remove, then the plugin's own view. The recording's panel: take and Take lanes; Hear **Wet | Dry**; where it came from with Open on the Stage (the inspector's content).
- **Editor**: the same tool bar look (snap, grid, Quantise, strength, lanes); left column name, Silent, and the typed note fields in two columns; keyboard; velocity lane under a label.
- **Empty song**: one big record button, **Record take**, "The whole band, in one press.", one card per player (icon, name, green dot and instrument, what is kept: "Wet · Dry", "Wet · MIDI"; or orange "No plugin" with **Fix on the Stage**); click, count-in and tempo under it; **+ Track** small at the bottom right for anyone who wants tracks by hand. The explaining sentence moves to the footer's help line.

**Behind a click or hover**
- Take lanes, automation and **▸ Dry** show on the selected or hovered header only (and stay in the right-click menu and keys).
- Pan, sends and output in the header: the mixer strip or the chain. Inspector and browser keep their keys (I, B) and toolbar icons.
- The limiter switch (Lim): a click on the Output master value. Effect names: the tip and the Effects tab.

**Backed by**: everything drawn is built or backed in the status tables above and in `06-studio-lower.md` (pan, M/S, faders, meters, clip light, sends at any level, output menu, effects on/off/move/remove/own window, Hear dry/wet, take lanes, typed note fields, quantise, band-take not-recorded list). Folders and their strips are unchanged and not drawn.

**Would need engine work**
- Effect icons by kind (Delay, Reverb, EQ, Compressor): the plugin's category must be read when it is added (VST3 category; for AU, a lookup by name or none). Until then a plain plugin icon and the plugin's name. (plugin-host, small.)
- The send knob on a strip edits the first send only; a strip with two or more sends shows a count and opens the Send block. (view only, studio-features.)

**Glossary proposals** (not yet in `docs/glossary.md`): **Silent** (a track's one-word status when its MIDI plays through no plugin); **Send** as a block label (the glossary has "send" only in Studio help); **ALL** / **IN** as the source words on the Song master and a bus.

**For the beginner-advocate**: (1) Is the header's mini chain read as "what happens to this track", and found as clickable? (2) Mute as a speaker icon next to a lettered S: clear, or should solo get an icon too? (3) Is the thin level line under the header found without a number? (4) The empty song: does a first-time musician press the big button, and is "Fix on the Stage" enough for Ana?

---

## Revision T (2026-12-18): tracks that record an input, with no player

The owner, 2026-12-18: "when no one is in the room we should still be able to record by adding a track in the studio"; the plan, `docs/track-inputs-plan.md`, answered "Yes, start the build" (all six as recommended: Stage and phone Record take stay the band's; a track of no one keeps its take dry only, as it comes in; heard while armed by default; a new track is made armed on the first free input; MIDI tracks with an instrument of their own after phase 1; the built-in amp as a track effect decided after phase 1). This revision is step 1 of that plan: the screens. Phase 1 only (audio). Nothing here is built.

Mock-up: `Design/mockups/studio-track-inputs.html` (review bar: seven screens, two window sizes; hover anything for its tip). It is Revision S1's `studio-simple.html` with this revision's parts added; S1's look, words and layout are unchanged where this does not touch them. Pictures, all looked at (redrawn after the review, T13): `Design/mockups/img/track-inputs-nobody.png`, `-added.png`, `-recording.png`, `-menu.png`, `-mixed.png`, `-shared.png`, `-missing.png` (1440 x 900, 2x) and `-nobody-1240x760.png`, `-added-1240x760.png`, `-mixed-1240x760.png`.

Words: an **audio track** here is a track with no player (`member` empty) that is not a bus, folder or the Song master. Players' tracks are unchanged by everything below.

### T1. The empty song with nobody in the band (screen "nobody")

Replaces section 14 step 2 ("There is no one in the room yet" and one button, Go to Stage). Two ways in, side by side, as two cards; no big record button (there is nothing to record yet).

- Title **NOBODY IN THE BAND YET**, under it "Record on a track of your own now, or add the band first."
- Card **ON YOUR OWN** (the input socket icon): "Plug into the audio interface, add a track and press Record take." Button **+ New track** (the default, lit white). Under it, grey: "It starts on socket 1. Plugged in elsewhere? Choose it next."
- Card **WITH THE BAND** (two people): "Add each player on the Stage. Then one press records everyone." Button **Go to Stage**. Under it: "Each player gets a mix and a phone."
- Under the cards: click, count-in and tempo, as in the empty song with a band (S1): they are what a first take uses.
- Help line: "**Nobody in the band yet.** New track records one input on its own; Go to Stage adds the band."
- **New track** here makes the same track as **+ Track > Audio track** (T2): named Audio 1, on the first input no live player uses (with nobody in the band: Input 1), armed, Hear it on its automatic setting. Then, only from this button, the lower zone opens on the Effects tab with the new track's **INPUT** block chosen (screen "added"), so the first thing seen is its input, its meter moving and its sockets. From the + menu nothing opens: someone using the menu knows where to look.
- The words "room" go from this screen (the rooms were removed, owner 2026-12-18).
- The top bar's Record take, with nobody in the band and nothing armed, reads **RECORD TAKE** with no target and a grey dot. Pressed (or R): nothing starts, and the help line says "Nothing to record yet: add a track (+ Track) or add the band on the Stage." (`docs/track-inputs-plan.md` section 4: refuse with the next step, not "There is nobody in the band to record.")
- The empty song **with** a band is unchanged (S1): the big Record take, a card per player, **+ Track** at the lower right.

### T2. + Track menu (screen "menu")

Section 8's menu, with **Empty track** renamed **New track** and its audio row split in two:

| Row | Does | Key |
|---|---|---|
| **Audio track** · Input 1, armed | An audio track on the first input no live player uses, armed. The grey words name that input; with every input in use by a live player: "· no free input", and the track is made with no input, not armed | Shift Cmd T |
| **Audio track on ›** | A submenu of every input, each followed by who plays it: "Input 1 · free", "Input 3 · Yash's electric" (a player on standby: "Input 3 · Yash's acoustic, standby"); **Stereo pair**: "Inputs 5-6 · free", "Inputs 1-2 · John's bass on 2"; **Inputs of the second device ›** when there is one; then **No input** · for files. Choosing one makes the track there; armed if it has an input | |
| MIDI track, Folder | Unchanged (a MIDI track of no one stays silent and says so until phase 2) | Opt Cmd T |

Inputs another audio track uses are named with that track: "Input 4 · Vox double". Choosing an input someone already uses is allowed (plan 2.4); the menu only says who.

The direction's Track menu row "Monitor input (Shift I)" becomes **Hear the input (Shift I)** (T5).

### T3. The track header (screens "mixed", "shared", "missing")

An audio track's header is the S1 header with three changes. Everything else (stripe, icon, name, M, S, meter, level line, the chain opening the Effects tab) is as for any track.

1. **Where the player's name was: nothing; the input moves into the mini chain.** Row 2 begins with the socket icon and **INPUT 1** (or **INPUT 1-2** for a pair) where a player's track says WET, DRY or MIDI; a track with no input begins with **FILES**. The name line carries only the track's name, so the header does not get crowded. Icon: the input socket, colour: the "No player" colour (Settings > Appearance), the track's own if chosen.
2. **A Hear it button (headphones) to the left of R**, only on audio tracks with an input (direction 6.1's fixed order, I R M S; R, M and S stay in their columns on every row, so nothing else moves and players' rows have no gap). Lit green while the input is heard now; unlit when it is not; crossed headphones when it is set to Never. A click flips what you hear: heard now → **Never** (silent at once: the fast way out of a howl); not heard → **Always**. On an input a live player also plays (shared), a click switches only between **When armed** and **Never**: Always would play it twice (review point 3). Never is drawn as crossed headphones on a darker, outlined button, so it is not taken for "not heard now" (review point 11). **When armed**, the automatic setting, is chosen in the INPUT panel (T4). Shift I does the same as a click, on the selected tracks. Tips: "Hear it: you hear Input 1 now, because it is armed. Click: never (silences it at once)"; "Hear it: not heard here. Input 4 is Lee's vocals too, already in every mix. Click: never. Always would play it twice"; "Hear it: never. Click: hear it always. The input panel (D) has When armed".
3. **R follows `canRecord`.** Live on a track whose input the interface has; greyed on a track with no input ("Arm: this track has no input, so it cannot record. Choose an input in its chain (D)") or a missing one ("Arm: Input 9 is not on this interface. Choose another input in its chain (D)"). A new audio track is made armed (owner's answer 4).

Status words after the chain (S1's place for **SILENT**):
- **NOT CONNECTED** (orange, the Stage's word for a device that has gone), with **INPUT 9** in orange and the rest of the mini chain left out to make room: the input is not on this interface (`trackInputProblem`). Tip: "Input 9 is not on this interface. The track is kept and plays its takes; choose another input to record on it, or connect the interface it was on." It is left out of a take and not heard.
- **ALSO LEE'S** (grey, not a warning): the input is also a live player's (`trackInputSharedWith`). Tip: "Input 4 is also Lee's vocals. Both are recorded; it is heard once, through Lee's vocals."
- No input (FILES) is not a fault: no status word, R greyed.
- **No feedback warning on the header.** The app cannot know that an input is a microphone or that the Main mix plays through speakers in the same room, so a warning would be a guess. The caution is in the Hear it card (T4) and in the help line the first time a track is armed in a session ("Armed: you hear Input 1 now. A microphone near speakers can howl: click the headphones to silence it."). Hear it's header button is the one-click way out.

The meter shows what comes in (before the effects) while the track is armed, and the track's playback otherwise. The header's tip says which.

At 1240 px (header 240 wide) a long name is cut, as names already are, with the whole name in the tip: "VOX DOUB". **Open for studio-features:** if that reads badly, the Hear it button can drop to 20 px wide below 1400.

### T4. Choosing the input: the INPUT block of the track's chain (screens "added", "shared", "missing")

**This is the one home of an audio track's input and of Hear it.** It is the first block of the track's chain in the Effects tab (D), where a player's track has its recording block (S1, "Wet · take 3"). Its block reads **INPUT** with a small green headphones while heard, **Input 1** (orange when missing), and a thin two-bar meter. A click on the header's mini chain opens it, as for every track.

Why here and not in the inspector (the plan's section 5 proposed the inspector): the inspector is closed by default and explains rather than holds controls (section 9, Revision 2 item 5); S1 made the chain in the Effects tab the track's own panel, left to right like the Stage; and the Stage already teaches this exact block, INPUT with its sockets, its meter against AIM and its CLIP light, so a player who has set up their guitar on the Stage recognises it at once. The inspector reads it and links to it (T6).

The block's panel, four cards left to right (three below 1400 px wide: Take goes, its reading stays in the inspector):

| Card | Contents | Backed by |
|---|---|---|
| **COMES IN ON** | A menu of the inputs, as in T2 ("Input 3 · Yash's electric"...), and **MONO \| STEREO PAIR**. "The socket on the interface you are plugged into." A row of the interface's sockets, as on the Stage, each labelled with who plays it (**FREE**, **YASH**, another track's name such as **IDEA**, this track's in white with a tick, **+ LEE** when shared); a click on a socket records that input. Stereo pair: the sockets go in pairs, drawn as one plate. Missing input: the orange line "**Input 9 is not on this interface.** The track keeps its takes and plays them. Choose another input to record on it, or connect the interface it was on." and no socket ticked | `setTrackInput (id, left, right)`; who plays which input from the band and the song; the interface's input count and names as the Stage uses them; `trackInputProblem` |
| **LEVEL** | **LOUDEST −13.6 dB** (the highest of the last few seconds), the bar against **AIM** (−18 to −6 dB) and the **CLIP** light, latched until clicked, as on the Stage's INPUT window. The Stage's words: "Turn the gain knob on the interface while playing your loudest, until the loudest notes land in AIM." and "Guitar or bass straight in? Press INST on the interface, by its socket." (1400 px and wider). Missing: "Nothing can come in." | `trackInputLevel` (polled; the view holds the loudest and latches clip at full scale) |
| **HEAR IT** | **WHEN ARMED \| ALWAYS \| NEVER**. Under it one line of what is true now: green "You hear it now: it is armed." · grey "Not heard here: Input 4 is Lee's vocals too, and they are already in every mix. **Always** would play it twice." · grey "Not heard: Input 9 is not on this interface." Then, at 1440, where it is heard: "Played from Outputs 1-2, the interface's main outputs." (nobody in the band: no "Main mix", a word a person alone has not met) or "In the Main mix, and in each player's headphones at their Song level." Only while it is heard: "A microphone near speakers can howl. Choose Never, or listen on headphones." (not on shared or missing inputs, where it is not heard; review point 5) | `setTrackMonitor`; heard now worked out as the plan's 2.2 rule; `trackInputSharedWith` |
| **TAKE** | "Take 2 of 2 · bars 5 to 14" and **Take lanes**, or "No takes yet."; "Each take is kept as it comes in, before the effects, so they can still be changed." | Built (as the recording block of a player's track) |

During a take the input menu, MONO / STEREO PAIR and the sockets lock ("Not while recording: press Space or Stop first", section 12); Hear it stays live (it changes what is heard, not what is recorded).

**Not drawn, no call behind it:** a meter on every socket, and with it "Sound is coming in on Input 3. Record that instead?" (the beginner-advocate's first point: "which socket am I in?" is the question most likely to stop someone alone; it needs a level per interface input, which the plan's calls do not give; T12 question 3 asks for it in phase 1). Until it exists the help line after New track says "Play: the bar moves. Not moving? Click each socket until it does."; the plan's 2.3 note that monitoring through effects with a delay is late (no call gives a track's effect delay; when one exists, the Hear it card says "You hear it 12 ms late: Reverb delays it. The take is not late.").

### T5. Why the Studio now has an I, for audio tracks only

Revision 2 item 4 said "No I (input monitor) anywhere in the Studio", for two reasons: players already hear themselves through their own chain and mixes, so a second way would be a second home and twice the sound; and the engine had nothing behind it. For a track with no player neither is true: nothing else plays its input to anyone, so without Hear it the person recording would hear nothing; and the engine now backs it (`setTrackMonitor`, `StudioMix` playing the input before the track's effects, plan 2.1 and 2.2). Players' tracks still have no I, for the first reason, which stands.

It is drawn as headphones, not a letter I: the S1 headers use icons (mute is a speaker), and "Hear it" is the word (T8). The direction's green ("input monitor, signal present") is its lit colour.

**One value, two controls (header button and the HEAR IT card).** This is a second exception to one home, like the track level (open question 1). Why: a howling microphone must be silenced from where the eye is, the header, in one click, and every DAW has input monitoring on the track header; the third setting, When armed, needs the card. See T10, question 1.

### T6. Inspector (screen "mixed")

For an audio track, the plate's sentence is "An audio track of its own. It records Input 1." (no input: "An audio track of its own, for files."). **Where it comes from** becomes readings and a link, like a player's track:

- **Input** Input 1 · mono (or "Inputs 5-6 · stereo pair", "none: for files", orange "Input 9 · not on this interface", "Input 4 · mono, with Lee's vocals")
- **Hear it** When armed · heard (green), or Always, Never, "When armed · not heard: Lee's vocals play it"
- **Kept** As it comes in
- Button **Choose input**: opens the Effects tab on the INPUT block (D).

Take, In the song, Colour and Clip as for any track. No "Recorded at ... Main mix level" row (it has no player).

### T7. Recording, and what Record take says (screen "recording")

- Record take names its target as now (Revision 2b): "Record take · 1 track" with Audio 1 armed. With a band and audio tracks armed, the armed tracks of both sorts: "Record take · 3 tracks". The first R lit, the help line: "Record take now records only Audio 1. Turn its red button off to record the whole band." (with nobody in the band: "Record take now records Audio 1."). The first time in a session a track with an input is armed, the help line also says "Armed: you hear Input 1 now. A microphone near speakers can howl: click the headphones to silence it."
- During the take: the top bar's button turns red with "Audio 1 · take 1" (two or more: "3 tracks · take 2"), the counter red, the row's red wash, the clip growing red, as for any track (section 12). Count-in, punch and loop as now.
- **Record take on the Stage and the phone stays the band's** (owner's answer 1): it records the band only, disarming audio tracks for its pass and arming them again after (plan section 4). Nothing on the Stage or the phone changes. Not drawn.
- At 1240 px the button keeps its target, "● 1 track" (glossary, Record take · 2 tracks); the mock-up of S1 dropped it, this one keeps it.
- After the take the help line: "Take 1 recorded on Audio 1. Space plays it back. R records another."
- Ending the take: as now.

### T8. Song mixer strip

An audio track's strip is a track strip (S1): its drawn chain begins with the socket icon and the input number (**1**) where a player's says WET, or **FILES**. No R and no Hear it on the strip (arming and hearing are the header's, as Revision 2 section 6 of `06-studio-lower.md`). Not drawn in the mock-up: it is the S1 strip with that one word changed.

### T9. Status of every new control

| Where | Control | Status |
|---|---|---|
| Empty song, nobody | Two cards, New track, Go to Stage | Needs work: studio-features (`StudioEmpty`; `newTrackButton` always shown, plan 5). New track: `Project::addTrack` + `setTrackInput` + arm |
| Top bar | Record take with no target and its refusal | Needs work: studio-features + audio-engine (the refusal's words, plan 4) |
| + Track | Audio track · Input n, armed; Audio track on › | Needs work: studio-features (`setTrackInput`; the first free input worked out from the band and the song) |
| Header | INPUT n / FILES in the chain; NOT CONNECTED, ALSO NAME'S | Needs work: studio-features (`trackInputProblem`, `trackInputSharedWith`) |
| Header | Hear it button, Shift I | Needs work: studio-features (`setTrackMonitor`) |
| Header | R by `canRecord` | Needs work: audio-engine (`canRecord`), studio-features |
| Header | Meter shows the input while armed | Needs work: studio-features (`trackInputLevel`) |
| Effects tab | INPUT block and its panel: menu, mono / stereo pair, sockets, Loudest, AIM, CLIP, Hear it, Take | Needs work: studio-features (all on the calls above; the socket row and meter drawing reused from the Stage's INPUT page) |
| Inspector | Where it comes from readings, Choose input | Needs work: studio-features |
| Song mixer | INPUT number / FILES in the strip's chain | Needs work: studio-features |
| Track menu | Hear the input (Shift I) | Needs work: studio-features |
| Not drawn | A meter per socket; the late-monitoring note; a feedback warning; MIDI tracks with an instrument (phase 2) | No call behind them |

Note for studio-features: the "heard now" reading follows the plan's rule (on: yes; off: no; automatic: while armed, unless a live player not on standby uses the same input). `trackInputSharedWith` should name only such a player, so the reading and the engine agree; a player on standby on that input does not silence it.

### T10. Words (hover help)

| Under the pointer | Help line |
|---|---|
| New track (empty song) | **New track**. An audio track on Input 1, armed and heard. Its input opens below, to change it |
| Go to Stage (empty song) | **Go to Stage**. Where the band is added: each player, their instrument, input and headphones |
| Record take, nobody, nothing armed | **Record take**. Nothing to record yet: add a track (+ Track) or add the band on the Stage |
| Audio track · Input 1 (menu) | **Audio track on Input 1**. An empty track that records Input 1 (free), armed. Shift Cmd T |
| A row of Audio track on › | **Input 3**. Yash's electric plays it too. Both are recorded; you hear it once, through Yash |
| No input (menu) | **No input**. A track for files: drag a song file onto it. It cannot record |
| INPUT 1 (header chain) | **Audio 1**. Records Input 1 as it comes in; its effects play on it. Click open its chain (D) |
| FILES (header chain) | **Loops**. No input: it plays its files. Choose an input in its chain to record on it |
| Hear it (header) | as T3 |
| NOT CONNECTED | **Input 9 is not on this interface**. Its takes still play. Choose another input to record on it, or connect the interface it was on |
| ALSO LEE'S | **Input 4 is also Lee's vocals**. Both are recorded; it is heard once, through Lee's vocals |
| INPUT block | **Input**. What this track records and how you hear it. Click choose |
| A socket | **Input 5**. Free. Click: record Input 5 on this track |
| MONO / STEREO PAIR | **Mono**: one input. **Stereo pair**: two inputs, left and right (a keyboard, a pair of microphones) |
| Loudest / bar | **Loudest**. −13.6 dB. Aim for AIM with the gain knob on the interface. If CLIP lights, turn it back a little and click the light |
| When armed / Always / Never | **Hear it**. When armed: you hear the input while R is lit. Always: even when it is not armed. Never: not heard (a microphone near speakers) |
| Kept as it comes in (Take card, inspector) | **Kept as it comes in**. One file a take, before the effects, so they can still be changed. Export makes a copy with them |

### T11. Glossary (added to `docs/glossary.md`)

**Audio track** (no player), **Armed**, **INPUT** in a track's chain, **Comes in on** (the card's title, as the Stage's input field is named in its help), **Mono** / **Stereo pair**, **Hear it** (When armed, Always, Never, and the headphones button), **No input** (for files), **FILES**, **NOT CONNECTED** (a track's input), **Input 9 is not on this interface**, **ALSO** *NAME'S*, **Kept as it comes in**, **Nobody in the band yet**, **On your own** / **With the band**, **Audio track on**, **Hear the input** (menu). "Monitor", "input monitoring", "direct monitoring", "aux", "input track" are not used.

### T12. Open questions

**Answered (owner, 2026-12-18, "Yes, all three"):** 1 yes (Hear it on the header and in the INPUT card), 2 yes (the lower zone opens on INPUT after New track), 3 yes (a level per interface input in phase 1, `float inputLevel (int input) const`, for the socket meters).

1. **Hear it in two places** (header button and the HEAR IT card), a second exception to one home. **Recommended:** yes: the header button silences a howl in one click where the eye is; the card holds When armed. The alternative, the header as a reading only, leaves a howling microphone two clicks and a panel away.
2. **The lower zone opening on the new track's INPUT** after New track in the empty song (T1). **Recommended:** yes, from the empty song only, so a first-timer sees the meter move and the sockets before pressing Record.
3. **A level for every interface input, in phase 1** (not among the plan's section 11 calls): `float inputLevel (int input) const`, read from the inputs `StudioMix` already has wired (plan 2.1). It would put a meter on each socket and let the panel say "Sound is coming in on Input 3. Record that instead?". **Recommended:** yes, for audio-engine in step 3 if the architect agrees it costs nothing on the audio thread beyond meters like the ones already taken; the screens then add the socket meters and that line.

### T13. The beginner-advocate's review (2026-12-18), and what was done

A read-only review of this revision and of every picture. What works, in its words: the empty song is clear and New track is the obvious button; opening on the INPUT panel with a moving meter is "the right first sight"; recording, the not-connected panel and Record take's refusal say what happened and what to do; INPUT 1 and FILES are not mixed up with WET, DRY or MIDI. Its points, and what was done:

| # | Point | Done |
|---|---|---|
| 1 | "Which socket am I in?" has no answer but clicking each one | **Taken in part.** A meter per socket needs a call the plan does not have: asked as T12 question 3. Until then the help line says "Click each socket until it does." |
| 2 | A guitar straight in: no INST hint, no amp | **Taken.** The Stage's INST sentence is in LEVEL; the + block's tip says "For an amp sound, add an amp plugin here, or add yourself as a player on the Stage". The built-in amp on a track is the owner's question 6, after phase 1 |
| 3 | On a shared input the header click goes to Always, the doubled sound the card warns of | **Taken.** On a shared input the click switches When armed / Never only (T3) |
| 4 | "Armed" is jargon | **Not taken; glossed instead.** Arm and armed are already the Studio's words (the arm button, Shift R, "Record take · 1 track", its help) and every DAW's; renaming them is an app-wide change for the owner to ask for. The word is added to the glossary with its plain meaning, and "R records" became "Record take (R) records" |
| 5 | The howl caution shown everywhere gets ignored | **Taken in part.** Shown only while the input is heard, and once in the help line at the first arm. Not orange: orange means something to fix (direction 3.1), and nothing is wrong yet |
| 6 | "Main mix, Outputs 1-2" means nothing to someone alone | **Taken.** With nobody in the band: "Played from Outputs 1-2, the interface's main outputs." It does not promise the interface's headphone socket, which not every interface feeds from 1-2 |
| 7 | Socket 1 read FREE while Idea records it | **Taken.** Redrawn: IDEA |
| 8 | Glossary clash: "Comes in on"; AIM / AIM HERE | **Taken.** AIM, as the Stage says now. "Comes in on" stays the card's title: the Stage's input field uses it as its help name today; the glossary row is brought in line |
| 9 | "press Record" should name the button; the line under New track | **Taken**: "press Record take"; "It starts on socket 1. Plugged in elsewhere? Choose it next." |
| 10 | MISSING read as "the recording is missing"; WITH LEE as "recorded with Lee" | **Taken**: **NOT CONNECTED** (the Stage's word), **ALSO LEE'S** |
| 11 | Unlit and Never headphones look alike | **Taken**: Never is crossed on a darker, outlined button (Talkback in `track-inputs-mixed.png`) |
| 12 | At 1240 the target left Record take | **Taken**: "· 1 track" kept at every width |
| 13 | The phone: someone alone reaches for it | **Not taken.** A phone belongs to a player (plan section 6): with nobody in the band no phone is paired, and with a band the phone's Record take is the band's, as decided. There is nothing true to say on the phone to that person |

Its answer to T12 questions 1 and 2: yes to both, with point 3's limit on shared inputs. Question 3 came from its first point.

---

## Revision U (2026-12-21): import a song and separate its instruments, phase 1

The owner, 2026-12-21: "In the studio, I want to be able to import a song and have it split into the individual stems so that they can be used as backing tracks", all of it in an "Experimental" section, and, on building, "In Live Room (build it)". This revision is step D1 of `docs/stem-split-plan.md`: the binding screens and words for **phase 1 only**: import, Separate instruments, the Parts folder, each player's parts in their mix and on their phone, the export tick box, the job's states and failures, the Experimental menu and flask. It follows the plan's sections 5 to 7 (binding: the architect's engine, appendix A, wins over the earlier draft in appendix B wherever they differ; the beginner-advocate's changes of section 7 are applied). **Tempo and bars, practice speed and key, drum charts and chords are later phases**: nothing here is drawn or worded for them, and the import sheet has no tempo tick. Nothing in this revision is built.

Mock-up: `Design/mockups/studio-stem-split.html` (review bar: 14 screens, two window sizes; hover anything for its tip). It is Revision T's `studio-track-inputs.html` with its style copied unchanged (the player-tab tokens, `tokens-tabs.css`, which the S1 and T mock-ups use) and this revision's parts added. The player's Mix page and the phone are drawn as fragments; their spec is `04-mixer-and-phone.md`, Revision (2026-12-21).

Status marks as in Revision 2: **Built**, **Backed** (the engine holds it; only the screen is new), **Needs building: who** (step names from `docs/stem-split-plan.md` section 9: M1 song model, H1/H2 the helper, E1 the part channels, J1/J2 import and separate in the app, C1/P1 the phone, G1 the pause rule).

The made-up band in the mock-up: Mason (drums, sings harmonies), Yash (electric), John (bass), Lee (vocals), Ana (keys). "Everlong" stands for any imported file.

### U1. Experimental: where it is and how it is marked (screen "5a")

- **A menu in the menu bar, Experimental**, between Transport and Window (direction 1.2: the menu bar is the reference list). Phase 1 rows: **Separate instruments...** (on the selected audio clip; its grey right-hand word names it, "Everlong"), **Cancel separating** (greyed when nothing runs), then **Mix them like other tracks** or **Leave each player's part out again** (whichever applies to the selected Parts folder; the other is greyed). Disabled outside the Studio. No row is drawn for a later phase.
- **A button in the Studio toolbar**: the flask with the word **EXPERIMENTAL**, left of Export; at 1240 px the flask alone, the word in the tip. A click drops the same menu under it. Tip: "**Experimental**. Separate a song's instruments, and what it made. Made by the computer: it may be wrong in places."
- **The flask mark** (13 px, `--pt-text-3`, never coloured: nothing is wrong) on what separating made: the Parts folder's second line ("⚗ 12 PARTS"), the Song group head of a player's mix and the phone, the inspector of a part, the Separate sheet's title and the export row. Its tip everywhere: "**Experimental**. Made by the computer from the song. It may be wrong in places: check by ear." No banner, no dialog.
- An **EXPERIMENTAL** outlined tag only in the Separate sheet's title (the status-word style of ALSO LEE'S).
- No Settings page in phase 1: there is nothing to download or choose (U7).

| Control | Status |
|---|---|
| Experimental menu bar menu, toolbar button, flask marks | Needs building: studio-features (J2; menu rows on `commandRows`) |

### U2. Import (screens "empty", "1 Import sheet")

**Two doors, one sheet.**
- **File > Import audio...** (Shift Cmd I). The direction's "Import audio or MIDI..." stays "Import audio..." until MIDI import exists. The macOS chooser: WAV, AIFF, FLAC, OGG, MP3, M4A (AAC, ALAC). Then the import sheet.
- **A file dropped anywhere on the Studio** (a lane, the empty song, the song tabs) opens the same sheet. While dragging, the Studio gets the selection outline and the help line reads "Drop to play along to Everlong.mp3". A song to play along to always goes on a track of its own at bar 1 (the architect's 3: where Record take starts), so the drop point does not matter. Placing a file at a point on a lane (a loop, a sample) is not this feature: Revision T's tip "A track for files: drag a song file onto it" still must not ship.
- Import is not experimental: only separating is.

**The import sheet** (drops from under the toolbar, as Export does):

```
 Import Everlong.mp3                         4:10 · 44.1 kHz · stereo
 Put it in   ( ) This song  Tuesday jam
             (•) New song   [Everlong       ]
             [x] Separate instruments ⚗
                 About 6 minutes, only while nobody plays · 1.6 GB
 A song to play along to. Never in a take.            Cancel  [Import]
```

- **Put it in.** Default **New song** when the open song has a take or a clip, **This song** when it is empty. An empty song still carrying its automatic name is not asked about: the file goes there and the song takes the file's name. **New song** is named after the file (without its extension), editable. New: made at the device's rate. This song: one undo step, "Import Everlong".
- **Separate instruments** ticked by default (all four of the owner's uses need it). Ticked, Import also starts the separation with every part (U3's defaults): no second sheet. Its line gives the time (from the speed last measured on this Mac; the first time "A few minutes"), that it runs only while nobody plays, and the disk space. Too long (over 20 minutes): greyed, "Separating takes songs up to 20 minutes." Not set up: U7.
- The file is copied into the song's folder and converted to the song's rate; the user's own file is never changed and its path is not kept. Over 60 minutes: "**Can't import Everlong.wav**: Live Room takes songs up to 60 minutes."
- Return imports, Escape cancels. Cancel leaves nothing behind.

**Reading.** The helper reads and converts the file in the background (seconds). Meanwhile the new track's clip is drawn as an empty outline with "Reading Everlong.mp3..." in its name row; the message area says the same. When it is read, the help line says "**Everlong imported.** You can play along to it now." (and, with the tick, "It is separated while nobody plays.").

**The empty song** (S1) gains one quiet line under click, count-in and tempo: "Play along to a song: **Import audio...** or drop it here" (a plain, unlit button: Record take stays the one big thing). Revision T's "nobody in the band" screen gets the same line under its cards. Tip: "**Import audio**. A song to play along to. It can be separated into its instruments, so each player can leave their own part out. Shift Cmd I".

**The imported track** (screen "3a" shows it). Name: the file's name, **EVERLONG**. Icon: a note. Mini chain begins **ORIGINAL** where a player's says WET. No R (it records nothing): rows that cannot record give R's space to their name; M and S stay in their columns. It plays through the Song master like any track, so before separating every player hears it at their Song level. Its level starts lower than 0 dB, the same on every part later (the helper measures its loudness; "Turned down 7.5 dB to sit with the band" in the inspector and in the level's tip). Tip: "**Everlong**. The imported song. A song to play along to: never in a take." The clip's name row reads "Everlong ORIGINAL".

**Moving it.** The song and its parts move, trim and split together (one edit group). If M1 ships before the group, the clips are not draggable, with the tip "**Everlong** stays at bar 1 with its parts" (no "not built yet" words on screen).

| Control | Status |
|---|---|
| File > Import audio..., chooser, drop on the Studio, the sheet | Needs building: studio-features (J1), the helper's decode and convert (audio-engine, H1) |
| The empty song's line | Needs building: studio-features (J1) |
| The imported track, ORIGINAL, starting level | Needs building: studio-features (M1: `IMPORT`, `backing`) |
| Moving the song and its parts together | Needs building: studio-features (M1) |
| Track, folder, mute, undo | Built |

### U3. Separate instruments (screen "2 Separate sheet")

**Where the command is.** The clip's right-click menu, after Split at, with the flask: **Separate instruments...** (audio clips only); the Experimental menu and toolbar button (on the selected audio clip; with none, greyed: "Select an audio clip first: the song you imported"); the import sheet's tick. "Split" is not used: it is the Split tool's word.

**The sheet:**

```
 ⚗ SEPARATE INSTRUMENTS  [EXPERIMENTAL]                Everlong · 4:10
 [x] Vocals
     [x] Lead and backing apart
 [x] Drums                                              OFF FOR MASON
     [x] Each drum on its own track
 [x] Bass                                               OFF FOR JOHN
 [x] Guitar                                             OFF FOR YASH
 [x] Keys                                               OFF FOR ANA
 [x] Other · what is left           (always made; drawn ticked and grey)
 Unticked parts stay in Other. Guitar and keys bleed into each other; hi-hats are the weakest.
 About 6 minutes, only while nobody plays · 1.6 GB               Cancel  [Separate]
```

- Every part ticked. No quality question (the owner chose best quality).
- **OFF FOR MASON** at the right: whose headphones will leave it out automatically (U5). Shown only with a band. Vocals carry no name: they are never left out by themselves (tip: "Vocals: never left out by themselves. A singer turns them off on their phone").
- **Unticked parts stay in Other**, so the tracks always add up to the song.
- **Each drum on its own track**: Kick, Snare, Toms, Hi-hat, Ride, Crash and Drum room (tip: "The room sound around the kit"), in a Drums folder. Unticked: one Drums track. **Lead and backing apart**: two tracks, Lead vocals and Backing vocals. Both are one "Drums" and one "Vocals" in every mix.
- **Guitar**: its tip "One track for every guitar of the record."
- On a band take of our own (allowed, plan 10): the names column is empty and one line says "A band take: nobody's part is left out automatically."
- Return separates, Escape cancels.

### U4. While it separates (screens "3a", "3b", "3c")

The job has two homes, both drawn from state the app reads from the helper (`studio::MediaJobs`):

1. **On the Original's clip**: a 3 px bar along its foot and a dark label over its left end: flask, the state, and the action.
2. **In the footer's message area** (right of the help line, where messages live), from any song and tab: flask, the state, a small bar, **Cancel**. A click on the words goes to the clip.

| State (helper) | On the clip and in the message area | Help line |
|---|---|---|
| running | "Separating 62 % · 2 min left · **Cancel**" | "**Everlong** The imported song. You can play, edit and switch songs while it separates." |
| paused: someone played (an instrument above a playing threshold, not any signal: hum and hiss do not count) or the song played in the last 20 s, or an export runs | "Paused while you play · 42 % · carries on when you stop · **Cancel**" (bar drawn dimmer). Paused for 2 minutes with nobody pressing anything, it names the cause: "Paused: Lee's mic is picking up sound." (the player and instrument whose level holds it) | "**Paused while you play** So nothing disturbs the band's sound. It carries on 20 seconds after the last sound." |
| held: a take is counting in or recording | "Paused for the take · 42 %" | |
| queued: asked for during a take | "Starts when the take ends · **Cancel**" | |
| queued behind another job | "Waiting: Song 2 first · **Cancel**" | |
| paused for memory | "Paused: this Mac is short of memory · **Cancel**" | |

- **Never in the shell's top bar** (direction 1.3). Never a dialog.
- Everything keeps working: playing, recording, editing, other songs. The Original can be played and muted while it runs; it cannot be deleted ("Wait until it is separated, or cancel it").
- **One job at a time** for the whole app.
- **Cancel**: "Separation cancelled. Nothing was changed." The Original stays.
- **Undo of the import** while it runs cancels it, with the same message.
- **Another song open when it finishes**: "Everlong is separated. Its parts are added when you open Tuesday jam." They are laid when that song is next opened.
- **Quit or crash midway** (screen "6"): nothing is asked at quit (nothing is lost). The next time the song is open, the Original's clip label reads "Separating stopped at 60 %. **Carry on** · **Start again** · **Remove**". It never starts by itself. Carry on starts at the first unfinished step; Start again from the beginning; Remove throws away what was made and keeps the Original. The same three words are in the inspector of the Original.

| Control | Status |
|---|---|
| The sheet, its ticks, names, time and space lines | Needs building: studio-features (J2); time from a measured speed: audio-engine (H2) |
| The job: pause, hold, queue, cancel, carry on | Needs building: audio-engine (H1, H2), studio-features (J2) |
| The pause rule: a playing threshold, not any signal; after 2 minutes, "Paused: Lee's mic is picking up sound." | Needs building: G1 (audio-engine; the threshold and which instrument holds it, from the send meters the engine already has) |
| Clip label and bar, message area | Needs building: studio-features (J2) |

### U5. Done: the Parts folder (screens "4", "5b")

Laid in one undo step, "Separate Everlong", when the helper finishes:

```
 ([hp] = a small headphones mark)
 ▾ PARTS OF EVERLONG          ⚗ 12 PARTS                    M S
     LEAD VOCALS              PART → + → [hp]                  M S
     BACKING VOCALS           PART → + → [hp]                  M S
   ▸ DRUMS                    PART → + → [hp]  [hp] OFF FOR MASON   M S
     BASS                     PART → + → [hp]  [hp] OFF FOR JOHN    M S
     GUITAR                   PART → + → [hp]  [hp] OFF FOR YASH    M S
     KEYS                     PART → + → [hp]  [hp] OFF FOR ANA     M S
     OTHER                    PART → + → [hp]                  M S
   EVERLONG                   ORIGINAL (muted, M lit blue)  M S
```

- **The folder** is named **Parts of Everlong**, open by default; the Drums folder inside it closed (a beginner sees eight rows). Its second line: flask and "12 PARTS". At 1240 px its name is cut like any name, whole in the tip.
- **The tracks** keep their instrument's identity colour and icon (Settings > Appearance). Their mini chain begins **PART** and ends at a headphones mark, not the Song master: "**Drums**. A part of Everlong. Each player can leave it out of their own headphones." (That it skips the Song master is said in the inspector only.) Their effects work as on any track. In the Song mixer their strip's output reads "Mixes" and is not a menu (kept, not used, greyed with that reason); their sends likewise.
- **OFF FOR MASON** (grey status word after the chain, where ALSO LEE'S stands, led by a small headphones mark, [hp] above: it is about headphones, not the track): who does not hear this part now, automatic or set by hand. Two: **OFF FOR YASH, MIKE**. Three or more: **OFF FOR 3 PLAYERS** (names in the tip). The kit pieces carry none: their Drums folder does. Tip: "**Off in Mason's headphones**: Mason plays the drums. Mason turns them back on with their phone, or on Mason's Mix page."
- **The Original**, below the folder, **muted** (M lit blue), its clip grey. Tip: "**Everlong**. The original, muted: its parts play instead. Unmute it to compare (mute the folder then)."
- **M and S** in the Studio are everyone's, as always.
- **Message**: "**Everlong is separated: 12 parts.** Each player's own part is off in their headphones." (Without a band: "Everlong is separated: 12 parts.")
- **Undo** removes the folder and unmutes the Original; the files stay, so Redo works.
- **Inspector of a part** (screen "4"): plate with the flask, "Part of Everlong · 7 tracks" (Drums); the flask sentence; **In headphones**: "Off for Mason · auto" (or "· set by Mason"), "Everyone else hears it", "Each player can change it for this song, on their phone or their Mix page."; **In the song**: level, "Plays to: Main mix through its bus and the Song master, like any track. Each player's mix takes it before them." (the owner's change of 2026-12-21, step E1: a part is mixed like any recorded track; this line read "Main mix and each player's mix, past the Song master"), "Takes: never in one", "Export: included" (or "left out"); and the way to change it: "right-click Parts of Everlong, **Mix them like other tracks**."

**Mix them like other tracks** (the folder's right-click menu with the flask, and the Experimental menu): one undo step. **Since the owner's change of 2026-12-21 (step E1) the parts already play through buses and the Song master like any track in the Main mix and in exports, so this is no longer needed for mixing: it is the way to stop leaving each player's part out.** Every player then hears the parts in their Song level, after buses and the Song master like the rest of the song, and nobody's part is left out any more. (While parts are left out, a player's headphones take every track before its bus and the Song master: bus and Song-master effects are heard in the room and in exports, not in headphones. The words on screen for that, and the Help line below, are the ux-designer's to settle.) The OFF FOR words go, the chains begin as ordinary file tracks, the folder's second line reads "⚗ MIXED LIKE OTHER TRACKS". For mixing, remixing, sampling. **Leave each player's part out again** puts them back. Help: "**Mix them like other tracks** Through buses and the Song master, heard by everyone. Nobody's part is left out. One undo step."

| Control | Status |
|---|---|
| Parts folder, tracks, colours, Drums sub-folder, Original muted, one undo | Needs building: studio-features (M1, J2; folders, mute and undo: Built) |
| PART chain, output "Mixes" | Needs building: studio-features (M1), audio-engine (E1: `TrackPlan::part`) |
| OFF FOR words, inspector's In headphones | Needs building: studio-features, after audio-engine's E1 (the automatic rule and each mix's sends) |
| Mix them like other tracks / Leave each player's part out again | Needs building: studio-features (M1) |

### U6. Who hears what (the rule the words above report)

From the plan's section 5.8 and section 7 (binding):
- Six **part channels** reach every player's mix: **Drums, Bass, Guitar, Keys, Vocals, Other**. Lead and backing vocals are one Vocals; the kit pieces are one Drums.
- **Automatic**: a part is **off** in a player's mix while one of their instruments in use (not on standby) is of that kind: a kit leaves out Drums, a bass Bass, a guitar Guitar, keys Keys. **Vocals and Other are never off by themselves** (Mason sings to the record's vocals). It follows the instrument: John making their guitar live brings Bass back and leaves Guitar out.
- **A player's own change** (on their phone or their Mix page) lasts **for this song**. A new song starts automatic again.
- Two guitarists: Guitar is off for both; each hears the other live (the tip of Guitar says "One track for every guitar of the record").
- **Takes never hold the backing song** (Built: takes are tapped before any mix). **The room** hears it through the Main mix. On the Main mix page, nothing new is drawn.
- **The old recorder** (Mix.wav, still on a menu) records the Main mix, backing song included: its menu row gains "· includes the backing song". Needs building: studio-features.

### U7. Failures (screen "10" shows the first)

One sentence and a next step each; said where the action was; the song is left as it was.

| When | Words | Then |
|---|---|---|
| Separating not set up on this Mac (no separation files) | In the import sheet, in place of the tick, orange dot: "Separating isn't set up on this Mac. Ask whoever installed Live Room." The button reads **Import without separating**. From the clip menu or Experimental menu the command is greyed with the same sentence as its tip | No download button: the app cannot fetch the files (plan section 7) |
| A separation file is damaged | "**A separation file is damaged.** Ask whoever installed Live Room to replace it." | Separate greyed with that tip |
| Not enough disk, before starting | In the sheet, over the button, orange dot: "Needs about 1.6 GB free; there is 0.9 GB. Untick some parts or free up space." Separate greyed | Fewer ticks (Each drum on its own track first) lower the figure |
| The disk fills during the job | "**Separation stopped**: the disk is full. Nothing was changed." | What was made is removed |
| Not enough memory | "**Separation stopped**: not enough memory. Close other programs, then **Try again**." | |
| A file Live Room can't read | "**Can't open Song.xyz**: not a sound file Live Room can read. WAV, AIFF, FLAC, MP3 or M4A work." | Nothing added |
| A protected file | "**Can't open Song.m4p**: it is copy-protected." | Nothing added |
| Too long | "**Can't import Everlong.wav**: Live Room takes songs up to 60 minutes." / separating: up to 20 | |
| The helper stopped (crashed) | "**Separating stopped** at 60 %. **Carry on** · **Start again** · **Remove**" (as after a quit) | |
| Cancelled | "Separation cancelled. Nothing was changed." | |

### U8. Export (screen "9")

The export sheet (`06-studio-lower.md` 6.1) gains one row when the song has a backing song, under Range:

```
 Backing song   [x] Include the backing song   Everlong · 12 parts ⚗
                    Parts of someone else's recording: for your own use.
```

Ticked by default (the owner). Unticked: the mix is made without any track from the import (also after Mix them like other tracks), and **A file for each track** writes none for them. A muted part is never exported, as any muted track. Needs building: studio-features (M1).

### U9. Words (hover help, new)

| Under the pointer | Help line |
|---|---|
| Import audio (empty song) | **Import audio**. A song to play along to. It can be separated into its instruments, so each player can leave their own part out. Shift Cmd I |
| Put it in | **This song**: on a track of its own at bar 1. **New song**: a song named after the file |
| Separate instruments (tick, menu) | **Separate instruments**. A track for each instrument of Everlong. Each player's own part is left out of their headphones |
| OFF FOR MASON (sheet) | Left out of Mason's headphones automatically: Mason plays the drums |
| Experimental (toolbar) | **Experimental**. Separate a song's instruments, and what it made. Made by the computer: it may be wrong in places |
| The flask | **Experimental**. Made by the computer from the song. It may be wrong in places: check by ear |
| ORIGINAL | **Everlong**. The imported song, as it was. A song to play along to: never in a take |
| PART | **Drums**. A part of Everlong. Each player can leave it out of their own headphones |
| Paused while you play | **Paused while you play** So nothing disturbs the band's sound. It carries on 20 seconds after the last sound |
| Starts when the take ends | **Starts when the take ends** Nothing runs during a take |
| Carry on / Start again / Remove | **Carry on**: from the last finished step. **Start again**: from the beginning. **Remove**: throws away what was made; the original stays |
| Mix them like other tracks | as U5 |
| Include the backing song | **Include the backing song**. The parts of Everlong play in the exported mix. Untick for the band alone |

### U10. Glossary

Proposed rows added to `docs/glossary.md` (section "Import and separate", marked proposed until built): Import audio..., Put it in (This song, New song), backing song, Separate instruments..., Experimental (menu, button, flask, tag), Parts of *song*, part, the part names, ORIGINAL, PART, OFF FOR *NAME*, auto / set by *name* / Reset, Hear Everlong's drums, Mix them like other tracks / Leave each player's part out again, the job's states, Separating stopped at 60 %. Carry on · Start again · Remove, Separating isn't set up on this Mac / Import without separating, Include the backing song. Not used on screen: stem (except where Export already says "stems"), split (the Split tool's), AI, demix, Beta, Labs.

### U11. For the beginner-advocate (D2)

1. The import sheet starts a separation with no second sheet: is the tick's line ("About 6 minutes, only while nobody plays · 1.6 GB") enough warning?
2. "Paused while you play" standing still at 42 % during a rehearsal: read as working, not broken?
3. PART at the head of the chain and the headphones mark at its end: read without the tip?
4. "Our takes · and tracks" beside the six parts under "⚗ Everlong" in a player's mix (04 revision): clear which is which?
5. Is OFF FOR MASON on the Studio header understood by someone at the Mac who is not Mason?

### U12. Open questions for the owner

1. **The empty, unnamed song takes the file without asking** (and the song takes the file's name). Recommended: yes.
2. **The old recorder's Mix.wav**: keep it and say on its menu row that it includes the backing song (recommended), or retire it.
3. ~~**Not set up**~~ Answered by the beginner-advocate's review (D2): "Separating isn't set up on this Mac. Ask whoever installed Live Room."

### U13. The beginner-advocate's review (D2, 2026-12-21), applied

All seven required changes and the nice-to-haves are in the text above, in `04-mixer-and-phone.md` R1 to R4, the glossary and the mock-up:
1. The Studio's own strip beside the parts is **Our takes** · "and tracks" (Mix page and phone), then a thin divider, then the six parts under "⚗ Everlong".
2. **Hear Everlong's drums** (the song's name, not "the original"), on the phone and in the Mix page's tip.
3. Not set up and damaged files say who can fix them: "Ask whoever installed Live Room."
4. Disk: "Needs about 1.6 GB free; there is 0.9 GB. Untick some parts or free up space."
5. The import tick's line "About 6 minutes, only while nobody plays · 1.6 GB"; after import "You can play along to it now."
6. The pause listens for playing above a threshold; after 2 minutes paused it names the cause (U4). Needs building: G1.
7. A headphones mark leads OFF FOR MASON.
Nice-to-haves: the phone's Hear Everlong's drums switch sits right under More me while the song has parts; the phone's Song tab says "Separating stopped at 60 % · finish it on the Mac"; Drum room's tip "The room sound around the kit"; "past the Song master" only in the inspector, never a first-seen help line.

**Found on the way, to be corrected by E1 / U1 (not changed now):** the Studio's playback **is** in the Main mix (`Source/Engine.cpp` about line 909: `studioMix` out 0-1 into `master` in 0-1), so the room's speakers play the song. The existing sentence "The song plays only in headphones, not the speakers" (`Source/MixerPanel.cpp:30`, `Design/10-player-tabs.md` lines 185 and 379, and its glossary row) is wrong and must change when the parts are built. U6's "The room hears it through the Main mix" is the true statement.
