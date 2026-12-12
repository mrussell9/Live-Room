# Live Room design direction

Binding for every designer on the redesign. The tokens and component classes are in `Design/mockups/tokens.css`; the shell and component sheet are in `Design/mockups/shell.html`. Use the token names, never raw values. If something you need is missing, ask for a token; do not invent one.

References in brackets: **[DAW]** = `research/daw-conventions.md`, **[Live]** = `research/live-and-monitor-software.md`, **[Audit]** = `research/current-ui-audit.md` (with section or problem number). The research could not verify pixel sizes or most button colours in other products [DAW, "How to read"]; our sizes are therefore our own decisions informed by estimates, not copies.

Items marked **Open** need the project lead or engineering to confirm.

---

## 1. Structure

### 1.1 Window

```
macOS menu bar      Live Room  File  Edit  View  Track  Transport  Window  Help
+--------------------------------------------------------------------------------+
| shell strip, 36 px: only global things                                         |
+--------------------------------------------------------------------------------+
| tab toolbar, 32 px: belongs to the current tab                                 |
+----------+---------------------------------------------------+-----------------+
| left     | the tab's main view (never hides)                 | right           |
| panel    +---------------------------------------------------+ panel           |
|          | lower zone (one occupant at a time)               |                 |
+----------+---------------------------------------------------+-----------------+
| hover-help line, 22 px (can be hidden)              messages · save state      |
+--------------------------------------------------------------------------------+
```

Fixed chrome is 36 + 32 + 22 = 90 px (68 with the help line hidden), against 194 px in today's Studio [Audit #36]. Default window 1440 x 900; minimum 1240 x 660 stays.

The shell strip doubles as the window title bar (traffic lights at its left end), as Logic and Ableton do, to save 28 px. **Open:** engineering to confirm JUCE can do this natively; the fallback is a standard title bar above an unchanged strip.

Why: seven of eight DAWs use this skeleton, with panels toggled by one key and a single lower zone with several occupants [DAW 1]. Panels are flush and resized at the divider [DAW 1, takeaway 4].

### 1.2 Menu bar

A real macOS menu bar. Every command in the app appears in it with its shortcut; this is the reference list of shortcuts [Audit #9, #18]. Menu items whose meaning depends on the tab keep one name and are disabled where they do not apply.

| Menu | Items (shortcut) |
|---|---|
| **Live Room** | About · Settings... (Cmd ,) · Hide (Cmd H) · Quit (Cmd Q) |
| **File** | New song (Cmd N) · Open song... (Cmd O) · Open recent > · Put song away (Cmd W) · Rename song... · Import audio or MIDI... (Shift Cmd I) · Export... (Cmd E) · Show song files in Finder · Add player... (Shift Cmd N) · Saved players > |
| **Edit** | Undo *action* (Cmd Z) · Redo (Shift Cmd Z) · Undo history... (Opt Cmd Z) · Cut / Copy / Paste (Cmd X / C / V) · Duplicate (Cmd D) · Delete (Del) · Select all (Cmd A) · Split at playhead (Cmd T) · Mute clip (0) · Clip gain > · Remove fades · Quantise (Q) · Tool > Smart pointer (1), Range (2), Pencil (3), Split (4), Eraser (5) · Snap (N) · Grid > |
| **View** | Stage (Cmd 1) · Mixes (Cmd 2) · Studio (Cmd 3) · Inspector (I) · Browser (B) · Mixer in lower zone (X) · Editor in lower zone (E) · Hover help (?) · Zoom in / out (Cmd = / Cmd -) · Zoom to selection (Z) · Zoom to fit (Shift Z) · Taller / shorter tracks (Opt Cmd = / -) · Follow playhead (F) · Enter full screen (Ctrl Cmd F) |
| **Track** | New audio track (Shift Cmd T) · New MIDI track (Opt Cmd T) · New bus · New folder · Add tracks for player > · Arm (Shift R) · Mute (M) · Solo (S) · Monitor input (Shift I) · Clear all solos (Opt S) · Colour > · Output > · Show automation (A) · Show take lanes (Shift A) · Flatten takes · Rename... (Return on a selected name) · Delete track (Cmd Del) |
| **Transport** | Play / Stop (Space) · Record take (R) · Stop recording (Space) · Go to start (Return) · Previous / next marker (, / .) · Add marker (Shift M) · Loop (L) · Loop selection (Cmd L) · Punch in/out (Shift P) · Click (K) · Count-in > · Tap tempo (Shift T) · Previous / next scene (Page Up / Page Down) · Update scene (Cmd S) · Save as new scene (Shift Cmd S) · All sound off (Cmd .) |
| **Window** | Minimise (Cmd M) · Zoom · Plugin windows > · Room and phones (Shift Cmd P) · MIDI monitor · Hi-hat pedal · Drum notes · Messages (Shift Cmd M) |
| **Help** | Search · Keyboard shortcuts (Cmd /) · Show hover help (?) · Set up the room (first-run guide) · Live Room manual |

### 1.3 Shell strip (global only)

Left to right. Nothing else may be added to it.

1. Traffic lights, then the logo mark (keeps its colour; no wordmark).
2. **Tabs:** Stage, Mixes, Studio.
3. Flexible space.
4. **Recording state.** Idle: nothing but a dim dot. Recording: red dot, "Take 4", song name, running clock, and a **Stop** button that works from any tab. Count-in: the dot blinks.
5. **Engine status,** one clickable read-out with a judged light: green OK, orange warning, red problem. Text: device · sample rate · round-trip latency. Click opens the engine popover (device, sample rate, buffer, latency, CPU, dropouts, disk space, and one button for the fix). Judgement rules: problem = no device, device lost, sample-rate mismatch, dropouts in the last 10 s; warning = built-in speakers or microphone selected, latency above 12 ms, CPU above 70%, disk under 30 minutes. **Open:** thresholds to be agreed with engineering.
6. **Phones:** icon and count ("3"); click opens Room and phones (QR code, who is connected to which player).
7. **Output master:** horizontal stereo meter with a dB scale and peak hold, latching clip light, limiter light ("Lim", orange while the limiter is reducing), a short horizontal fader and a typed dB field.
8. **Settings** (one gear, one window with sections: Audio, MIDI, Recording, Phones, Plugins, Appearance, Shortcuts).

Messages are not in the strip. They appear at the right end of the hover-help line and open a history list (Window > Messages). This replaces the four places messages appear today [Audit #45].

Why: the audit's section 5 reached the same split; instrument plugins keep a fixed global strip for level and health and nothing else [Live 3].

### 1.4 Tab toolbars

| Tab | Toolbar holds |
|---|---|
| **Stage** | Add player · scenes: previous, the scene selector (opens the setlist, where scenes are updated and saved), Next (names the next scene) · band click on/off, tempo (the song's), time signature, tap · **Record take** (large, with the target song beside it) |
| **Mixes** | Mix selector (Main mix, then each player) · More me and Copy mix from (player mixes) · the chosen mix's output (Output / Hears through) · Hears the click (player mixes) · Record take |
| **Studio** | Song tabs · the only timeline transport (start, stop, play, record, loop, punch, click, count-in) · counter (bars and time) · tempo and signature · tools · snap and grid · panel toggles · Export |

---

## 2. One of each concept

**One home per setting.** (Approved by the owner, 2026-12-07.) Every setting, meaning every value a person can change, has exactly one control on the desktop that shows and changes it. The tabs divide them:
- **Stage**: who is in the band and what they play: players, instruments, live / standby, mute, input, plugin and its window, amp shown, where they stand, add, remove, save player, scenes, and the band's tempo, click and Record take.
- **Mixes**: who hears what, one mix at a time: the mix chosen, each channel's level in it, the mix's level, its output (Hears through), whether its player hears the click, More me, Copy mix from, and the song's playback level in each player's mix.
- **Studio**: the recordings and the Song mixer.
- **Shell strip**: only the global things (section 1.3), including the Output master.

**One exception (the owner, 2026-12-10):** an instrument's level in the Main mix, whose home is the Mixes tab, may also be changed in the header of its player's screen on the Stage (`Design/03-stage.md` S3). It is the same value.

What the rule allows, so it is applied the same way everywhere:
- A **command** (an action, not a value) has one button where it belongs, plus its menu-bar item and key; a right-click menu may repeat commands, never settings.
- A **status** may be shown wherever it helps (a meter, "muted for everyone", "standby"), but only as a reading, never as a second control.
- A **warning** is a link to the one home that fixes it ("No input chosen" opens the Input menu in Player settings; "No headphones chosen" opens Hears through on the Mixes tab), never a control of its own.
- A **creation sheet** may ask for a new thing's first values (the Add player sheet asks where the player hears); afterwards the value has its one home.
- The **phone** is each player's own remote, a separate surface; it follows the same words.

**Record.** One engine, one word: *Record take*. On the Stage it arms every live player and records into the current song. In the Studio it records the armed tracks. Either way the result is a new take in the song, the shell shows the recording state, and Stop is in the shell. "Also write a WAV file per player for each take" is a tick box in Settings > Recording; it is not a button. Removes [Audit #1].

**Tempo.** The song's tempo is the only tempo. The Stage shows and edits the same value; the band click runs at it. A scene linked to a song takes that song's tempo. Removes [Audit #2].

**Space.** Plays and stops the current song on every tab (so the band can listen back from the Stage [Live 6]). The band click is K on every tab. While recording, Space stops the recording. **Open:** this changes Space on Stage and Mixes from "start the click" to "play the song"; confirm.

**Channel strip.** One component (section 6.1): vertical in the Mixes tab (one level in one mix, its width automatic) and the Studio's Song mixer (full and narrow), compact (one row) on the Stage markers and in track headers. Same colours, same meter, same gestures; each place shows only the controls whose home it is.

**Master.** The *Output master* in the shell is the only thing called master outside a song. The Studio's last track is the *Song master*. The Main mix's overall level is the Output master today (one engine value), so it has no second fader on the Mixes tab. Intended order: channels > Main mix > Output master and limiter > interface; a song plays through its Song master into the Main mix. **Open:** engineering to confirm this matches the engine, and whether the Output master also governs player mixes.

**Mixer.** Two surfaces, same component, named for their signal: the *Mixes* tab (live sound: the Main mix and each player's mix) and the *Song mixer* (playback of the song) [Audit #11]. The tab is "Mixes", not "Mixer", because what it holds is several mixes, one per listener; "Song mixer" stays the one thing called a mixer.

**Settings.** One gear, one window. Studio track colours move to Settings > Appearance.

---

## 3. Visual language

### 3.1 Colour tokens

Surfaces are neutral: red, green and blue are equal, so there is no tint. Neutral chrome is the first shared trait of every DAW reviewed, and the blue-grey palette is the first "generic" trait in the audit [DAW 6.1; Audit 3.1].

| Token | Hex | Use |
|---|---|---|
| `--lr-bg-0` | `#121212` | Wells: meter and fader slots, fields, timeline lanes |
| `--lr-bg-1` | `#1a1a1a` | Content background |
| `--lr-bg-2` | `#222222` | Panels, strips, track headers |
| `--lr-bg-3` | `#2a2a2a` | Bars, panel headers, name plates, menus |
| `--lr-bg-4` | `#353535` | Resting controls |
| `--lr-bg-5` | `#424242` | Hover, pressed, selected strip plate |
| `--lr-line` | `#0c0c0c` | 1 px between panels and strips |
| `--lr-line-soft` | `#303030` | 1 px inside a panel |
| `--lr-line-ctl` | `#171717` | Control outline |
| `--lr-tick` | `#5a5a5a` | Scale ticks, bar lines |
| `--lr-text-1` | `#e8e8e8` | Names, values |
| `--lr-text-2` | `#b4b4b4` | Labels, unlit letters |
| `--lr-text-3` | `#8c8c8c` | Units, scale numbers (4.6:1 on bg-2, the minimum allowed) |
| `--lr-text-off` | `#5c5c5c` | Disabled |
| `--lr-text-on-lit` | `#141414` | Text on a lit button |
| `--lr-lit` / `--lr-lit-hover` | `#d2d2d2` / `#e4e4e4` | Neutral lit toggle, current tab line, default button |

State colours. "Lit" is on, "dim" is implied or half-lit, "unlit" is always `bg-4` with a `text-2` letter, "disabled" is `bg-3` with `text-off`.

| Meaning | Lit | Dim | Where |
|---|---|---|---|
| Record, armed, clip | `--lr-rec` `#e5352b` | `--lr-rec-dim` `#5e211d` | R button, record button, clip lights, recording clip, row wash `--lr-rec-wash` |
| Solo | `--lr-solo` `#f0c52e` | `--lr-solo-dim` `#5f4f17` | S button |
| Mute | `--lr-mute` `#3f7fe8` | `--lr-mute-dim` `#1e3a66` | M button |
| Input monitor, playing, signal present | `--lr-mon` `#3fbf5f` | `--lr-mon-dim` `#1f4a2b` | I button, play button while running, insert-on light |
| Status OK / warning / problem | `--lr-ok` `#3fbf5f` / `--lr-warn` `#e8862e` / `--lr-bad` `#e5352b` | | Engine light, phone link, limiter light (warn), messages |
| Meter | `--lr-meter-lo` `#36b556` to -12 dB, `--lr-meter-mid` `#e2cf38` -12 to -3 dB, `--lr-meter-hi` `#e8572e` -3 to 0 dB; peak line `--lr-meter-peak` `#f2f2f2` | | All meters |
| Selection and focus | `--lr-sel` `#62c8e8`; band `--lr-sel-fill` (16%); row `--lr-sel-row` `#2f3b40` | | Outlines, time selection, highlighted menu row |

Rules:
- Red, yellow, blue and green never appear in chrome for any other purpose, on the desktop or the phone. Record-arm red and solo yellow are the two colours the DAWs agree on; mute varies between products, so blue is a free and valid choice [DAW 3].
- `--lr-warn` orange exists only as a status judgement (and the limiter light, which is a caution). It is not an accent and never fills a button.
- Selection is drawn only as a 1 px outline, a translucent band or a row highlight. It never fills a button. Mute is only ever a filled square with an M. That shape difference is what keeps the two blues apart.
- Toggles with no musical meaning (snap, loop, follow, current tool) light with neutral `--lr-lit`. A dialog's default button is also `--lr-lit`. There is no brand accent; amber is removed from the chrome and the logo mark alone keeps its colour [Audit 2.6, 3.2].
- **Identity colours** (`--lr-id-drums`, `-guitar`, `-bass`, `-keys`, `-vocals`, `-other`, set per object as `--lr-id`) come from the user's existing colour scheme. They appear only as: a 3 px stripe on track headers, strip name plates and compact strips; clip fills; the player marker on the Stage; the player's name bar on the phone. The same object has the same colour everywhere [DAW 3 "Track colour"; Live synthesis d].

### 3.2 Type

Inter, embedded in the app; stack `Inter, -apple-system, "Helvetica Neue", sans-serif`. Tabular numerals on for all text (`font-variant-numeric: tabular-nums`), so levels, times and tempo never jiggle [DAW 6.7].

| Token | Size | Weight | Use |
|---|---|---|---|
| `--lr-fs-scale` | 10.5 px | 400 | Scale numbers on meters and faders, nothing else |
| `--lr-fs-s` | 12 px | 400 / 500 / 600 | Labels, buttons, slots, help line, panel titles (600) |
| `--lr-fs-m` | 13 px | 400 | Default: fields, values, menus |
| `--lr-fs-l` | 14 px | 500 / 600 | Names: player, track, song, tabs |
| `--lr-fs-plate` | 14 px | 600 | A Mixes strip's channel name (`04-mixer-and-phone.md` 1.4) |
| `--lr-fs-counter` | 21 px | 500 | The Studio counter only |

**Type step (owner's review, 2026-12-08: "most fonts everywhere could be slightly bigger").** Every size above is one point larger than the scale of 2026-12-07 (10 / 11 / 12 / 13 / 20); the scale numbers half a point, as they stand in narrow gutters. In the app this is one constant, `ui::typeStep`, added inside `ui::font` and `ui::numbers`, so every size in the code moves together and nothing is set by hand. Widths that hold words (captions, Add player, the shell's Output label) are measured from their words. Checked at the smallest window, 1240 x 760, on the Stage, Mixes and Studio tabs.

Sentence case everywhere ("Add player", "Song mixer"). No letter-spaced capitals; no all-caps except the single letters R M S I and the unit "dB" [Audit 3.4].

**One exception (the owner's direction, 2026-12-12):** the labels of Neural Amp Modeler's page, both the strip's (INPUT LEVEL, GATE, OUTPUT LEVEL) and the knob names on its gear (GAIN, BASS, DRIVE...), are in capitals, as an amp's panel is printed (`07-built-in-amp.md` A3). Nowhere else: the help line, VoiceOver, menus, the sidebar and the phones say the same names in sentence case ("Input level", "Gain").

### 3.3 Space and size

Spacing: `--lr-s1` 2, `--lr-s2` 4, `--lr-s3` 6, `--lr-s4` 8, `--lr-s5` 12, `--lr-s6` 16 px. Inside panels use 2 to 8; 12 and 16 only inside windows and empty states.

| Token | Value | Use |
|---|---|---|
| `--lr-h-s` | 18 px | Letter buttons, insert and send slots, small fields |
| `--lr-h` | 22 px | Default control, panel header, menu row |
| `--lr-h-l` | 26 px | Transport buttons, Record take |
| `--lr-shell-h` / `--lr-toolbar-h` / `--lr-help-h` | 36 / 32 / 22 px | Bars |
| `--lr-strip-w` / `-narrow` / `--lr-strip-row-h` | 84 / 44 / 26 px | Strips |
| `--lr-r` / `--lr-r-l` | 2 / 3 px | Controls / menus, popovers, windows. Panels: 0 |

Flush panels, 1 px `--lr-line` between them, no gaps, no shadows between panels. Only things that float over the window (menus, popovers, separate windows) have a shadow [DAW 6.5; Audit 3.3, 3.11]. No permanent explanatory sentences: explanation lives in the hover-help line and in empty states [Audit 3.5].

Icons: one set, 14 px on a 16 px grid, filled single-colour shapes using `currentColor`, standard audio symbols only. Letters are preferred to icons where a letter is conventional [DAW 6.8].

---

## 4. Real instruments

**Meter.** Vertical, stereo as two 5 px bars 1 px apart. Scale is linear in dB from -60 to 0: position = 1 + dB / 60. Printed marks 0, 6, 12, 18, 24, 36, 48, 60. Signs are omitted on both scales, as on a hardware console (the fader scale reads 12, 6, 0, 6, 12, 24...; 0 is bold); typed values and read-outs always carry the sign. Colour changes at -12 and -3. A 1 px peak-hold line holds for 3 s. A clip light above the bars latches until clicked; Option-click clears all [DAW 4, Pro Tools]. A numeric peak read-out sits beside the fader value. Ballistics: instant rise, about 20 dB per second fall (**Open:** the research found no published figures). Optional average overlay `--lr-meter-rms`. Thin (3 px) meters in track headers and on the Stage use the same law and the same clip latch, without printed numbers.

**Fader.** Keeps the current law, which is good [Audit 6]: +12 at the top, 6 dB per twelfth of travel down to -12, then 12 dB per sixth, minus infinity at the bottom. 0 dB carries a bold tick. The fader scale is at the fader's left and the meter scale at the meter's right, so the two scales are never confused [Audit #30]. No coloured fill under the cap.

**Gestures, identical on every fader, knob and numeric field:**
- Drag: change. Shift-drag: fine (one tenth).
- Double-click the control: reset (0 dB, centre pan).
- Double-click or click the number: type a value; Return accepts, Escape cancels.
- Scroll wheel over the control: 0.5 dB steps (0.1 with Shift).
- Option-click a letter button: apply to all strips. Cmd-click solo: exclusive solo. Shift-click solo: solo-safe.
- Knobs respond to vertical drag only [Live 5].

---

## 5. Beginner floor, pro ceiling

**Hover-help line.** Bottom edge, 22 px. Left: the name of what is under the pointer in bold, a short description, then each available action with its key ("Shift-drag fine", "Double-click reset", "Opt-click all"). While a modifier is held, its action lights. While dragging, the live value replaces the description [DAW 7: Bitwig footer, FL hint bar]. Right end: latest message, save state. Toggle with `?` or View > Hover help. Tooltips are used only for truncated names.

**Empty states.** Every empty view shows a title, one sentence, and one to three buttons for the next step (Stage: "Add player"; Mixes: "Go to Stage"; Studio: "Record take", "Import audio"). The first-run guide (Help > Set up the room) is the same pattern in sequence: choose interface, add players, choose inputs, choose outputs, connect phones [Audit #43, #44; Live 4].

**Per-panel disclosure.** No global simple mode: Logic built one and removed it [DAW 7]. Instead each panel opens with one key (I inspector, B browser, X mixer, E editor), strip sections (inserts, sends) collapse, and track height reveals controls. A beginner's default layout has panels closed; nothing is removed, only closed.

**Smart pointer.** In the Studio the default tool changes with position on a clip: body moves, lower edge zones trim, top corners fade, the top centre handle is clip gain, the upper half of an empty lane draws a time range. Explicit tools on 1 to 5 for those who want them [DAW 2, "Tools"]. The help line names the current zone's action.

**Nothing only on right-click.** Every context-menu action also has a visible home: the inspector for properties, the menu bar for commands [Audit #17].

**Undo everywhere,** including Stage and Mixes changes, with a history list [Audit #48].

---

## 6. Shared components

Markup examples are in `shell.html`. Classes are in `tokens.css`.

### 6.1 Channel strip (`.lr-strip`)

Full, 84 px wide, top to bottom [DAW 4, "shared anatomy"]:

1. Inserts: `.lr-slot` rows, 18 px, on/bypass light at the left, last row empty ("+"). Click empty to add, double-click to open, drag to reorder, Option-click to bypass.
2. Sends: `.lr-slot--send`, the level drawn as a bar inside the row; drag sideways, type a value.
3. Output: a small select.
4. Pan: `.lr-pan`.
5. Letter buttons in fixed order I R / M S (I and R absent where they do not apply).
6. Fader scale, fader, meter, meter scale (`.lr-levels`).
7. Fader value (typed) and peak read-out.
8. Name plate (`.lr-plate`): 3 px identity stripe, name, second line for the player or type.

Sections 1 to 4 collapse. **Narrow** (`.lr-strip--narrow`, 44 px): buttons, fader, meter with ticks but no numbers, value, name. **Compact** (`.lr-strip--row`, one 26 px row): stripe, name, M S (and R), horizontal fader, value, horizontal meter with clip light. Output strips (`.lr-strip--master`: Main mix, Song master, a bus) are 100 px, one shade lighter, pinned at the right, with a wider meter and no sends [DAW 4].

### 6.2 Other components

| Component | Class | Anatomy and rules |
|---|---|---|
| Meter | `.lr-meter`, `.lr-scale` | Section 4. Set `--lvl` and `--peak` (0 to 1) per channel |
| Fader | `.lr-fader` | Section 4. Set `--pos`. Variants `--narrow`, `--h` |
| Letter button | `.lr-lb` + `--rec` `--solo` `--mute` `--mon` | 18 px square, radius 2, 11 px semibold letter. States: unlit, `.is-on`, `.is-implied`, `.is-safe`, `.is-pending`, `.is-disabled` |
| Toolbar button | `.lr-btn` | 22 px. Text, or a 14 px icon (`--icon`). Toggle on = neutral lit. `--flat` for quiet icons in the shell. `--rec` and `--play` for transport. `--default` for a dialog's Return button. Groups share edges (`.lr-btngroup`) |
| Field | `.lr-field`, `.lr-select`, `.lr-check` | Dark well, 1 px line. Numeric fields right-aligned with a dim unit. Focus = `--lr-sel` outline |
| Menu | `.lr-menu` | 22 px rows, shortcut right-aligned in `text-3`, tick at left, 1 px separators, highlight `--lr-sel-row`. Context menus use the same component |
| Tab | `.lr-tab` | Current tab: content background, bright text, 2 px `--lr-lit` line on top. `.lr-tabs--small` inside panels |
| Panel header | `.lr-panel__head` | 22 px, 11 px semibold sentence-case title, its toggle key at the right |
| Hover-help line | `.lr-help` | Section 5 |
| Empty state | `.lr-empty` | Title 13 px semibold, one sentence, one to three buttons, centred in the empty panel; no box around it |
| Status read-out | `.lr-status`, `.lr-dot`, `.lr-led` | Dot + text; whole read-out is the click target |

---

## 7. State rules

| State | Looks like |
|---|---|
| **Armed** | R lit red, steady. Nothing else changes |
| **Count-in** | R and the record button blink at twice a second (`.is-pending`) |
| **Recording** | R lit red; the row or strip takes the red wash; the growing clip is red; the shell shows the red dot, clock and Stop. Red wash appears only while audio is being written |
| **Muted** | M lit blue; name and meter dim to 45% |
| **Muted by solo** | M dim blue (`.is-implied`); name and meter dim. The user's own M setting is untouched and returns when solo clears |
| **Soloed / solo-safe** | S lit yellow / S unlit with a yellow outline |
| **Folder with a soloed or muted child** | The folder's S or M is dim (`.is-implied`) |
| **Standby** (instrument not live) | Strip dimmed, meter off, name plate keeps its stripe; no coloured tag |
| **Selected** | The object's ground goes one step lighter and it gains a 1 px `--lr-sel` outline (name plate of a strip, header of a track, edge of a clip). Many objects can be selected. Selecting a channel on one tab selects it on the others |
| **Focused** | Where the keyboard goes. One at a time: the focused panel's header shows a 1 px `--lr-sel` line on its top edge and bright title; a focused control has a 1 px `--lr-sel` outline. Single-letter shortcuts act on the focused panel |
| **Editing someone's mix** (Mixes tab) | The toolbar and the strip area's top edge carry that player's identity colour as a 3 px line, and the mix name is shown in the toolbar. This is identity colour, not a state colour |
| **Disabled** | `bg-3`, `text-off`. Controls unavailable while recording are disabled, and the help line says why |
| **Clipped** | Clip light red until clicked; peak read-out red |

---

## 8. The three tabs

**Stage.** The room stays; it is the app's identity [Audit 6]. One view (the Perform / Edit modes were removed on 2026-12-07: with no levels on the Stage there was nothing for them to protect):
- Each player has a marker (since the photoreal Stage, 2026-12-08: an entry in the band strip under the room, ordered as they stand, with a name tag at their place in the room; `03-stage.md` revision P): identity stripe, name, and per instrument a live light, M and a meter with clip light. A line appears under a row only for a problem (no input, no drum kit, device away, plugin failed, not being recorded), in orange or red, readable from across the room. No faders and no level numbers.
- A player with a mix of their own has a small headphones link, "Mix", in their marker's header; it opens the Mixes tab on their mix and changes nothing else. "No headphones chosen" under the header opens it with Hears through ready.
- **Player settings**, at the right whenever the band has players, is the only place a player is set up: name, instruments, input, plugin and its window, amp shown, save, remove (remove kept apart, with a confirm). It holds no level and no mix.
- Clicking a player selects them; dragging their gear or name tag moves them to another fixed place (or Stands at in Player settings). Current scene and next are in the toolbar. Record take is the largest control.
- The room render is shown as rendered, photoreal and undimmed (owner, 2026-12-08); the chrome stays neutral and does not change to match it.

**Mixes** (the tab; formerly "Mixer"). "Choose whose mix, then the faders show that mix" is the only view [Live 2: TotalMix, UC Surface, X32]. The mix selector is in the toolbar, with More me (one control raising that player's own channels against the rest [Live 2: Wheel of Me]), Copy mix from, the mix's output and Hears the click. Strips show one level each in that mix, grouped under player headers, and fill the width (64 to 160 px each, then scrolling). A player's mix has its level pinned at the right; the Main mix's level is the Output master. No input, effects, sends or mute on these strips: those are the Stage's.

**Studio.** Self-contained linear DAW following [DAW]: song tabs, transport, counter, tools, snap in its toolbar; track headers built on the compact strip; inspector (I) left, browser (B) right, lower zone with Song mixer (X) or editor (E); Song master pinned at the right of the Song mixer.

**Phone.** Same state colours, same identity colours, same words. Larger sizes and radii are allowed there for touch.

---

## 9. Glossary

One word per thing. These replace the variants found in [Audit #14 to #16].

| Use | Means | Do not use |
|---|---|---|
| **Player** | A person in the band | Member, musician, band member. The button is "Add player" |
| **Instrument** | One sound source a player has (kit, guitar, microphone) | Rig, attachment |
| **Channel** | An instrument's strip in a mix | |
| **Live / Standby** | Whether an instrument is sounding | Off |
| **Scene** | A saved setup of the band (who is live, plugins, levels, mixes) | Preset (that word is for plugins) |
| **Setlist** | The ordered list of scenes | |
| **Song** | A Studio project: timeline, tracks, takes. A scene may be linked to a song | Project |
| **Take** | Everything recorded by one press of Record take. A track's take lanes show that track's part of each take | Pass, "takes of this part" |
| **Wet** | A track recorded as heard, after the plugin | "as it was recorded" |
| **Dry** | A track of the raw input, played back through its own effects | |
| **MIDI** | A track of the notes played | |
| **Bus** | A track that other tracks output into or send to. One kind only | Return, aux, group |
| **Song master** | The last track of a song | Master, Main, Out |
| **Main mix** | The live mix feeding the main outputs (Mixes tab) | Main, Mix level |
| *Name*'s **mix** | A player's headphone mix | Personal mix, monitor mix, "What I hear" |
| **Mixes** | The tab with the Main mix and each player's mix (Cmd 2) | "Mixer" or "Mixer tab" for it (the Song mixer is the only mixer) |
| **Output master** | The one level, meter and limiter in the shell | Master |
| **Player settings** | The panel at the right of the Stage where a player is set up | Inspector (on the Stage) |
| **Hears through** | The output a player's mix plays from (Mixes toolbar) | Plays from, monitor output |
| **Output** | Where a mix or track plays | Plays from, main outputs |
| **Click** | The metronome | Metronome |
| **Record take** | The one record action | Record Band, Record |
| **Effects** | Plugins on a track or channel (strip section is titled "Effects") | FX, inserts (in visible text) |

Wet, Dry and MIDI are shown as plain text in the header's second line and the inspector, never as chips that look like buttons [Audit #13]. The help line gives the one-sentence meaning.

---

## 10. Global keyboard map

Global (any tab):

| Key | Action |
|---|---|
| Cmd 1 / 2 / 3 | Stage / Mixes / Studio |
| Space | Play / stop the song; stops a recording |
| R | Record take |
| K | Click on / off |
| Return | Go to start |
| Cmd Z / Shift Cmd Z | Undo / redo |
| Cmd , | Settings |
| ? | Hover help on / off |
| Cmd . | All sound off |
| Page Up / Page Down | Previous / next scene |
| Cmd S / Shift Cmd S | Update scene / save as new scene |
| M / S | Mute / solo the selected channel or track |
| Escape | Cancel, close popover, leave a tool |

Stage: Shift Cmd N add player · Left / Right players, Up / Down instruments · M mute · Return make live · Cmd Return plugin window.

Mixes: 0 Main mix · 1 to 9 that player's mix · Left / Right channel · Up / Down nudge · Return type a level.

Studio: I inspector · B browser · X Song mixer · E editor · 1 to 5 tools · N snap · L loop · Cmd L loop selection · Shift P punch · F follow · A automation · Shift A take lanes · Shift R arm · Shift I monitor · 0 mute clip · Cmd T split · Cmd D duplicate · Q quantise · Z / Shift Z zoom to selection / fit · Cmd = / Cmd - zoom · , / . markers · Shift M add marker · Left / Right one beat (Shift: one bar) · Cmd E export. Hold Shift while dragging to ignore snap.

Changes from today's keys, all to remove a conflict: Space on Stage and Mixes (section 2); M now mutes the selected track as in other DAWs and clip mute moves to 0 (Ableton's key) [DAW 5]; the split tool moves from T to 4; Left / Right no longer change scene (Page Up / Down only). R keeps the existing one-second guard against double presses [Audit #18].
