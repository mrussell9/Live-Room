# Studio tab, main window: design spec

Mockups: `Design/mockups/studio.html` (eight sections, a to h; built by `Design/mockups/build-studio.py`, which is only a generator and not part of the design). Rules this follows: `Design/02-direction.md`. The lower zone's contents (Song mixer, editor, effect chain, export and settings sheets) are specified by the lower-zone designer in `studio-lower.html`; this document only reserves the region and its tab bar.

Words are the glossary's: song, take, wet, dry, MIDI, bus, Song master, effects, click, player.

Marks used below:
- **New**: does not exist in the app today and needs engineering.
- **Moved**: exists today, in a different place.
- No mark: exists today and stays where people expect it.

---

## 1. The window at a glance

```
shell strip 36 px             Stage | Mixer | Studio      recording state · engine · phones · Output master · gear
Studio toolbar 32 px          song tabs | transport | counter | loop punch click count-in | tools | snap grid follow | zoom | panels | Export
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
|           | lower zone: 5 px divider + 22 px tab bar (Mixer X, Editor E,    |           |
|           | Effects D); open height 270 px by default                       |           |
+-----------+-----------------------------------------------------------------+-----------+
hover-help line 22 px
```

| Region | Size | Resizes | Notes |
|---|---|---|---|
| Studio toolbar | 32 px high | no | Section 2 |
| Inspector (left) | 240 px wide, 200 to 360 | drag its right edge | Key I. Closed by default for a new user |
| Track headers | 268 px wide, 200 to 400 | drag the line between headers and lanes | Below 232 px the pan value hides; below 216 px the pan bar hides |
| Ruler block | 50 px high: bars 20, time 14, markers 16 | no | Section 3 |
| Lanes | everything left over | | Never hides |
| Song master row | one track row, pinned | follows its own track height | Section 4.5 |
| Scrollbars | 12 px along the bottom, 10 px at the right | | |
| Lower zone, collapsed | 5 + 22 px | | Its tab bar is always visible, so the Song mixer is one click or one key away |
| Lower zone, open | 270 px default, 160 px to 70% of the height | drag the 5 px divider | One occupant at a time |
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
| 5 | **Stop** (**New** as a button; today Play toggles) | Stops playing or recording. A second press returns to where play began | | Space |
| 6 | **Play** | Plays from the playhead | Green while running | Space |
| 7 | **Record** | Records every armed track after the count-in. If nothing is armed and the song is empty, it does "Record the band" | Red glyph idle; blinking during count-in; filled red while recording | R |
| 8 | **Counter: bars.beats** | Where the playhead is. Drag up or down, or double-click to type a position (**New**: typing) | Digits red while recording | |
| 9 | **Counter: time** | Same position in minutes:seconds.tenths. Double-click to type (**New**) | | |
| 10 | **Tempo** | The song's tempo. Drag up or down (Shift = 0.1), double-click to type. With audio in the song it asks first, as today | Disabled while recording | Shift T taps (**New** in Studio) |
| 11 | **Time signature** | Menu: beats in a bar | Disabled while recording | |
| 12 | **Loop** | Loop on or off. The range is the light bar in the ruler | Lit neutral when on | L; Cmd L loops the selection |
| 13 | **Punch** | Record only inside the punch range (the red bar in the ruler). With no range yet, the help line says how to draw one | Lit neutral when on; the bar in the ruler turns bright red | Shift P |
| 14 | **Click** | Click on or off | Lit neutral when on | K |
| 15 | **Count-in** | Menu: None, 1 bar, 2, 3, 4 bars | Disabled while recording | |
| 16 | **Tools** (group of five, **New** except Split) | Smart pointer, Range, Pencil, Split, Eraser. Section 5 | Current tool lit neutral; all disabled while recording | 1 2 3 4 5; hold the key to use a tool for one drag |
| 17 | **Snap** | Snap to the grid on or off | Lit neutral when on | N; hold Shift while dragging to ignore snap |
| 18 | **Grid** | Menu: Auto (follows zoom; **New**), Bar, Beat, 1/2 beat, 1/4 beat. The button shows the value in force, for example "Auto · beat" | | |
| 19 | **Follow** | The view follows the playhead | Lit neutral when on | F |
| 20 | **Zoom out / fit / in** (**Moved** from the status line) | Timeline zoom. Fit shows the whole song | | Cmd -, Shift Z, Cmd =; Z zooms to the selection |
| 21 | **Panels** (three, **New**) | Inspector, lower zone, browser. Each icon shows which edge it opens on | Lit neutral when open | I, X or E or D, B |
| 22 | **Export** | Opens the export sheet (lower-zone designer) | Disabled while recording | Cmd E |

Key (musical key) is left out: nothing in the app uses it yet.

The toolbar never wraps. When the window is too narrow (mockup h, 1100 px) it gives things up in this order, and each one stays reachable: zoom buttons go into the overflow menu at the right end (keys and pinch still work); the five tool buttons become one button showing the current tool with a menu; the song tabs become one song menu; the time counter hides (click the bars counter to swap).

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

### 4.1 Three heights (mockup c)

| Height | Rows | What is visible |
|---|---|---|
| **Small**, 24 px | 1 | Colour stripe · name · player and kind · I R M S · meter with clip light |
| **Medium**, 44 px (default) | 2 | Row 2 adds: take-lanes button with the number of takes · automation button · volume fader with its dB value · pan bar with its value (C, L40, R25) |
| **Large**, 66 px and up | 3 | Row 3 adds: input · output · automation mode |

Drag a header's bottom edge to set that track's height (30 to 400 px, as today). Opt Cmd = / Opt Cmd - and the two buttons above the headers change all tracks. Cmd-Opt-scroll also changes all, as today.

### 4.2 Controls

| Control | Does | Gestures | Key |
|---|---|---|---|
| Colour stripe, 3 px | Identity colour (by instrument, by player or the track's own, from Settings > Appearance) | | |
| Disclosure triangle (folders) | Opens or closes the folder. Double-click the folder header does the same | | |
| Name | Double-click to rename | Return accepts, Escape cancels | Return on a selected track |
| Player and kind | Plain grey text: "Mason · wet", "Yash · dry", "Mason · MIDI", "Mason · output 3/4", "bus", "to Main mix" (Song master). Not clickable and does not look it | Hover: the help line gives the one-sentence meaning | |
| **I** input monitor (**New**) | Hear this track's input through the track | Green when on. Audio tracks only | Shift I |
| **R** arm | Record this track when Record is pressed | Red when armed; blinks in count-in; row turns red while recording. Disabled, with a reason in the help line, when the player is not in the room | Shift R |
| **M** mute | | Blue. Dim blue when muted by someone else's solo. Opt-click: all | M |
| **S** solo | | Yellow. Cmd-click: only this one. Shift-click: solo-safe (**New**). Opt-click: clear all | S; Opt S clears all |
| Take lanes button | Shows or hides this track's take lanes. Shows the number of takes; disabled when there is only one | Lit neutral when open | Shift A |
| Automation button | Shows or hides the automation lane (volume first; pan from the lane's own menu) | Lit neutral when open | A |
| Volume | Horizontal fader, same law as every fader | Drag; Shift fine; double-click 0 dB; scroll 0.5 dB | |
| Volume value | Typed dB field | Click to type | |
| Pan and its value | Bar from centre | Drag; double-click centre | |
| Input (large) | Where the track records from. For a player's track it names the player's input and is read-only here (changed on the Stage) | | |
| Output (large) | Song master or a bus | Menu | |
| Automation mode (large, **New**) | Read / Off | Menu | |
| Meter | Two 3 px bars, same scale and colours as every meter, 1 px peak hold, latching clip light on top | Click the clip light to clear; Opt-click clears all | |
| The whole header | Click selects the track (and fills the inspector). Cmd-click adds to the selection (**New**). Drag up or down moves it; at the foot of an open folder, further right drops it inside | | Up / Down arrows move the selection (**New**) |

M and S always sit in the same two columns, whatever else the row holds. R is to their left, I to the left of R; a kind that has no R or I leaves the space empty.

### 4.3 Which kinds get which buttons

| Kind | I | R | M | S | Fader, pan | Effects | Lane shows |
|---|---|---|---|---|---|---|---|
| Wet audio | yes | yes | yes | yes | yes | yes | Waveform |
| Dry audio | yes | yes | yes | yes | yes | yes | Waveform. Muted to begin with, as today |
| MIDI | | yes | yes | yes | yes | (plays through the player's plugin) | Notes. Muted to begin with, as today |
| Output (one output pair of a drum plugin) | | yes | yes | yes | yes | yes | Waveform |
| Folder | | | yes | yes | | | One thin bar per track inside, in that track's colour, where it has clips |
| Band folder | | | yes | yes | | | Same, plus the **take chooser** in its header: previous, a menu of takes (choose, rename, delete), next |
| Bus | | | yes | yes | yes | yes | Hatched: it holds no clips. Its automation lane can open |
| Song master | | | yes | | yes | yes | Hatched |

### 4.4 Folders

Folders nest. Each level indents the name by 12 px; the colour stripe stays at the far left so colours still line up. A folder's M or S is dim when a track inside is muted or soloed.

### 4.5 Song master

Always the last track and always visible: it is pinned at the foot of the track list while the rest scrolls, as the Song mixer pins it at the right. If the song has no Song master yet (today it is optional), the pinned row is absent and "+ Track > Song master" adds it.

---

## 5. Clips and the pointer

### 5.1 What a clip looks like

- Body in a dark shade of the track's colour, waveform in the full colour, drawn from the real audio. Clip gain scales the drawn waveform.
- A 13 px header strip in the track's colour with the clip's name, and after it in lighter type the take ("take 2") when the clip has takes beneath it. At small track height the header strip is dropped and the body is all waveform.
- MIDI clips draw their notes; drum clips place them by drum.
- **Selected**: lighter body and a 1 px selection outline. **Muted**: grey. **Recording**: red, growing with the playhead.
- On a selected or hovered clip, at medium height or taller: a square **fade handle** at each top corner with the fade curve drawn over the waveform; the **clip gain handle** at the top centre showing the value ("−2.0 dB") with a thin line across the clip at that level; a **takes badge** at the bottom left with the number of takes.

### 5.2 Smart pointer zones (tool 1, the default; mockup c)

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
| 9 | Empty lane, upper half | | Draws a time range across the tracks it crosses (**New**) | Click: playhead goes there (**New**; today double-click, which still works) |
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
| Option | clicking M, S, R, I or a clip light | Apply to all |
| Option | clicking a take lane (**New**) | Listen to that take alone |
| Cmd | clicking a header (**New**) | Add the track to the selection |
| Cmd | clicking S | Solo only this one |
| Cmd | scroll or pinch | Zoom the timeline at the pointer |
| Cmd Option | scroll | Track height |
| Shift | scroll | Scroll sideways |
| A tool's number key | dragging | Use that tool for this drag only (**New**) |
| Escape | any drag | Cancel it. Otherwise: back to the smart pointer, then deselect |

### 5.4 Explicit tools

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

## 6. Take lanes and comping (mockup d)

Open with the take-lanes button on the header, the takes badge on a clip, Shift A, or Track > Show take lanes.

- The track's own lane shows **the comp**: what is heard. Each piece carries the number of the take it comes from, and a small cross mark where one take hands over to another (the automatic crossfade that exists today).
- Under it, one 26 px lane per take, newest at the top. The parts in use are bright; the rest is dim.
- Each take lane's header: "Take 3", its name in grey if it has one (double-click to name it), a **listen** button (hear this take alone, **New**), and **All** (use this take throughout).

| Gesture in a take lane | Result |
|---|---|
| Drag across | That stretch of this take becomes what is heard (the swipe is shown as a selection band while dragging) |
| Click a dim piece | Use that piece |
| Double-click | Use the whole take |
| Option-click | Listen to the take alone (**New**) |
| Select the take's header, Delete | Delete the take (asks first) |

"Flatten takes" (keep only what is heard) is in the Track menu, the track's right-click menu and the inspector's Take row. Hiding the lanes is the same button, Shift A, or Escape.

The band folder's whole-band takes are chosen in the folder's header (previous / menu / next), not as lanes: one take there switches every track at once.

---

## 7. Automation lanes (mockup d)

Open with the automation button on the header, key A, or Track > Show automation. One lane per parameter (volume, pan), 57 px high, under the track and its take lanes.

- Lane header: parameter menu (Volume / Pan), the value at the playhead (typed field), mode (Read / Off, **New**), and **+** to open the other parameter's lane as well.
- The lane: the curve in the track's colour over a dim ghost of the clip, a dashed 0 dB line, +6 and −∞ at its edge. Points are small squares; the selected one is filled, and its position and value are shown beside it while it is dragged.

| Gesture | Result |
|---|---|
| Click the curve or empty lane | Add a point (as today) |
| Drag a point | Move it; Shift fine; a tag shows position and value |
| Option-click or right-click a point | Delete it (as today) |
| Pencil tool, drag | Draw points along the grid (**New**) |
| Range tool, then drag the curve inside the range | Raise or lower that stretch, adding four points (**New**) |

When a track has automation its header fader moves with the curve, and the fader's value field shows a small "A" tint so that dragging it is understood as an offset. Today the thumb turns amber; amber is gone from the chrome, so it is drawn in the track's identity colour instead.

---

## 8. Menus (mockup g)

**+ Track menu**, 13 rows:
- "Record a player" with one tick row per player in the room (ticks make their tracks and arm them, as today).
- Audio track (Shift Cmd T) · MIDI track (Opt Cmd T) · Folder · Bus · Song master (greyed with "in this song" when one exists).
- A track for each drum output in use (n) (**Moved** from the track's right-click "Separate outputs"; single outputs are chosen in the inspector's Input section) · Import audio or MIDI... (Shift Cmd I, **New**).

**Track right-click**, 14 rows: Rename · Colour > · Arm · Mute · Solo · Monitor input · Show automation · Show take lanes · Flatten takes · Move up · Move down · Show in inspector · Delete track. Effects, output, sends and separate outputs are no longer in this menu: they are controls in the inspector.

**Clip right-click**, 10 rows: Split at (position) · Duplicate · Mute · Rename · Take > · Remove fades · Loop the selection · Zoom to the selection · Delete. Clip gain steps are gone: use the handle or type in the inspector.

**Empty-lane right-click**: Move the playhead here · Select all · Paste · Tool > · Snap · Zoom to fit.

Every row of every right-click menu is also in the menu bar (Track, Edit, Transport, View).

---

## 9. Inspector (key I, left; mockup a)

Shows the selected track, and under it the selected clip. With nothing selected: "Nothing selected. Click a track or a clip." With several selected, shared values are shown and edits apply to all.

| Section | Contents |
|---|---|
| **Name plate** | Colour stripe, name (double-click to rename), I R M S, one line of plain text giving the kind and its meaning ("Yash · dry · raw input, played through its own effects"), volume fader with typed value, pan with typed value |
| **Input** | Source (the interface input, or for a drum output track the plugin's output pair: this is where "Separate outputs > Out 3/4" now lives). Monitor: Off / When armed / On (**New**) |
| **Effects** | The track's chain as slots, top to bottom in signal order. Each slot: on/bypass light (click, or Opt-click the slot), name, drag grip. Double-click opens the plugin's window. Drag to reorder. Drag to another track's header to move, Opt-drag to copy (**New**). Select and Delete removes. Last row "+ Add effect" opens the list of installed effects by maker with "Built into macOS" first. A slot that failed to load shows its reason in place of the name. MIDI tracks show "Plays through Mason's plugin" and a button to open it |
| **Sends** | One row per send: the bus name with the level drawn as a bar; drag sideways or type for any level (replaces the fixed list of steps); click the name to turn the send off without losing its level. "+ Add send" lists the buses |
| **Output** | Song master or a bus |
| **Automation** | Mode (Read / Off), and Vol and Pan buttons that show or hide each lane |
| **Colour** | The palette of the current scheme, and "Auto" (follow the scheme's rule: by instrument or by player). Picking a swatch gives the track its own colour. The scheme itself is in Settings > Appearance |
| **Notes** | Free text kept with the track (**New**) |
| **Clip** | Name · Start and Length (bars.beats, typed) · Gain (typed dB) and Mute · Fade in and Fade out (typed ms) · Take (menu of this stretch's takes; the button beside it opens the take lanes) · Remove fades · Split at playhead |

Sections fold with their triangle; the folded state is remembered per song.

---

## 10. Browser (key B, right; mockup b)

Three tabs.

| Tab | Shows | Actions |
|---|---|---|
| **Effects** | Search field. Installed effect plugins grouped by maker, "Built into macOS" first; each row says AU or VST3 | Drag onto a track header, a lane or the inspector's Effects list to add it. Return adds to the selected track. While dragging, the target track gets the selection outline and the help line names it |
| **Song files** | Every recording in this song's folder, grouped by take, with the player's colour and the length | Drag onto a lane to place it (on empty space below the tracks: makes a track). Preview plays the selected file; "Preview on select" does it on every click |
| **Finder** | A file list starting at the folder last used | Drag audio or MIDI files in. Files dragged from the real Finder onto the lanes work the same |

All of the browser is **New** except the list of effects, which is today's "Add effect" menu.

---

## 11. Lower zone (frame only)

- Collapsed: a 5 px divider with a grip mark and a 22 px bar holding three small tabs, **Mixer** (X), **Editor** (E), **Effects** (D), and an expand arrow at the right.
- Open: the same bar on top; the current tab has the light top line; the context text and tools to the right of the tabs belong to the occupant. Drag the divider to resize; double-click it to collapse.
- Pressing the key of the occupant that is showing closes the zone; pressing another's key swaps occupant. One occupant at a time, which ends today's fight between the mixer pane and the piano roll.
- The toolbar's middle panel button opens the zone on whatever was shown last.

---

## 12. States

| State | What changes |
|---|---|
| **Stopped** | Play unlit. Meters empty, peak-hold lines and clip lights keep their last values until clicked |
| **Playing** | Play green. Playhead moves; the view follows if Follow is on |
| **Armed** | R red on those headers. Nothing else |
| **Count-in** | Record button and every armed R blink twice a second; the bars counter counts −1.1, −1.2...; the click sounds whatever the Click button says |
| **Recording** (mockup e) | Record filled red; counter digits red; playhead red; armed rows carry the red wash; a red clip grows on each with its waveform drawn as it arrives; the shell strip shows the red dot, "Take 4", the song, a clock and Stop |
| **Locked while recording** | Song tabs, +, reopen menu · tempo, signature, count-in · tools (the pointer still selects) · + Track · the band take chooser · arm and input-monitor buttons on tracks that are not recording · inputs · effects add / remove / reorder · undo and redo · Export. They are drawn disabled; pointing at one shows "Not while recording: press Space or Stop first" at the right of the help line |
| **Still live while recording** | Stop, Space, Click, Loop, Follow, zoom and scrolling, panel toggles, track heights, M, S, volume and pan (see open question 6) |
| **Punch on** | Punch button lit; punch bar bright red; red tint down the lanes; recording starts and stops at its ends |
| **Loop on** | Loop button lit; loop bar light; faint tint down the lanes |
| **Track selected** | Header one step lighter with the selection outline; its lane very slightly lighter; inspector shows it; its Song mixer strip is selected too |
| **Clip selected** | Lighter body, selection outline, handles shown |
| **Time range** | Translucent selection band across the tracks it covers |
| **Muted / muted by solo / soloed / solo-safe / clipped** | As direction section 7; muted tracks also draw their clips grey |
| **Player not in the room** | That player's R and I are disabled; MIDI tracks say "silent: its player is not in the room" in the kind line |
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
| D | Effects in the lower zone (proposed; open question 2) |
| ? | Hover-help line |
| **Tools and grid** | |
| 1 2 3 4 5 | Smart pointer, Range, Pencil, Split, Eraser (hold for one drag) |
| N | Snap on / off |
| Shift (held) | Ignore snap; fine on values |
| Escape | Cancel the drag; else back to the smart pointer; else deselect |
| **Tracks** | |
| Up / Down | Select the track above / below |
| M / S | Mute / solo the selected tracks |
| Opt S | Clear all solos |
| Shift R | Arm |
| Shift I | Monitor input |
| A | Show / hide automation |
| Shift A | Show / hide take lanes |
| Return (on a selected track with no clip selected: see open question 3) | Rename |
| Opt Up / Opt Down | Move the track up / down |
| Shift Cmd T / Opt Cmd T | New audio / MIDI track |
| Cmd Delete | Delete track |
| **Clips and editing** | |
| Cmd Z / Shift Cmd Z | Undo / redo |
| Opt Cmd Z | Undo history |
| Cmd X / C / V | Cut / copy / paste (**New**) |
| Cmd D | Duplicate |
| Cmd A | Select all |
| Delete | Delete the selection |
| Cmd T | Split at the playhead (a range: at both ends) |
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
| Shift Cmd I | Import audio or MIDI |
| Cmd E | Export |

Single letters act only when the Studio has the keyboard and no text field is open, as today.

Changed from today: M mutes the selected track, and clip mute moves to 0; the split tool moves from T to 4. Both are the direction's decisions.

---

## 14. Beginner and expert paths

### Beginner: the first take needs no knowledge of tracks (mockup f)

1. A new song opens with panels closed. The ruler, grid and transport are there; the middle says "Nothing recorded in this song yet" with three buttons: **Record the band** (R), **Import audio...**, **New track...**. Under them: who is in the room (with their colours) and what will happen: "Click on · 1 bar count-in · 120 bpm · stop with Space".
2. If nobody is in the room, the sentence becomes "There is no one in the room yet" and the first button becomes **Go to Stage**.
3. Press **Record the band** or R. The Record button blinks, the counter counts the bar in, then everything turns red and the tracks appear on their own, one per player, with waveforms growing.
4. Space stops. The take is "Take 1" inside the folder "Full band takes", which is left **open** this first time so the result is visible. The help line says: "Take 1 recorded. Space plays it back. R records another take."
5. Later takes: R again. The folder's take chooser (previous / next) switches between them. No lanes, no arming, no routing needed.

A beginner never has to open the inspector, browser or lower zone, pick a tool, or right-click. The smart pointer does move, trim, fade and gain by position, and the help line says which.

### Expert

- Everything on the keyboard (section 13), and every command in the menu bar with its key.
- Number keys for tools, held for a one-drag switch; Range tool with Delete, Cmd D, Cmd L, Z and Cmd T acting on the range.
- Typed values everywhere: counter, tempo, clip start, length, gain, fades, send levels, volume, pan, automation value.
- Inspector as a second strip: effects order by drag, bypass by Opt-click, sends with real levels.
- Modifier grammar is always written in the help line for the thing under the pointer, and the held modifier lights up.

---

## 15. Hover-help text

Format: **Name**. Description. Then actions. While dragging, the description is replaced by the live value.

| Under the pointer | Help line |
|---|---|
| Song tab | **Quiet 8856**. A song. Click open · Double-click rename · Drag reorder · Cross put away (it is kept) |
| + tab | **New song**. Starts an empty song at the band's tempo. Cmd N |
| Go to start | **Go to start**. Return |
| Stop | **Stop**. Space. Again: back to where play began |
| Play | **Play**. From the playhead. Space |
| Record | **Record**. Records the armed tracks after the count-in. R |
| Record, nothing armed | **Record**. Nothing is armed: press R on a track, or use Record the band |
| Bars counter | **Position**. Bars and beats. Drag change · Double-click type |
| Time counter | **Position**. Minutes and seconds. Double-click type |
| Tempo | **Tempo**. The song's tempo; the click and the Stage use it too. Drag change · Shift-drag 0.1 · Double-click type · Shift T tap |
| Signature | **Time signature**. Beats in a bar |
| Loop | **Loop**. Plays the light bar in the ruler round and round. L · Cmd L loop the selection |
| Punch | **Punch in/out**. Records only inside the red bar in the ruler. Shift P · Drag in the time ruler to draw the range |
| Click | **Click**. K |
| Count-in | **Count-in**. Bars of click before recording starts |
| Smart pointer | **Smart pointer**. Moves, trims, fades and sets gain depending on where you point at a clip. 1 |
| Range | **Range tool**. Drag to select a stretch of time. 2 · Hold 2 to use it once |
| Pencil | **Pencil**. Draws clips, notes and automation points. 3 |
| Split | **Split tool**. Click a clip to cut it. 4 · Cmd T splits at the playhead |
| Eraser | **Eraser**. Click or drag over things to delete them. 5 |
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
| Header | **Electric solo**. Yash's raw input. Click select · Drag move · Double-click the name rename · Drag the bottom edge height |
| Kind "wet" | **Wet**. The sound as it was heard when recorded, after the player's plugin |
| Kind "dry" | **Dry**. The raw input from the interface. Add effects to build a new sound from it. Muted to begin with, because the wet track already holds the sound |
| Kind "MIDI" | **MIDI**. The notes that were played. They play the player's plugin as it is set now, so the sound can still be changed |
| Kind "output 3/4" | **Output track**. One output pair of the drum plugin, recorded on its own |
| Kind "bus" | **Bus**. Other tracks play into it or send to it, to share a level or an effect |
| Song master | **Song master**. Everything in the song passes through it last, on its way to the Main mix |
| I | **Monitor input**. Hear what is coming in on this track. Shift I · Opt-click all |
| R | **Arm**. Record this track when Record is pressed. Shift R · Opt-click all |
| R, disabled | **Arm**. This track's player is not in the room: add them on the Stage |
| M | **Mute**. M · Opt-click all |
| S | **Solo**. Hear only soloed tracks. S · Cmd-click only this · Shift-click solo-safe · Opt S clear all |
| Take lanes button | **Take lanes**. 3 takes. Shows them under the track so you can choose the best parts. Shift A |
| Automation button | **Automation**. Shows the volume curve under the track. A |
| Volume | **Electric solo level**. −2.0 dB. Drag change · Shift-drag fine · Double-click 0 dB · Click the number type |
| Pan | **Electric solo pan**. R25. Drag change · Double-click centre |
| Meter / clip light | **Level**. Peak −6.1 dB. Click the red light to clear · Opt-click clear all |
| Folder triangle | **Folder**. Shows or hides the tracks inside |
| Band take chooser | **Band take**. Which take of the whole band is heard. Arrows previous / next · Menu choose, rename, delete |
| Clip body | **Clip · Solo**. Body. Drag move · Opt-drag copy · Shift-drag ignore snap · Double-click the name rename · 0 mute · Cmd T split at the playhead |
| Clip fade corner | **Clip · Solo**. Fade in, 350 ms. Drag change · Double-click remove |
| Clip gain handle | **Clip · Solo**. Gain −2.0 dB. Drag change · Shift-drag fine · Double-click 0 dB |
| Clip edge | **Clip · Solo**. Start. Drag trim · Shift-drag ignore snap |
| Takes badge | **Takes**. 3 takes of this stretch. Click show them |
| Empty lane, upper half | **Lane**. Drag select time · Click move the playhead |
| Empty lane, lower half | **Lane**. Drag select clips · Double-click move the playhead |
| Take lane | **Take 3 · best ending**. Drag across use this stretch · Click a piece use it · Double-click use the whole take · Opt-click listen to this take alone |
| Automation lane | **Volume of Vocals double**. Click add a point · Drag a point move · Opt-click a point delete · Shift-drag fine |
| Inspector effect slot | **NBandEQ**. Effect 2 of 3. Double-click open · Drag reorder · Opt-click bypass · Delete remove |
| Inspector send | **Send to Reverb**. −14.5 dB. Drag change · Click the number type · Click the name on / off |
| Browser effect | **NBandEQ**. Effect, built into macOS. Drag onto a track · Return add to Electric solo |
| Browser file | **Solo take 2**. 0:16, recorded today. Drag onto a lane · Space preview |
| Lower zone tab | **Song mixer**. Faders for this song's tracks. X |
| Anything locked | (name). Not while recording: press Space or Stop first |

Right end of the line: the last thing done ("Trimmed Solo"), then the save state ("All changes saved", "Not saved yet: recording gives it a folder"). Clicking the last-thing text opens the undo history.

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
| Status line: Mixer button (X) | Lower zone tab "Mixer"; toolbar panel button; X |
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
| Right-click: Delete this marker | Select the flag, Delete; Eraser |
| , and . previous / next marker | Same keys; arrows beside "Markers" |

### Track header

| Today | New home |
|---|---|
| Colour bar | 3 px stripe |
| Name; double-click to rename | Same |
| FX button (lit when the track has effects): opens the effects menu | Inspector > Effects; lower zone Effects (D); the Song mixer strip's Effects section |
| FX menu: Open | Double-click a slot |
| FX menu: Turn on / off | The slot's light; Opt-click the slot |
| FX menu: Move earlier / later | Drag the slot |
| FX menu: Remove | Select the slot, Delete; slot right-click |
| FX menu: Add effect > plugins by maker, "Built into macOS" | "+ Add effect" in the inspector (same list); browser Effects tab by drag |
| FX status ("Loading...", an error) | Shown in the slot |
| Takes icon: show take lanes | Take-lanes button with count; Shift A; clip badge |
| Automation icon: menu Volume / Pan | Automation button (A); the lane's parameter menu and +; inspector Vol / Pan |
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
| Right-click: Effects... | Inspector > Effects |
| Right-click: Output: main mix / bus | Inspector > Output; large header; Song mixer strip; Track > Output |
| Right-click: Sends > bus > Off or a fixed dB level | Inspector > Sends with a continuous level; Song mixer strip |
| Right-click: Separate outputs > Add a track for each output in use | + Track menu |
| Right-click: Separate outputs > Out n/m | Inspector > Input > Source on an output track; Track > Add tracks for player |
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
| Clip-gain read-out; drag it | Gain handle at the top centre; inspector field |
| Shift: ignore snap | Same |
| Rubber band to select; Shift adds | Lower half of an empty lane; Shift adds |
| Click a clip; Shift-click adds or removes | Same |
| Double-click an empty lane: playhead there | Same, plus single click in the upper half |
| Double-click a MIDI clip: piano roll | Same (opens the Editor tab of the lower zone) |
| Takes badge on a clip: takes menu | Badge opens the take lanes; clip right-click > Take; inspector > Take |
| Right-click: Split at (position) | Same; Cmd T; Split tool |
| Right-click: Duplicate | Same; Cmd D |
| Right-click: Mute / Unmute | Same; key 0; inspector tick |
| Right-click: Rename | Same; double-click the clip header; inspector |
| Right-click: Clip gain > Louder by 1 dB / Quieter by 1 dB / Back to 0 dB | Gain handle (drag, double-click for 0 dB); inspector field; Edit > Clip gain keeps the three commands |
| Right-click: Remove fades | Same; inspector button; double-click a fade handle; Edit menu |
| Right-click: Takes > Take n; Show the takes as lanes | Clip right-click > Take; Shift A |
| Right-click: Loop the selection | Same; Cmd L |
| Right-click: Zoom to the selection | Same; Z |
| Right-click: Delete / Delete n clips | Same; Delete key; Eraser |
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

Smaller than it looks; most is presentation of things the engine already does.

1. Inspector and browser panels (the data exists; the panels are new).
2. Input monitoring per track (I), with Off / When armed / On.
3. Tools: Range (time selection), Pencil in the arrange view, Eraser; holding a number key for one drag.
4. Auto grid.
5. Continuous send level (the engine already stores a dB value; only the menu limits it).
6. Drag effects between tracks; copy with Option.
7. Import audio or MIDI; drag files from the Finder and the browser.
8. Cut, copy and paste of clips.
9. Marker lane gestures (drag to move, click to go there).
10. Punch range handles; typed counter positions.
11. Solo-safe; Cmd-click exclusive solo; Opt-click all.
12. Multi-track selection.
13. Meter peak hold and latching clip light in headers.
14. Automation mode Read / Off; track notes; listen to one take alone.
15. A Stop button separate from Play.
16. Pinned Song master row.

---

## 18. Open questions for the owner

1. **Header width 268 px.** Today's is 256. The extra 12 px is what lets volume and pan both show a number at medium height. Acceptable, or should pan's number give way first?
2. **Key for the Effects tab of the lower zone.** The direction names X and E only. The lower-zone designer and I both used **D**. Confirm, or name another.
3. **Return.** The direction gives Return two jobs: "go to start" (global) and "rename" on a selected name. I kept Return = go to start always, and rename by double-click or the menu, because a drummer hitting Return to restart must never land in a text field. Agree?
4. **Song master pinned at the foot.** It is no longer a track you can drag elsewhere. And today a song can have no master at all: should every new song get one, so the pinned row is always there?
5. **Inspector on the left, browser on the right** (as the direction says). With both open at 1440 px the lanes are 682 px wide (mockup b). It works, but at the 1240 px minimum I suggest only one side panel opens at a time: opening one closes the other. Agree?
6. **What stays live while recording.** Today every header control locks. I propose volume, pan, mute and solo stay live (they change what is heard, not what is recorded), and only arm, input, effects, tools and song changes lock. Engineering to confirm it is safe.
7. **Armed is only a red R.** The direction says the red row wash appears only while recording. Today an armed row is washed red before recording starts. From behind a kit, is a small red R enough to see what is about to be recorded? An alternative is a red stripe in place of the identity stripe while armed.
8. **Click in the upper half of an empty lane moves the playhead** (today: double-click). It matches other DAWs but means a stray click moves the playhead. Keep, or stay with double-click only?
9. **Double-click on an audio clip.** I made it open the clip in the inspector. The lower-zone designer may want it to open an audio editor in the Editor tab instead; one of us should yield.
10. **Automation modes.** Only Read and Off are proposed. Touch, Latch and Write (recording fader moves while playing) are what "automation mode" means in other DAWs, and the lead's brief lists automation mode in the inspector. Worth building now, or later?
11. **Narrow window.** The mockup shows 1100 px as asked, but the direction keeps the minimum at 1240. At 1240 the tool group and song tabs still fit; only the zoom buttons go to the overflow. Is 1100 a real target?
12. **Dry tracks of the band take at small height.** In the mockup the dry and MIDI copies sit under their wet track at 24 px, muted and grey. Would you rather they were folded away by default (a triangle on the wet track), so a beginner sees one row per player?
13. **Tokens.** I needed nothing new in `tokens.css`. Clip shades are mixed from the identity colour and `--lr-bg-0`; the loop bar uses `--lr-lit`, the punch bar `--lr-rec` / `--lr-rec-dim`. The `st-` classes in `studio.html` (toolbar counter, ruler, lanes, clips, header reflow, take and automation lanes) are candidates to move into `tokens.css` once agreed.
