# Studio: the lower zone and the sheets

Spec for what sits under the Studio timeline (Song mixer, Editor, Effects) and for the Studio's sheets and dialogs. Mockups: `Design/mockups/studio-lower.html`, frames **a** to **j** (made by `studio-lower.gen.py` beside it; edit the script, not the HTML). The Studio's main window (toolbar, track headers, timeline, inspector, browser) is in `studio.html` and is not covered here.

Binding rules come from `02-direction.md`. Where this document adds something the direction does not have, it says so.

**Needs building** in the first draft's sections marks anything the app could not do then; the status table of revision 2 replaces it.

---

## Revision 2 (2026-12-13): what changed since the first draft

Pictures: `Design/previews/stage4/mixer-1440.png`, `mixer-1240.png`, `effects-1440.png`, `effects-1240.png` (the lower zone inside the whole window). Mockup: `Design/mockups/studio-lower.html`, frames a to j, made by `studio-lower.gen.py`; `studio.html` draws its lower zone with the same code.

**Where a section below disagrees with this one, this one wins.**

1. **Status marks.** Every control is now one of: **Built** (in the app today), **Backed** (the engine and song file hold it; only the screen is new), **Needs work: agent**, **Left out** (not drawn). The table below gives each.
2. **The tab is called Song mixer** (X), beside Editor (E) and Effects (D).
3. **Song mixer strips have M and S, no R and no I.** Arming is the track header's; players hear themselves through their own mixes, so the Studio has no input monitoring. Solo-safe is left out.
4. **A MIDI track has no strip.** It plays through its player's plugin at that player's level in the Main mix, so a fader or pan on it would back nothing (this answers the first draft's question 6).
5. **The strip is the one home of pan, the effects rows, sends and output** inside the Studio; the header keeps only the level, M and S (`05-studio.md` open question 1). Sends follow the fader: the engine sends after the track's level (answers question 7).
6. **The Effects tab is the effects panel built in stage 3e**, moved into the lower zone unchanged: header with the track and the open effect (light, name, menu), Bigger, Own window, close; every other effect folded to a 30 px column with its name on its side; the plugin's own view; Add effect. The first draft's device chain (preset menus, settings lists inside each device, delay read-out, All off, Copy chain to...) is left out.
7. **The editor keeps what is built**: snap and grid, Quantise with strength, drum names from the kit and All drums, plus typed note fields (backed). Pencil, eraser, scale, the hear switch, the lane chooser and the audio clip view are left out.
8. **Export shows only what is built**: the mix, a file for each track, whole song or loop range, where to save. File type, normalise, tail, name and the "will write" line are left out.
9. **Type is one step larger** throughout (12 px the smallest in the mockups).

### Revision 2b (2026-12-13): the beginner-advocate's review, applied

Strip scale signed ("+12 +6 0 −6 −12"); a dim "dB" / "peak" caption over the read-outs and the value without its unit, so "−12.0" fits; Output hidden by default; the plate's player line never cut, and shared instrument names plated "Vocals · Yash" / "Vocals · Mason"; the folder strip named "Full band takes"; fader help "How loud Yash's vocals play in the song. Yash's level on the Mixes tab changes it too."; the Song mixer tab's help "Song mixer. Levels of the recorded song. What the band hears live is on the Mixes tab." and the Mixes tab's faders "What Yash hears live. The recorded song's levels are in the Studio's Song mixer."; one set of zone heights (section 1); colours on the Appearance page (section 7). A doubled recording's strip pan reads "doubled" and is not used, as in the Mixes tab.

### Revision 2c (2026-12-13): the owner's answers

The owner answered the open questions of section 11 and of `05-studio.md` section 18; each is marked **Decided (owner, 2026-12-13)**. Here they change one thing: a wet recording now keeps the player's Main mix level and pan it was made at and stops following the Mixes tab (a dry one takes neither; the designer's reading of the owner's words, in `05-studio.md` revision 2c). So the fader's help no longer says "Yash's level on the Mixes tab changes it too." (section 2; `mixer-1440.png` and `mixer-1240.png` re-rendered). The fader is the track's own level, which starts at the recorded one and is then the Studio's: one value, nothing hidden on top (corrected in revision 2d, `05-studio.md`, after the architect's ruling in `docs/stage4-plan.md` section 1.1).

### Status of every control

| Area | Control | Status |
|---|---|---|
| Zone | Tabs Song mixer X, Editor E, Effects D; divider, resize, collapse | Built (mixer and piano roll panes and the effects panel exist; one zone holding them is studio-features' layout work) |
| Zone | Maximise (Shift X / E / D), height remembered per tab | Needs work: studio-features (view only) |
| Song mixer | Strip order: tracks, then buses and Song master pinned at the right | Built (pinning: view only, studio-features) |
| Song mixer | Source row (Wet, Dry, Bus, Song master, out 3/4) and number | Backed |
| Song mixer | Effects rows with on light, "+n more", "+" | Built (names listed today); a click on a row opens the Effects tab on it |
| Song mixer | Sends rows: drag and type any level, "+" | Backed (the song stores any value) |
| Song mixer | Output menu | Built |
| Song mixer | Pan ("doubled" on a doubled recording, not used) | Built; the doubled reading Needs work: studio-features, plugin-host |
| Song mixer | M, S | Built |
| Song mixer | R, I, solo-safe | Left out |
| Song mixer | Fader with scale, meter with scale, peak hold, clip light, typed value | Built (fader and meter); scales, peak hold and typed value Backed |
| Song mixer | Automation light | Built (the amber cap today) |
| Song mixer | Name plate: name and player | Built |
| Song mixer | Show Effects / Sends / Output | Needs work: studio-features (view only) |
| Song mixer | Folder strip (M, S, meter of the loudest inside) | Needs work: studio-features (folders exist; their strip does not) |
| Song mixer | Narrow strips | Left out of stage 4 (at 1240 the strips scroll; frame `mixer-1240`) |
| Song mixer | Strip for a MIDI track | Left out: none (see 4 above) |
| Song mixer | Drag an effect to another strip | Left out |
| Editor | Piano roll: notes, velocity stems, controller lanes, quantise, strength, snap, grid | Built |
| Editor | Drum grid: names from the kit, All drums, chokes | Built |
| Editor | Typed note fields (pitch, start, length, velocity) | Backed |
| Editor | Bar ruler in the editor | Needs work: studio-features (view only) |
| Editor | Pencil, eraser, scale highlight, hear switch, lane chooser, hits drawn as bars, pedal as a curve | Left out |
| Editor | Audio clip view | Left out (frame f kept for later) |
| Effects | Header: track, open effect's light, name and menu (Open, Turn on / off, Move earlier / later, Remove), Bigger / Smaller, Own window, close | Built (3e) |
| Effects | Folded effects (30 px columns), the plugin's own view, Add effect | Built (3e) |
| Effects | States: no track chosen, no effects, opening, could not be loaded (Load it again / Remove it), in its own window, MIDI ("Open it on the Stage"), locked while recording | Built (3e) |
| Effects | Presets, settings list inside a device, delay read-out, All off, Copy chain to..., drag to reorder | Left out |
| Effects | Effect picker: Add effect menu by maker, "Built into macOS" | Built; search and types: Left out (the browser's Effects tab searches, `05-studio.md` section 10) |
| Export | Mix (always), a file for each track, whole song or loop range, Save in, progress, Stop, done, Show in Finder, Export again | Built |
| Export | Stems without the mix, file type, bit depth, sample rate, normalise, tail, name, "will write" | Left out (studio-features, audio-engine) |
| Dialogs | Name, confirm | Built |
| Settings | Colour tracks by, scheme table (on the Appearance page) | Built |
| Settings | Preview of the song in the scheme | Left out |

---


## 1. The lower zone

A docked region under the timeline, between the inspector and the browser. One occupant at a time.

| Part | Size | What it is |
|---|---|---|
| Divider | 5 px | Drag up or down to resize. Double-click: back to the default height |
| Zone bar | 22 px | Tabs at the left, what is shown in the middle, view buttons at the right |
| Body | the rest | Mixer, Editor or Effects |

**Heights** (one set, the same in `05-studio.md` section 1). Default: the larger of 258 px and 40 % of the window (about 330 px at 900 px high, 280 px at 660). Minimum 258 px (below that the zone closes). Maximum: the whole Studio area under the toolbar ("maximised"). The height is remembered per tab, so the Song mixer can be tall and the Editor short.

**Tabs and keys.**

| Tab | Key | Opens also when you |
|---|---|---|
| Song mixer | X | (key or View menu only) |
| Editor | E | double-click a clip on the timeline |
| Effects | D | click an effect row on a strip, or Effects in a track's right-click menu or the inspector's links |

Pressing the key of the tab that is showing closes the zone. Pressing another tab's key switches. Shift with the key (Shift X, Shift E, Shift D) maximises or restores. Escape: first clears the selection inside the zone, then restores a maximised zone, then closes the zone. D for Effects is new; it is free in the direction's key map.

**Zone bar, left to right.**
1. Tabs: Song mixer, Editor, Effects, each with its key in dim text.
2. What is shown: a 3 px stripe in the track's colour, the track name, the clip name, a short count ("57 notes · bars 9 to 13"). In the Song mixer: "12 tracks, 2 buses".
3. Song mixer only: **Show** Effects / Sends / Output (three toggles, lit when shown). By default Effects is shown, Sends folded to its count, Output hidden (most tracks play into the Song master).
4. Maximise (lit while maximised), Close.

**Focus.** Clicking in the zone gives it the keyboard: its bar gets the 1 px selection-coloured top line the direction uses for a focused panel. Single-letter keys then act on the zone (Q quantises notes, Delete removes notes or an effect). Space, R, K and Return always stay with the transport.

**States of the zone.** Closed · open · maximised · empty (see each tab) · locked while recording or exporting (controls that cannot be used are disabled and the help line says "Not while recording: press Stop first").

**Replaces today:** the Song mixer pane and the piano roll were two separate panes that could both be open and squeeze the timeline to nothing [Audit #33]. Now they are tabs of one zone. The close cross on each pane becomes the zone's Close.

---

## 2. Song mixer tab (frames a, b, c)

The **Song mixer**: the playback levels of the song's tracks. It uses the shared channel strip from `tokens.css` unchanged.

### 2.1 Order of strips

Left to right: tracks in track order; a folder is a group (its own narrow strip, then the tracks inside it); then an empty gap; then, pinned at the right and never scrolling: the buses, then the Song master. Today the order is the same (tracks, buses, master) but nothing is pinned and folders are left out.

### 2.2 One strip, top to bottom

| # | Part | Size | Control and behaviour | Today |
|---|---|---|---|---|
| 1 | Source row | 18 px, 3 px colour stripe on top | Plain text: Wet, Dry, Bus, Folder, Song master; "out 3/4" for a track that records one output pair of a drum plugin. Track number at the right. Not a button | Kind is shown only for MIDI. Stripe exists |
| 2 | Effects | title 12 px + rows of 18 px | One row per effect: green light = on, dark light and dim name = off. Last row "+". If there are more effects than rows, the last row reads "+2 more". Click a row: the Effects tab opens on it | Effect names listed (three at most, "+n more"); a click anywhere opens one menu |
| 3 | Sends | title + rows of 18 px | One row per send: bus name, level, level bar. Last row "+". Tracks only; buses and the Song master have none | Text only ("send Reverb", "2 sends"); set from a menu |
| 4 | Output | 18 px | Hidden by default (Show Output). Small menu: Song master, or a bus. On a bus it is plain text "Song master"; on the Song master "Main mix" | Text "→ Main mix"; click for a menu |
| 5 | Pan | 10 px bar | Drag sideways; double-click centre | Slider, same gestures |
| 6 | Letter buttons | 17 px | M S on tracks, buses and folders; M on the Song master (its S is disabled). Revision 2: no R or I (arming is the header's) | M and S only |
| 7 | Fader, meter | the rest, at least 120 px | Fader scale at the left, signed ("+12 +6 0 −6 −12 −24 ..."), meter scale at the right, clip light above the meter, automation light above the fader | Fader without scale, meter without scale, peak hold or clip light |
| 8 | Read-outs | 12 px caption + 18 px | A dim caption "dB" and "peak" over the fader value (typed, no unit, so "−12.0" fits) and the held peak (red after a clip) | Fader value only, not typed |
| 9 | Name plate | 34 px, colour stripe on top | Name, and under it the player (or "Bus", "To Main mix"). Click selects the track; double-click renames | Name at the top |

Widths: 84 px (track and folder), 100 px (bus, Song master). The plate's player line is never cut: when the zone is short, Effects and then Sends close first. Where band-take tracks share an instrument name the plate names both, "Vocals · Yash" and "Vocals · Mason", on two lines when needed (revision 2b).

**Sections 2 to 5 collapse.** The Show buttons in the zone bar, or the small arrow in any section title, hide or show that section on every strip at once. A hidden section leaves a one-line title with a count ("Sends 1") so nothing is invisible. When the zone is too short for a 120 px fader, sections close automatically from the top (Effects first) and reopen when there is room.

**Narrow** (frame c; revision 2: left out of stage 4): 44 px. Colour stripe and number, M / S, fader, meter, value, name (two lines, cut if longer; the full name is in a tooltip and the help line). No effects, sends, output or pan; those are in the inspector for the selected track. The Song master stays full width.

**Maximised** (frame b): Shift X. Same strips, taller, every section open (six effect rows, three send rows). This is the "big console".

### 2.3 Every control

| Control | Click | Other gestures | Help-line text |
|---|---|---|---|
| Effect row | Select it (Effects tab follows if open) | Double-click: open the Effects tab on it. Option-click: on/off. Click the light: on/off. Drag up or down: reorder. Drag to another strip: move (Option: copy; **needs building**). Delete: remove | "**NBandEQ** Effect 1 on Snare. Click the light on / off · Double-click show in Effects · Drag reorder · ⌫ remove" |
| Effect "+" | Open the effect picker (section 4.4) | | "**Add effect** Choose a plugin to put on this track, after the ones already here." |
| Send row | | Drag sideways: level. Shift-drag: fine. Double-click: type. Click the name: choose another bus. Option-click: remove. Scroll: 0.5 dB | "**Send to Reverb** How much of Snare is also sent to the Reverb bus. Drag sideways change · ⇧ Drag fine · Double-click type a value · ⌥ Click remove" |
| Send "+" | Menu of buses, then "New bus..." | | "**Add send** Send a copy of this track to a bus, for a shared reverb or a group." |
| Output | Menu: Song master, each bus, "New bus..." | | "**Output** Where this track plays into: the Song master, or a bus." |
| Pan | | Drag, Shift-drag, double-click centre. The strip is pan's one home in the Studio | "**Pan** Left or right. Double-click centre." |
| M | Mute | Option-click: all | "**Mute** Silences this track in the song. M" |
| S | Solo | Cmd-click: only this one. Option-click: all | "**Solo** Hear only the soloed tracks. S · ⌘ Click only this" |
| Fader | | Drag, Shift-drag fine, double-click 0 dB, scroll 0.5 dB | "**Vocals · Yash level** How loud Yash's vocals play in the song." While dragging: the value |
| Fader value | Type; Return accepts, Escape cancels | | "**Level** Click to type a value in dB." |
| Automation light | Show this track's level automation on the timeline (same as A) | | "**Automated** The level follows a line drawn on the timeline. Moving the fader has no lasting effect while it does." |
| Clip light | Clear | Option-click: clear all | "**Clipped** This track went over 0 dB. Click to clear · ⌥ Click clear all" |
| Peak read-out | Clear the held peak | | "**Peak** The loudest moment since you last cleared it." |
| Name plate | Select the track | Double-click: rename. Right-click: the track menu | "**Lead vocals** Yash · wet (recorded as heard). Double-click rename" |
| Folder arrow | Open or close the group | Option-click: all folders | "**Full band takes** Five tracks, shown as one strip. The meter is the loudest track inside." |
| Section title | Collapse or open that section on all strips | | "**Effects** Show or hide the effect rows on every strip." |
| Empty area | Deselect | Right-click: New audio track, New MIDI track, New bus, New folder | |

### 2.4 States

Uses the direction's state rules without change: armed, count-in (R blinks), recording (red wash on the strip), muted (blue M, name and meter dim), muted by solo (dim blue M), soloed, folder with a soloed or muted child (dim S or M on the folder strip), selected (plate one step lighter with a selection outline; the same track is selected in the timeline, the inspector and the Effects tab), clipped.

Added here:
- **Automated** fader or pan: a small light above the fader, lit neutral. Today the fader cap turns amber.
- **Plugin problem** on an effect row: the row's light is red and the name is followed by the reason in the help line ("Loading...", "Plugin not found").
- **Empty mixer:** title "No tracks yet", sentence "Tracks appear here as channel strips once the song has some.", buttons Record take · New track.

### 2.5 Folder strips

A folder has no sound of its own, so its strip has no fader, pan, effects or output: only the arrow, M, S, a thin meter and the name. Closed, it stands for everything inside (frame c). The tracks of an open folder carry a 2 px line under their name plates so the group reads as one block. **Needs building:** folders in the mixer at all (today they are skipped), and the folder meter.

---

## 3. Editor tab (frames d, e, f)

Shows the selected clip. Which editor appears depends on the clip: notes (piano roll), a drummer's notes (drum grid), or audio.

**Shared layout.** A 26 px tool bar. Then a left column exactly as wide as the track headers, and to its right the time area. The time area uses the timeline's own zoom, scroll, grid, snap and playhead, as today: the notes sit directly under their clip. A 15 px bar ruler repeats the bar numbers because the timeline's ruler can be far above (**needs building**, small). Outside the clip's ends the grid is shaded: notes there are not played (as today).

**Empty state:** "Nothing to edit" · "Double-click a clip on the timeline to edit it here." (Today: one line of text.)

### 3.1 Piano roll (frame d)

Tool bar, left to right:

| Control | Does | Key | Today |
|---|---|---|---|
| Pointer / Pencil / Eraser | Pointer selects, moves, resizes. Pencil: click adds a note, drag sets its length. Eraser: click or drag removes | 1 / 3 / 5 | No tools. Cmd-click adds a note. Revision 2: **left out**; Cmd-click and double-click add notes |
| Snap, Grid | The timeline's snap and grid, shown again here | N | Exists (shared) |
| Quantise | Moves the selected notes (or all) onto the grid | Q | Exists |
| Strength | 100, 75, 50, 25% | | Exists |
| Scale, root, kind | Rows outside the scale are darker; root rows carry a line | | Revision 2: **left out** |
| Fold | Show only the rows that have notes | | Exists for drums only; **needs building** for other instruments |
| Hear | Play a note when you click a key or move a note | | Always on today; the switch **needs building** |
| Lanes | Which lanes show under the notes: Velocity, and one per controller in the clip | | Lanes exist; choosing them **needs building** |

Left column: clip name (type to rename), track, what it plays through, then for the selection: count, Pitch, Start, Length, Velocity as typed fields (**typed fields need building**; today these change by dragging only). Right of that, the keyboard: 14 px per key, C keys and the scale's root labelled. Click a key to hear it (exists).

Notes: the track's colour; brighter means played harder (exists). Selected notes have the selection-coloured outline (today a white edge).

| Gesture | Does |
|---|---|
| Click a note | Select. Shift-click adds or removes |
| Drag a note | Move in time and pitch; snaps. Shift: ignore snap. Option: copy |
| Drag a note's right edge | Length |
| Double-click an empty row | Add a note one grid step long |
| Drag in empty space | Selection band |
| Drag a velocity stem | How hard; several selected move together |
| Arrows | Nudge by one grid step, or one row. Shift Up/Down: an octave |
| Delete · Cmd A · Cmd D · Q | Delete · select all · duplicate · quantise |
| Scroll | Up and down through the keys. Sideways and zoom go to the timeline |
| Escape | Clear the selection; again: close |

All of these exist today except where the table above says otherwise.

Help-line examples: "**Note** A#3 · 10.1.1 · velocity 104. Drag move · Right edge length · ⌥ Drag copy · ⇧ Drag ignore snap". "**Velocity** How hard the note was played, 1 to 127. Drag the stem." "**Quantise** Moves the selected notes onto the grid, by the Strength beside it. Q".

### 3.2 Drum grid (frame e)

The same editor when the track's player is a drummer. Differences:

- **Rows are kit pieces by name** (16 px each), read from the drummer's Superior Drummer kit; General MIDI names when the kit cannot be read; "Note 39" when a note has no name. The note number is at the right of the name. The tool bar says where the names came from ("Names from Mason's kit"). Exists.
- **All drums**: off shows only the pieces this clip plays; on shows the whole kit. Exists (today's "Fold" button, default the same).
- **A hit is a bar, not a block.** Height and brightness both show how hard it was hit. **Needs building** (today hits are drawn as short blocks with brightness only).
- **Lanes:** Velocity (stems, exists) · Hi-hat pedal (the pedal controller drawn as a filled curve; today thin bars per message; the curve **needs building**) · Chokes (filled diamond where a cymbal was grabbed, hollow where it was let go; exists). Any other controller in the clip gets a lane as today.
- No scale controls. Up/Down move a hit to the next piece.
- Click a piece name to hear it.

Help line: "**Snare** Note 38. A hit: taller and brighter means harder. Click the name hear it". "**Hi-hat pedal** How far the pedal was pressed over time." "**Choke** Where a cymbal was grabbed. Drag to move · ⌫ delete".

### 3.3 Audio clip (frame f): **the view needs building**

Today an audio clip is edited only on the timeline. This view shows the same clip larger, with the same handles, plus typed fields. It adds no new kind of edit and never changes the recording.

| Part | What | Exists as data today |
|---|---|---|
| Left column | Clip name · File · Recorded (Wet or Dry, which take) · Start · Length · Offset (where in the file the clip begins) · Gain · Fade in · Fade out | All of it. Typing Start, Length, Offset, Gain and fades **needs building**; today gain moves in 1 dB steps from a menu or by the clip's handle, and fades by handles |
| Waveform | The clip in its track colour, on the bar grid | Yes (timeline) |
| Gain line and centre handle | Drag up or down: clip gain. Double-click: 0 dB | Yes |
| Corner handles | Fade in, fade out. Double-click: remove that fade | Yes |
| Tool bar | Pointer, Split tool · Snap, Grid · Mute clip (0) · Split at playhead (Cmd T) · Remove fades · Takes (choose which take is heard here) | Yes, all in menus or keys today |
| Reverse, Normalise | Drawn disabled, labelled "later" | **No. Future; not part of this redesign** |

Help line: "**Clip gain** +2.0 dB. Drag up or down · Double-click 0 dB". "**Fade in** 0.161 s. Drag the corner handle · Double-click remove".

---

## 4. Effects tab (frame g)

**Revision 2: the Effects tab is the effects panel built in stage 3e** (`Design/03-stage.md` T10, `Source/Studio/EffectsPanel.*`), moved into the lower zone. As built: a 32 px header with the track and, for the open effect, its light, name and menu (Open, Turn on / off, Move earlier, Move later, Remove), Bigger / Smaller, Own window and close; every other effect folded to a 30 px column with its number and name on its side and its light; the open effect's own view, as its maker draws it; Add effect. States as built: "No track chosen"; "No effects on Bass." with Add effect; "Opening ..."; could not be loaded, with Load it again and Remove it; in its own window, with Bring it to the front and Show it here; a MIDI track's plugin, "Open it on the Stage"; while recording, "Recording. Press Stop to change effects." Frame g draws it; sections 4.1 to 4.4 below are the first draft's device chain, **left out** of stage 4 and kept for later.

The selected track's effects, left to right in the order the sound passes through them. Audio tracks, buses and the Song master have effects. A MIDI track shows one fixed device: its player's instrument plugin, with "Open window" only.

### 4.1 Layout

| Part | Size | What |
|---|---|---|
| Track column | as wide as the track headers | The track (stripe, name, player and kind) · Source · count of effects · total delay · **All off** · **Copy chain to...** |
| In | 26 px | Where the sound enters |
| Devices | each as wide as it needs | One per effect, flush, 1 px lines between |
| Add | 118 px | **Add effect**; also the place to drop a plugin dragged from the browser |
| End | the rest | "then Fader −2.0 dB · to Song master" (the output menu again) |

If the chain is wider than the zone it scrolls sideways; the track column stays.

### 4.2 One device

| Part | Control | Today |
|---|---|---|
| Header, 22 px | Grip (drag to reorder) · on/off light · position and name · Open window · Remove | On/off, open, remove, move earlier / later exist in a menu. **Drag to reorder needs building** (the move itself exists) |
| Second row, 24 px | Preset menu · kind of plugin ("Apple · AU", "VST3") | **Presets need building.** Kind is known |
| Body | A compact list of the plugin's settings: each a row with name, value and a bar to drag; choices are small menus. Shows the first settings, then "14 of 82 settings · show all". Apple's EQ also draws its curve; a compressor shows how much it is reducing | **Needs building.** Today a plugin can only be opened in its own window |
| Foot, 18 px | On / Off / Loading... / Skipped · "Delay 1.3 ms" | Status text exists. **Showing the delay needs building** (the app already measures and makes up for it) |

Device states: on · off (dimmed, light dark) · folded to a 26 px column with the name turned on its side (double-click the header; **needs building**) · loading · not found ("The sound passes through unchanged. Its settings are kept." and a Remove button) · being dragged (a selection-coloured line shows where it will land) · locked while recording or exporting (today's message "Effects can't be changed while recording or exporting" goes to the help line).

Gestures: click the light on/off (Option-click: all devices) · drag the header to move · double-click the header fold · Delete removes the selected device (Undo brings it back) · drag a setting's bar to change, Shift fine, double-click type · right-click the header: Open window, Turn on / off, Move earlier, Move later, Remove (today's menu, kept).

Help line: "**NBandEQ** Effect 1 on Lead vocals. Click the light on / off · Drag the header move earlier or later · Double-click the header fold". "**Delay** The time this effect adds. Live Room shifts the track to make up for it." "**All off** Turns every effect on this track off, to compare. Click again to put them back." (**needs building**)

### 4.3 Empty state

"No effects on Lead vocals" · "The track plays as it was recorded." · button **Add effect**. (Today: a disabled menu line "None yet: the track plays as it was recorded".)

### 4.4 Effect picker

A popover from any "+" or **Add effect**. Search field (focused on open; typing filters every plugin), a **By type / By maker** switch, a list of types at the left with counts (All, Recent, EQ, Dynamics, Reverb, Delay, ...), and the plugins at the right, each with its maker and kind. Up/Down move, Return adds to the end of the chain, Option-Return adds and opens its window, Escape closes.

Today: a menu, "Add effect >" listing the player's plugins by name and maker, then "Built into macOS >". By maker reproduces that grouping. **Needs building:** search, grouping by type, Recent. Empty: "No effect plugins are installed" (as today).

---

## 5. Sends and output close-up (frame j)

**Send row** (18 px): bus name at the left, level in dB at the right, and the level drawn as a lighter bar ending in a bright edge. The bar follows the fader law, so half-way is −24 dB.

| State | Looks like |
|---|---|
| At rest | Bar, dim level number |
| Pointer over | Edge brightens |
| Dragging | Selection outline, exact value in bright text, value also in the help line |
| Typing | The row becomes a field |
| No room for another | No "+" row; add from the inspector or make the Sends section taller |

A new send starts at −12 dB. Removing: Option-click, or right-click > Remove send, or drag the level to the far left and release ("Off").

**Needs building:** dragging and typing any level. Today a send is Off or one of eight steps (0, −3, −6, −9, −12, −18, −24, −30 dB) chosen from a menu. The song file already stores any value. The tokens' send row is used as it is, plus the bright edge (a proposed small addition to `tokens.css`).

**Output selector:** a small menu with the Song master and every bus, a tick on the current one, then "New bus...". A track that plays into a bus shows the bus's name. Buses and the Song master show their fixed destination as plain text.

---

## 6. Export sheet and dialogs (frame h)

Sheets drop from under the Studio toolbar, 1 px line, no rounded card, no dimmed window. Return presses the light button, Escape cancels.

### 6.1 Export (Cmd E, File > Export..., Export in the toolbar)

| Row | Control | Today |
|---|---|---|
| Make | ☑ The stereo mix · ☑ A file for each track (stems) | Mix always; stems tick box. **Stems without the mix needs building** |
| Range | Whole song / Loop range, and "Bar 1.1 to 97.1 · 3:12 long". Loop range is disabled with no loop; its help text says "There is no loop range: drag in the ruler to set one" | Exists (called "Whole project") |
| File type | WAV · 24 bit · sample rate | **Needs building** |
| Level | ☐ Normalise to −1.0 dB | **Needs building** |
| Tail | Extra seconds at the end so reverb can ring out | **Needs building** |
| Name | The file name; stems add the track name | **Needs building** (today the engine names the files) |
| Save in | Path, shortened from the front so the end is always readable · Choose... | Exists (path was cut off) |
| Will write | "Quiet 8856.wav and 14 track files · about 1.5 GB" | **Needs building** |
| Buttons | Cancel · **Export** | Exists |

States: setting up · rendering (progress bar, percent, which track, **Stop**) · done ("Exported the mix and 14 tracks, each as its own file." · Show in Finder · Export again · **Done**) · could not start ("Stop recording first." or the device and folder message) · nothing to export ("There is nothing on the timeline to export yet", Export disabled). All five exist today.

### 6.2 Name dialog

One field, Cancel and a named button (Rename, Create, Save). Used for new song, rename song, save song as, name a take. If the name is refused the reason appears under the field with a red dot and the dialog stays open. Exists.

### 6.3 Confirm dialog

A question as the title, one or two sentences, Cancel and a button named for the action ("Delete folder"). Used for deleting a folder with its tracks, deleting a take, putting away a song. Exists. The sentence always says what is kept and whether Undo works.

---

## 7. Studio settings (frame i)

The gear beside "Tracks" and its "Studio settings" card are removed. The same choices are on the **Appearance** page of the one Settings window (Cmd ,), as the direction says (revision 2b; was a Studio page). Frame i keeps its first-draft title.

| Control | Does | Today |
|---|---|---|
| Colour tracks by: Instrument / Player / Each track's own | As now. One line under it explains the current choice (today's wording, kept) | Exists |
| Scheme table: Live Room, Bold, Pastel, Neon, Earth, Colour-blind safe | Click a row to choose. Columns are named Drums, Guitar, Bass, Keys, Vocals, Other when colouring by instrument, and Player 1 to 5, No player, 6 and 7 when by player. With "Each track's own" the table is dimmed and cannot be clicked | Exists; the last two colours were not shown |
| Preview | A few tracks of the open song in the chosen colours | **Needs building** |

Changes apply at once and are kept with the app's settings, as today. No Done button.

Each track's own colour (eight named colours, used only in the third mode) is chosen in Track > Colour and in the inspector instead of only on right-click.

---

## 8. Nothing lost: where every existing function goes

### Song mixer (`StudioMixer.cpp`)

| Today | New home |
|---|---|
| Open or close with X or the Mixer button | X; Song mixer tab of the lower zone; View > Song mixer |
| Close cross | Zone bar Close |
| Strips in order: tracks, buses, master | Same; buses and Song master pinned right; folders added as groups |
| Colour line and name at the top | Stripe on the source row and on the name plate; name on the plate |
| "FX" caption and up to three effect names, "+n more", dim when off, "AU" prefix dropped | Effects rows, same rules |
| Click the effects area: effects menu | Rows act directly; "+" opens the picker; the old menu is the device's right-click menu |
| "MIDI" caption on MIDI tracks | Source row "MIDI"; instrument plugin row |
| "→ Main mix" or bus name; click for output menu | Output selector |
| "no sends" / "send Reverb" / "2 sends"; click for sends menu | Send rows; closed section shows the count |
| Pan slider, double-click centre | Pan bar, same |
| Fader: drag, Shift fine, double-click 0 dB, more room near the top | Shared fader, same gestures; law changes to the shared one (+12 at the top instead of +6) |
| Fader cap amber when automated, follows the line while playing | Automation light; fader still follows |
| dB read-out under the fader | Typed fader value, plus held peak |
| Meter, green / yellow / red | Shared meter with scale, peak hold, clip light |
| M and S | Same (arming stays on the track header) |
| Mute dims the name and stripe | Shared muted state |
| Controls disabled while locked (recording) | Same; help line says why |
| Value spoken in the status line while dragging ("Volume −3.0 dB") | Help line while dragging |
| Empty text "Tracks appear here as channel strips once the song has some." | Empty state with buttons |
| Sideways scroll bar | Same, under the track strips only |

### Effects menu and routing menu (`TrackHeader.cpp`)

| Today | New home |
|---|---|
| "Effects on *track*" numbered list | Effects rows on the strip; devices in the Effects tab |
| Open... | Device header Open window; double-click a row |
| Turn on / Turn off | The light on the row or device |
| Move earlier / Move later | Drag; also in the device's right-click menu |
| Remove | Device header Remove; Delete key |
| Status after the name ("Loading...", an error, "(off)") | Device foot and row light |
| "None yet: the track plays as it was recorded" | Effects tab empty state |
| Add effect > plugins "name - maker" | Picker, By maker |
| Add effect > Built into macOS > | Picker; "Apple · AU" on each |
| "No effect plugins are installed" | Picker empty state |
| "Effects can't be changed while recording or exporting" | Help line; controls disabled |
| Output of *track*: Main mix (through the master) / each bus, ticked | Output selector (named "Song master") |
| Sends: per bus, Off or one of eight levels, ticked, level after the name | Send rows; "+" menu; any level |
| "Add a bus with the Track button to play into one or send to one" | "New bus..." at the end of both menus |
| Track menu: Rename, Colour, Effects..., Output, Sends, Separate outputs, Move up / down, Delete | Main window designer (Track menu and inspector). From the mixer: right-click a name plate shows the same menu |

### Piano roll (`PianoRoll.cpp`)

| Today | New home |
|---|---|
| Opens on double-click of a MIDI clip; shares the timeline's time axis | Editor tab; same |
| Strip: "Piano roll", track · clip, note count, where the names came from, "double-click to add a note" | Zone bar (track, clip, count); tool bar ("Names from"); the hint moves to the help line |
| Quantise (Q) | Tool bar and Edit > Quantise |
| Strength 100 / 75 / 50 / 25% | Menu beside Quantise |
| Fold / "All drums" | "All drums" in the drum grid |
| Close (Escape) | Zone Close; Escape |
| Keyboard, C labels, click a key to hear it | Same |
| Drum rows with names and note numbers; kit names, else General MIDI, else "Note n" | Drum grid, same |
| Alternate row shading; line under each C | Same |
| Bars and beats as in the timeline; shading outside the clip | Same |
| Notes brighter when harder; white edge when selected; ghost of the original while copying | Same; selection outline in the selection colour |
| Click, Shift-click, band select | Same |
| Drag to move, edge to resize, Option to copy, Shift to ignore snap | Same |
| Double-click empty space adds a note; Cmd-click-drag draws one | Double-click; Cmd-click kept |
| Velocity lane: drag a stem, several together; value in the status line | Same; value in the help line and the Velocity field |
| Choke lane: diamonds, drag, delete | Chokes lane |
| Controller lanes (hi-hat pedal is CC 4): bars, drag, delete | Lanes; pedal drawn as a curve |
| Delete, Cmd A, Cmd D, Q, arrows, Shift-arrows octave | Same keys |
| Escape: clear selection, then close | Same |
| Vertical scroll; sideways scroll and zoom passed to the timeline | Same |
| Locked while recording: look, do not change | Same |
| Playhead line | Same |
| Developer paint timings and layout description | Unchanged; not user-facing |

### Sheets (`StudioSheets.cpp`)

| Today | New home |
|---|---|
| Export: Whole project / Loop range, range text | Range row |
| "Also a separate file for each track (stems)" | Make row |
| Save in, Choose..., default folder Exports beside the song | Save in row, same default |
| Progress "Rendering n%", Stop | Rendering state |
| Result text, Show in Finder, Export again, Done | Done state |
| Failure messages | Could-not-start state |
| Name card: title, explanation, field, error under it | Name dialog (the explanation becomes help text) |
| Confirm card | Confirm dialog |
| Studio settings: Colour tracks by, hint line, six schemes with swatches, hover highlight, Done | Settings > Studio; no Done |

---

## 9. Beginner path and expert path

**A beginner** never needs the lower zone to record and listen back. When they want "the vocals louder" they press X, see every track with a name, a colour and one fader, and drag. The default mixer has Sends closed. The help line names whatever the pointer is on. Empty states say what to do next. Effects are added from Add effect (the list by maker, "Built into macOS" first) or by dragging from the browser's Effects tab, which can be searched; a missing plugin says so in a sentence.

**An expert** gets the things they look for at once: signal order top to bottom, scaled faders and meters with peak hold and clip lights, typed values, sends as controls, routing on the strip, pinned buses and master, Option-click for all, Cmd-click exclusive solo, a full-height console on Shift X, a device chain with reorder by drag, and single keys X, E, D to move between them.

Nothing is hidden behind a mode. The difference is only what is open.

---

## 10. Needs building (summary)

Revision 2: the full list is the status table at the top. In short, for studio-features: the lower zone as one tabbed region; Song mixer strips with scales, peak hold, typed values, M and S only, pinned buses and master, collapsing sections, folder strips; send levels by drag and typing; the effects panel moved into the zone; the editor's bar ruler and typed note fields. Everything else of the first draft (input monitoring, narrow strips, audio clip view, scale, pencil and eraser, device chain with presets and settings lists, effect delay, export formats) is left out of stage 4.

---

## 11. Open questions for the owner

Revision 2c: all answered. Each keeps its recommendation and the owner's answer. Settled before revision 2: D for Effects (built in 3e); a MIDI track has no strip (it plays through its player's plugin); sends follow the fader (the engine sends after the track's level); the Song master question moved to `05-studio.md` open question 3; Narrow strips, plugin settings inside a device and export formats are left out of stage 4.

1. **Name at the bottom of the strip.** The shared strip puts the name plate at the bottom, by the fader, with a thin colour row at the top. **Recommended:** keep, as Pro Tools and Logic do. **Decided (owner, 2026-12-13):** keep.
2. **Settings: a Studio page or Appearance?** **Recommended:** Appearance, as the direction says; one fewer page, and colours are appearance. Section 7 is written that way. **Decided (owner, 2026-12-13):** Appearance.
3. **Fader top +12 dB** (today +6 in the Song mixer). **Recommended:** +12, the shared strip's, as Logic; the scale makes 0 dB plain. **Decided (owner, 2026-12-13):** +12 dB.
4. **Folder strips.** A folder's strip has M, S and a meter of the loudest track inside, no fader. **Recommended:** keep it without a fader in stage 4; a folder fader that moves its tracks together is new function for later. **Decided (owner, 2026-12-13):** no folder fader in stage 4.
5. **Hi-hat pedal lane.** Which way up is "open" for your pedal, and does it send a steady stream? (`Tests/hat_record.py` still to be run.) **Recommended:** draw it as today until that test is run. **Decided (owner, 2026-12-13):** as today until `Tests/hat_record.py` is run; the pedal's direction is still to be found by that test.
6. **Default height on small windows.** **Recommended, and written in section 1:** the larger of 258 px and 40 % of the window (about 280 px at 660, as in `mixer-1240.png`). **Decided (owner, 2026-12-13):** as recommended.
7. **Song mixer and the Mixes tab.** Both are mixers. **Recommended:** keep the names exactly "Song mixer" (the recorded song's playback) and "Mixes" (who hears what live), and the inspector's reading of the player's Main mix level links to the Mixes tab, so the two never look like one thing. **Decided (owner, 2026-12-13):** keep the names. The link is gone with `05-studio.md` open question 5: a wet recording now keeps the level it was made at, so the inspector reads "Recorded at Yash's Main mix level, −3.0 dB" with no Mixes › link, and the Song mixer and the Mixes tab no longer act on each other.
