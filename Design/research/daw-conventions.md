# DAW conventions: what the established DAWs have in common (UX/UI research)

Research for the Live Room redesign. Date: 2026-12-06.
Scope: Pro Tools, Ableton Live 11/12, FL Studio 21/2024, Logic Pro, REAPER, Studio One (now published as Fender Studio Pro), Bitwig Studio, Cubase.

## How to read this report

Every claim carries one of two marks.

- **[V]** Verified during this research against a source listed in "Sources" at the end (official manual page, or a named reputable article).
- **[U]** Unverified in this session. It comes from general working knowledge of these programs and was not confirmed against a manual page, usually because the vendor page blocked automated fetching (Avid, parts of Steinberg and Apple) or because no manual states it (pixel sizes, exact colours). Treat [U] items as strong leads to check on a real install or screenshot before they become a spec.

Important limits of this research:

- **No pixel measurements could be verified.** No vendor publishes row heights, control sizes or font sizes. All numbers in section 6 are [U] estimates and must be measured from screenshots at 1x before use.
- **Exact button colours are mostly [U].** Manuals describe functions, rarely colours. The colour table in section 3 is the area most in need of a screenshot check.
- **Pro Tools is the least verified DAW here.** avid.com user-guide pages and the Pro Tools help site returned HTTP 403. Pro Tools facts are verified only where a search result summary or Sound On Sound covered them.
- Versions: the Logic pages that could be read are 10.1 to 10.4.5 era help pages; Logic 12 has changed some things (noted where known). The Cubase toolbar page is Cubase Pro 15. The Ableton pages are Live 12. Studio One facts come from the Fender Studio Pro manual, which is the current name of the same product line.

---

## 1. Overall window structure

### The shared skeleton

Seven of the eight DAWs (all but FL Studio) converge on one single-window layout, and FL can be arranged to match it:

```
+--------------------------------------------------------------------+
| transport / control bar  (top in 6 of 8; bottom in Studio One,      |
|                           below the arrange area in REAPER)         |
+----------+----------------------------------------------+----------+
| left     | toolbar: tools, snap, grid                   | right    |
| panel    +---------------+------------------------------+ panel    |
| inspector| track headers | timeline ruler               | browser  |
| or       |               | clips / regions              | or       |
| browser  |               |                              | library  |
+----------+---------------+------------------------------+----------+
| lower zone: one of  editor (piano roll / audio) | mixer | devices  |
+--------------------------------------------------------------------+
| status / hint line (Ableton, Bitwig, FL, Cubase)                    |
+--------------------------------------------------------------------+
```

The constant rules: the arrange view is the centre and cannot be hidden; everything else is a panel that toggles with one key; the lower zone shows one thing at a time (editor or mixer or device chain); the mixer can also be a full view or a separate window for a second monitor.

### Per DAW

| DAW | Transport | Left | Centre | Right | Bottom | Mixer |
|---|---|---|---|---|---|---|
| Pro Tools | Top of Edit window toolbar, plus optional floating Transport window [U] | Track list / groups column [U] | Edit window | Clip list [U] | MIDI editor, melodyne/clip effects docks [U] | Separate Mix window, toggled against the Edit window [U: Cmd+=] |
| Ableton Live 12 | Control Bar, top [V] | Browser [V] | Session or Arrangement View [V] | (track headers and mixer sit at the right of the Arrangement) [U] | Clip View and Device View, stackable [V]; Info View bottom-left [V]; Status Bar [V] | Shared mixer, shown in either view [V] |
| FL Studio | Toolbar panels, top, rearrangeable [V] | Browser [U] | Free-floating windows: Playlist, Channel Rack, Piano roll, Mixer [V by their F-keys] | - | - | Floating Mixer window, F9 [V] |
| Logic Pro | Control bar, top [U position; V that it exists and is customisable] | Library and Inspector [U] | Tracks area [V] | List Editors, Note Pads, Loop Browser, Browsers [U] | Mixer, Editors, Smart Controls [U] | Bottom pane (X) or separate window [V key X] |
| REAPER | Transport bar, by default under the arrange area [U] | Track Control Panel (TCP) [V] | Arrange | - | Docker, holds the mixer by default [V] | Mixer Control Panel (MCP), docked or floating [V] |
| Studio One / Fender Studio Pro | Transport at the bottom of the window [V] | Inspector and Track Controls [V] | Arrange view, toolbar on top [V] | Browser [V] | Editor (F2) or Console (F3) [V] | Console, bottom or detached [V] |
| Bitwig | Menus/transport area under the header, top [V] | Inspector Panel [V shortcut; U position] | Arranger Timeline and/or Clip Launcher [V] | Browser Panel [U position] | Detail Editor, Automation Editor, Device Panel, Mixer Panel, one at a time per cluster [V] | Mixer panel, or the MIX view [V] |
| Cubase | Transport Bar at the bottom, and transport buttons in the Project window toolbar [V toolbar; U bar position] | Left Zone: Inspector (and Visibility) [V] | Project Zone: track list + event display; cannot be hidden [V] | Right Zone: VSTi rack, Media rack [V] | Lower Zone: MixConsole, editors, etc. [V] | Lower Zone or separate MixConsole window [V / U: F3] |

### Panel toggles and keys

| DAW | Keys |
|---|---|
| Ableton Live 12 | Tab switches Session/Arrangement; Alt/Option+1 Session, Alt/Option+2 Arrangement; Cmd+Option+5 browser; Cmd+Option+3 Clip View; Cmd+Option+4 Device View; Cmd+Option+M mixer; `?` Info View; Cmd+Option+7 Learn View [all V] |
| FL Studio | F5 Playlist, F6 Channel Rack, F7 Piano roll, F8 Plugin Picker, Alt+F8 Browser, F9 Mixer [all V] |
| Logic Pro | Y Library, X Mixer, O Loop Browser, B Smart Controls, E Editors [V via Apple key-command table and O'Reilly appendix]; I Inspector [likely, source garbled]; D List Editors, F Browsers [U] |
| Bitwig | I Inspector, E Detail Editor, A Automation Editor, D Device Panel, M Mixer (each also with Alt), Alt+B Browser [all V] |
| Studio One | F2 Editor, F3 Console, Shift+F3 small/large console, F4 Inspector, F5 Browser (F6 Instruments, F7 Effects, F8 Loops tabs) [V via Sound On Sound and the Fender manual for F3; one source disagreed on the Browser key]; Cmd/Ctrl with F2/F3 floats the pane [V] |
| Cubase | Buttons in the toolbar for Show/Hide Left Zone, Lower Zone, Right Zone, Channel tab, and "Set up Window Layout" [V]; Ctrl/Cmd+Alt+L / E / R for the three zones, F3 MixConsole, F2 Transport panel [U] |
| REAPER | Ctrl/Cmd+M mixer [V]; everything else is a user-assignable action; any window can dock into a docker tab or float [V for mixer; U generally] |
| Pro Tools | Cmd+= toggles Mix/Edit; Cmd+numpad 1 Transport [U] |

Takeaways for designers:

1. Single-letter or single F-key panel toggles are universal. Nobody makes users open a menu to show the mixer.
2. Two families of key scheme: letter keys (Logic, Bitwig, Ableton partly) and F-keys (FL, Studio One, Cubase, Pro Tools). Both work; pick one and be consistent.
3. The "one lower zone, several occupants" model (Cubase Lower Zone, Studio One Edit/Mix, Bitwig bottom cluster, Ableton Clip/Device View, Logic Mixer/Editors) is the modern consensus. Bitwig's footer makes this explicit: each icon cluster can show only one panel at a time, and the active panel's icon lights orange [V].
4. Panels are resized by dragging the divider. They are flush rectangles that share edges, never floating cards with gaps.

---

## 2. Transport and toolbar

### Contents and order

**Ableton Live 12 Control Bar**, left to right, nine sections [V]:
1. Browser show/hide and config
2. Link, tempo, time signature, metronome, Tempo Follower
3. Scale settings
4. Follow and Arrangement Position
5. Transport: play, stop, arrangement record
6. MIDI overdub, automation arm, Capture MIDI, session record
7. Loop and punch-in/punch-out
8. Draw Mode, computer MIDI keyboard, key/MIDI map, sample rate, CPU
9. View selector (Session/Arrangement)

**Cubase Pro 15 Project window toolbar**, left to right [V]:
Activate Project; Undo/Redo history; Constrain Delay Compensation; window zone controls; global state buttons (clear all Mute / Solo / Listen, global automation Read / Write, suspend); automation mode; Auto-Scroll; locators (left, right, duration displays); transport buttons (previous marker/zero, next marker/end, rewind, forward, cycle, stop, start, record); primary and secondary time displays, each with a format selector; tool buttons (Object Selection, Range Selection, Split, Glue, Erase, Zoom, Mute, Time Warp, Draw, Line, Play, Color); Snap on/off; Snap Type; Grid Type; Quantize (apply, presets, soft quantize, panel).

**FL Studio toolbar panels** [V]: menu bar; title and hint bar; transport (Pat/Song switch, play/pause, stop, record, tempo); song position; global snap; time panel; pattern selector; output monitor (oscilloscope, spectrograph, peak meter with red clip bars); CPU and memory; shortcut icons (metronome, count-in, loop record, etc.). Panels can be reordered or hidden by right-clicking the toolbar.

**REAPER transport** [V via Cockos wiki/WALTER element names]: rewind, forward, stop, play, pause, record, repeat, automation mode; BPM field with tap; time signature; play rate fader; time selection start/end/length; status; timebase.

**Bitwig**: window header with project tabs and a Dashboard button; menus/transport area below it [V].

**Logic control bar** [U]: view buttons at the left (Library, Inspector, Quick Help, Toolbar, Smart Controls, Mixer, Editors), transport in the centre-left, the "LCD" display in the centre (position, tempo, key, time signature), mode buttons (cycle, replace, tuner, solo, count-in, metronome), master volume, then list/note/loop/browser buttons on the right. Customisable by right-click [V that customisation exists].

**Pro Tools Edit window toolbar** [mostly U]: edit mode buttons at upper left [V], edit tools, Main and Sub counters with Start/End/Length [V], Grid and Nudge value cluster [V], transport buttons, MIDI controls.

Common order within the transport cluster across DAWs [U as a generalisation, V for Cubase and REAPER]: go-to-start / rewind / forward, then **stop, play, record** adjacent, then loop/cycle. Record is always red; play is green or lights green when running in most (Logic, Pro Tools, Cubase, FL, Bitwig) [U].

### Counter displays

| DAW | Display |
|---|---|
| Pro Tools | Main Counter and optional Sub Counter in a second format; formats Bars\|Beats, Min:Secs, Timecode, Feet+Frames, Samples; Start/End/Length fields for the selection [V] |
| Cubase | Primary and secondary time display, each with its own format selector [V] |
| Ableton | Arrangement Position in bars.beats.sixteenths; drag, type, or arrow keys to edit; a time ruler shows min:sec:ms [V] |
| FL Studio | Time panel toggles Bar:Beat/Step:Tick against Minute:Second:Centisecond [V] |
| Bitwig | Beat ruler in BARs.BEATs.TICKs adapting to zoom; right-click for a realtime ruler in MIN:SEC.MS [V] |
| Logic | LCD with display modes (Beats & Project, Beats & Time, Custom) [U] |
| REAPER | Large time display, switchable units; ruler can show two units at once [U] |

Shared conventions: **two time bases shown at once (musical and absolute) is the pro standard**; numeric fields are editable by drag up/down and by typing; digits are in a fixed-width face so the display does not jitter during playback [U for the typeface point, visible in every one of them].

### Tools and edit modes

| DAW | Tool model |
|---|---|
| Pro Tools | Four edit **modes**: Shuffle (F1), Slip (F2), Spot (F3), Grid (F4) [V]. Shuffle closes/opens gaps (ripple), Slip is free movement, Spot asks for a numeric position, Grid snaps. Six edit **tools** on F5 to F10: Zoomer, Trim, Selector, Grabber, Scrubber, Pencil [V names and range; U which key is which]. **Smart Tool** (F6+F7 or F7+F8; Cmd+7 on the numpad) combines them by pointer position: top half of a clip is the Selector, bottom half the Grabber, near the edges the Trim tool, top corners fades, where two clips meet crossfades [V]. |
| Cubase | Twelve-tool palette (list above) [V]; number keys 1 to 0 select tools [U] |
| Studio One | Arrow (1), Range (2), Split (3), Eraser (4), Paint (5), Mute (6), Bend, Listen [V; a third-party book gives 7 and 8 for the last two]. A **Link** button merges Arrow and Range: Range in the upper half of an event, Arrow in the lower half [V]. The Arrow tool itself has zones: body moves, edges size, upper corners are fade flags, a box at the centre top adjusts event volume, the mid-fade box changes the curve [V]. Holding Cmd/Ctrl gives a temporary alternative tool [V]. |
| Bitwig | Pointer (1), Time Selection (2), Pen (3), Eraser (4), Knife (5); holding the number key uses the tool temporarily; the pointer switches behaviour by hover position ("smart tool switching") [V] |
| FL Studio | Draw (P), Paint (B), Delete (D), Mute (T), Slip (S), Slice (C), Select (E), Zoom (Z), Play/scrub (Y) [V]. Left-click adds, right-click deletes [V]. |
| Logic | Two tools active at once: the left-click tool and the Cmd-click tool; T opens the tool menu at the pointer; pointer zones on regions for fade/loop/resize [U] |
| Ableton | No tool palette. One pointer plus **Draw Mode** (B) [V]. Editing is selection-based: select a time range, then act on it. |
| REAPER | No tool palette. Behaviour is defined by a user-editable mouse-modifier table per context [U]. |

The strong common pattern: **a "smart" default pointer that changes function by where it is on a clip**, so beginners never need to pick a tool, plus an explicit palette or modifier keys for experts. Pro Tools, Studio One, Bitwig and Logic all do this; Ableton and REAPER go further and drop the palette.

### Snap and grid

- Every DAW has a snap on/off toggle and a grid value chooser in the toolbar [V for Ableton, Cubase, FL, Bitwig, REAPER, Pro Tools].
- **Adaptive grid** (grid resolution follows zoom) is default or available in Ableton (fixed vs zoom-adaptive, Cmd+5), Bitwig (toggle with `/`), FL ("Line" snap changes with zoom) [all V].
- **Hold a modifier to bypass snap temporarily**: Ableton Cmd (Mac) / Alt (Win), FL Alt, Studio One Shift [all V]. This is universal in spirit; the key differs.
- Narrow/widen grid by keys: Ableton Cmd+1 / Cmd+2, triplets Cmd+3, snap toggle Cmd+4 [V]; Bitwig comma / period, Alt for subdivision [V].
- Cubase separates Snap Type (grid, events, cursor, shuffle, magnetic) from Grid Type (bar, beat, quantize value) [V for the two controls].
- REAPER: Snap button toggles, right-click opens snap/grid settings; separate **ripple editing** toggle with three states (off, one track, all tracks) [V].
- Pro Tools Grid mode has absolute and relative variants [U].

### Metronome, count-in, loop, punch

- Metronome toggle sits next to tempo in all of them. Right-click or a dropdown on it gives count-in length and click sound (Ableton, FL) [V for FL: Ctrl+M metronome, Ctrl+P count-in, right-click to choose bars].
- Pro Tools: numpad 7 Click, 8 Countoff [V].
- Loop/cycle: a toggle in the transport plus a **loop brace in the ruler** that is dragged directly. Ableton: Cmd+L sets the loop to the selection and enables it [V]. Cubase: left/right locators with "Locators to Selection" [V]. Logic: cycle strip at the top of the ruler, key C [U].
- Punch in/out: separate switches beside the loop control in Ableton [V] and Cubase [U]; Pro Tools uses the selection as the punch range [U].

---

## 3. Track headers in the arrange view

### Controls and order

| DAW | Header contents (in documented order where available) |
|---|---|
| Bitwig | Colour stripe, track type icon, name, volume fader, record arm, solo, mute, automation lane toggle, level meters [V, manual order] |
| Logic | Default: Mute, Solo, Record Enable on all tracks, Input Monitoring on audio tracks [V]. Optional via the Track Header Configuration popover: On/Off, Hide, Protect, Freeze, track numbers, colour bars, icons, volume slider, pan knob (or send level), Track Alternatives menu, groove track, control-surface bars [V]. Track numbers turn into small level meters during playback [V]. |
| Cubase | Mute and Solo on every track; Record Enable and Monitor on audio/MIDI tracks; Read and Write automation; Edit Channel Settings ("e"); configurable per track type in a Track Controls Settings dialog [V] |
| REAPER | Elements (theme names): record arm, record monitor, record mode, input selector, label, track index, mute, solo, FX, FX bypass, input FX, I/O (routing), envelope, phase, volume, pan, width, meter, folder button; optional FX list, send list, FX parameter knobs and embedded FX UIs in the header [V via WALTER reference]. Input selector appears only when the track is armed [V]. |
| Ableton | Arrangement track header: unfold triangle and name; then, at the right edge, the mixer controls: track activator, solo, arm, volume, pan, I/O, meter [V that these controls are shown; U exact order] |
| Studio One | Track Controls column: colour bar, number, icon, name, M, S, record, monitor, input selector, small meter; several track height presets [U] |
| Pro Tools | Name plate, record enable, TrackInput monitor, solo, mute, track view selector (waveform / volume / pan ...), playlist selector, automation mode, voice selector, elastic audio/timebase selectors; optional columns for Inserts, Sends, I/O beside the header [U] |
| FL Studio | Playlist track header: name, colour, icon, a mute switch (LED); solo is Ctrl+click or right-click on the mute switch; group with track above; resize by dragging the divider [V]. Playlist tracks are not mixer channels by default [V]. |

### How headers scale with track height

Common behaviour (the single most "pro" feel detail of headers):

- Controls **reflow** as height changes; they do not shrink. At minimum height a header is one row: colour, name, M, S, R, tiny meter. More height reveals volume/pan, I/O, automation selector, inserts.
- REAPER states this in its theming system: element positions depend on track height and panel width, with separate layouts, and the theme overlays a "you're not seeing everything" image when a panel is below its minimum [V].
- Bitwig offers just two heights, normal and half, with the same components in both [V].
- Ableton: fold/unfold per track (U; Alt+U all), Alt +/- changes height, fades handles appear only when the track is tall enough [V].
- Pro Tools named heights: micro, mini, small, medium, large, jumbo, extreme, fit to window [U].
- Studio One: the Link (smart) tool is only active at Normal track height or higher [V], showing that tool zones also depend on height.
- Header column width is user-resizable by dragging the divider between headers and timeline (Logic) [V].

### Mute / solo / arm / monitor conventions

Letters are essentially universal: **M** mute, **S** solo, **R** or a filled circle for record arm, **I** or a speaker icon for input monitoring. Keyboard: M and S act on the selected track in Studio One and Logic; S solos in Ableton [V for Studio One M/S and Ableton S].

Colours (this table is the least verified part of the report):

| State | Pro Tools | Logic | Cubase | Ableton | Studio One | Bitwig | REAPER (default theme) |
|---|---|---|---|---|---|---|---|
| Record arm | red, flashes when armed [U] | red R [U] | red [U] | red [U] | red [U] | red [U] | red [U] |
| Solo | yellow [U] | yellow S [U] | red S [U] | blue S [U] | yellow [U] | yellow [U] | yellow [U] |
| Mute | orange [U] | blue/cyan M [U] | yellow M [U] | inverted: the "track activator" is lit yellow when the track is ON [U] | red [U] | orange [U] | red [U] |
| Input monitor | green I [U] | orange I [U] | orange speaker [U] | In/Auto/Off text switch [U] | blue speaker [U] | - | speaker icon [U] |
| Automation read / write | green / red text [U] | green Read, etc. [U] | green R / red W [U] | red automation arm [U] | - | - | - |

What is solid despite the [U] marks: **record arm is red everywhere**, and **solo is yellow in the majority**. Mute colour varies (orange, yellow, blue, red), so there is freedom there. Secondary conventions:

- Solo-safe / solo-defeat exists everywhere (Studio One: Shift-click solo [V]; Pro Tools Cmd-click [U]).
- Exclusive solo vs additive solo by modifier: Ableton Cmd-click adds [V]; FL has "restore previous state after solo" [V].
- A group/folder whose child is soloed shows a half-lit solo button in Ableton [V]. Implicit states (muted because something else is soloed) are shown dimmed in Pro Tools and Logic [U].
- Modifier-click applies to all tracks (Option/Alt-click in Pro Tools; Alt for groups in FL [V for FL]); clicking and dragging across a row of buttons "paints" the state in Logic and Pro Tools [U].

### Track colour

- Every DAW gives each track a colour, shown as a **narrow stripe or bar at the left edge of the header** and reused on that track's clips and on its mixer strip label (Bitwig "track color stripe" [V]; Logic "Color Bars" [V]; Studio One colours channel labels by default, with an option "Colorize Channel Strips" to tint the full strip [V]).
- Colour is content, not chrome: the palette of the UI itself stays neutral so that track colours are the only saturated areas.
- Clips inherit the track colour and can be overridden individually [U generally; V for Studio One event colour].

### Folders and groups

- Two concepts, often merged: a **folder** (visual container, collapsible) and a **group/bus** (summing channel).
- Ableton Group Tracks are summing containers with mixer controls, an Unfold Group button, auto-routing of members [V].
- Pro Tools distinguishes Basic Folders and Routing Folders; folder headers show a green audio-presence meter and orange MIDI-activity meter [V].
- REAPER: any track can be a folder parent and sums its children; `tcp.folder` and folder-compact buttons in the header [V].
- FL: "Group with above track" makes a collapsible sub-track [V].
- Cubase: folder tracks vs group channels; Logic: track stacks (folder stack vs summing stack); Studio One: folders with optional bus assignment [U].
- Children are **indented** in the header list and the folder shows a miniature overview of its contents when collapsed [U].

### Meters in headers

Present in Bitwig [V], Logic (track number becomes a meter) [V], REAPER (`tcp.meter`) [V], Ableton, Studio One, Pro Tools [U]. They are narrow (a few px per channel), vertical at tall heights and sometimes horizontal at short heights (REAPER layouts) [U].

---

## 4. Mixer channel strip anatomy

### Top-to-bottom order

Verified orders:

**Logic Pro** [V, help page order]: Setting (strip preset) button; Gain Reduction meter; EQ display thumbnail; MIDI Effect slot; Input/Instrument slot; Audio Effect slots; Send slots with a Send Level knob each; Output slot; Group slot; Automation Mode button; Pan/Balance knob; Peak level display; Volume display; Volume fader beside the Level meter; Input Monitoring and Record Enable; Mute and Solo; name at the bottom [name position U].

**Studio One / Fender Studio Pro** [V]: input gain and polarity; inserts; sends; pan; mute/solo; monitor/record; fader with meter and peak indicator; group/VCA and automation mode; notes and icon; name at the bottom.

**Bitwig Mixer Panel** [V]: track header (colour field, name, fold button); clip launcher (optional); big meters (optional); track remotes; devices list; sends; track I/O; channel strip (record arm, solo, mute, pan, peak hold, volume readout, meters, fader); crossfader; comments. Header and channel strip are always visible, the other eight sections toggle.

**Ableton** [V for the control list]: In/Out, Sends, then volume/meter, pan, track activator, solo, arm, plus optional crossfader assign, track delay, CPU "Performance Impact" meter. Sections are toggled from a Mixer Config menu.

**FL Studio** [V]: name/number; peak meter; mute switch; pan; stereo separation; level fader; send switches and knobs below; the effects rack (25 slots in current versions), 3-band EQ, I/O selectors sit in a side panel for the selected track rather than in every strip (the Extra Large layout shows FX in every strip).

**Pro Tools Mix window** [U for order; V that strips hold inserts, sends, pan, fader, meters and that there are 10 insert and 10 send slots shown as A-E and F-J]: Inserts A-E, Sends A-E, I/O (input, output), automation mode, group, pan, record/TrackInput/solo/mute, fader + meter, peak readout, track type icon, name, comments.

**Cubase MixConsole** [partly V]: racks at the top (Routing, Pre, Inserts, EQ, Channel Strip, Sends, Cue), each rack collapsible; fader section below with pan at top, M/S/L/e, R/W, fader + meter, record/monitor, name [U for order].

**REAPER MCP** [V for elements]: optional FX insert list, send list, FX parameter knobs at the top ("extended mixer"), then pan/width, mute, solo, FX, routing, phase, record arm/monitor, fader + meter, name.

### The shared anatomy

Signal flow reads top to bottom, and this ordering is close to universal:

1. (optional) input / gain / polarity
2. **inserts** (effect slots)
3. **sends**
4. I/O routing (above inserts in some, below sends in others)
5. pan
6. M / S / R / monitor buttons
7. **fader with the meter directly beside it**, peak readout above or below
8. **name plate at the bottom, tinted with the track colour**

The fader plus meter takes roughly the lower half of a full strip. Sections above the fader are collapsible so the mixer works in a short lower zone (Studio One Small mode hides insert and send racks [V]; Bitwig section toggles [V]; Cubase racks [V]).

### Fader and meter scales

- Fader scale is non-linear: the region around 0 dB (unity) gets the most travel, the bottom compresses towards -inf. Typical printed marks: +6, 0, -5 (or -6), -10 (-12), -20 (-24), -30, -40, -60, -inf [U]. Maximum is +6 dB in Logic, Ableton, Bitwig, Cubase (option for +12) and +12 dB in Pro Tools and REAPER by default, +10 in Studio One [all U; check each].
- **Double-click or modifier-click resets the fader to 0 dB**; a fine-adjust modifier (Shift or Cmd) exists everywhere [U; V for Ableton Shift fine-adjust in editors].
- Volume is shown numerically next to the fader and is typed directly (Logic "Volume display" [V]; Bitwig "volume readout" [V]; Ableton numeric volume field appears when the mixer is tall enough [V]).
- Meters: Ableton shows **peak and RMS together** in one bar [V]; Bitwig hover shows peak and RMS [V]; Studio One offers Peak, Peak/RMS, Pre-Fader [V]; Pro Tools has many types (Sample Peak, Classic, VU, PPM, K-system) chosen by right-click on a meter, globally [V].
- Meter colours: Logic segments are amber and yellow for safe levels and red for clipping [V] (current Logic versions draw green/yellow/red [U]). Pro Tools moves from dark green to bright green to orange with editable breakpoints [V]. Cubase lets users edit the colour gradient and breakpoints [V]. The convention: **green body, yellow/orange in the top 12-6 dB, red only for clip**.
- **Peak hold and clip**: Logic's peak level display turns red on clipping and holds [V]. Pro Tools: peak hold none / 3 s / infinite (default 3 s); clip indication none / 3 s / infinite (default infinite); click to clear, Option-click clears all [V]. Bitwig: peak hold readout, click resets all tracks [V]. Ableton: resettable peak indicators appear when the mixer is tall [V].
- Ballistics: Pro Tools exposes meter integration/decay time as a preference [V]. Typical digital peak meters fall at roughly 12 to 26 dB per second [U]; no manual gave numbers.
- Floating-point note: Ableton and FL both tell users that track meters above 0 dB do not clip internally; only outputs do [V]. Both still show the over visually.
- Gain-reduction meters in the strip: Logic (first compressor/limiter) [V], Pro Tools (orange GR meter, optional on insert slots) [V], Bitwig devices list shows mini gain-reduction displays [V].

### Narrow and wide strips

- Studio One: Narrow/Normal button and Small/Large (Shift+F3) [V].
- FL: eight layouts from Compact to Extra large [V].
- Pro Tools: Narrow Mix [U]; a hidden modifier-click doubles meter width [V].
- Ableton: drag a strip's edge to widen it; width adds a dB scale beside the meter [V].
- Cubase: narrow/wide per channel [V, older article]. Logic: narrow strips toggle [U].
- Narrow strips drop text labels and knobs, keep fader, meter, M/S and a rotated or truncated name [U].

### Distinguishing buses, returns, master

- Position: returns and the master sit at the **right end** of the mixer and are pinned while the rest scrolls (Ableton: returns and Main at the right in Session, at the bottom in Arrangement [V]; Studio One: Main Out "locked to the far right end", options to keep FX, bus and VCA channels to the right [V]). REAPER puts the master at the left by default [U]. FL puts Master at the left, then inserts [U].
- The master strip has no sends (Bitwig [V]) and often a wider, higher-resolution stereo meter with loudness (Studio One Main has Peak/RMS and K-System [V]).
- Type cues: an icon or tint per channel type (Pro Tools track-type icons; Studio One separate type for Input, Audio, Instrument, Aux, Bus, FX, Output [V types]); a divider line or gap between track strips and the return/master block [U].
- Send knobs are colour-coded pre/post in Bitwig (post yellow ring, pre blue ring) [V]; pre/post toggle per send everywhere [V for Ableton, Bitwig].
- A filter list down the mixer's side shows/hides channels by type or name (Studio One Channel List with filter field [V]; Cubase Visibility tab [V]).

---

## 5. Clips, regions and editors

### Audio clips

- A clip is a rectangle with a **thin header strip carrying the name**, in the track colour, with the waveform drawn in a darker or lighter shade of the same hue on the body [U generally]. FL puts a clip menu at the top-left corner of each clip [V]. Studio One shows status icons at the bottom-left (event FX, time-stretch gear, mute "m", lock, layers) [V].
- Waveforms are drawn as filled min/max peak shapes at overview zoom, moving to a single line with sample dots at deep zoom; stereo shows two lanes when the track is tall enough [U]. Vertical waveform zoom is separate from track height (Ableton Alt+scroll zooms a track vertically [V]).
- Clip gain changes are reflected in the drawn waveform height (Studio One, Pro Tools, Logic, FL "fade and gain previews" [V for FL; U others]).
- **Fades**: handles at the top corners, dragged inward; a mid-fade handle changes curve shape (Ableton Fade In Start / Fade Out End / Fade Curve handles, shown only when the track is tall enough; Cmd+Option+F creates a fade from a selection; short automatic fades on clip edges, 4 ms, to prevent clicks [V]) (Studio One Fade Flags in upper corners, Fade Curve box, crossfade centre hand [V]) (Pro Tools Smart Tool top corners [V]) (FL Shift+F shows fade and gain controls [V]).
- **Crossfades**: drag a fade handle over the neighbour, or a command (Ableton Create Crossfade [V]; Studio One X [U]).
- **Clip gain handle**: a box or small fader on the clip (Studio One volume box at the centre top [V]; Pro Tools clip-gain fader icon at bottom-left and a clip gain line [U]).
- **Trim** by dragging either edge; trimming is nondestructive and the hidden audio can be pulled back out [V for Studio One]. **Slip** content inside fixed edges with a modifier drag (Studio One Cmd+Option drag [V]; FL Slip tool [V]).
- Split at cursor or selection: Ableton Cmd+E [V]; Cubase Split tool [V]; Pro Tools B / Cmd+E [U]; REAPER S [U]; Logic Cmd+T [U]. Consolidate/join: Ableton Cmd+J [V].
- Time-stretch by Alt/Option-dragging the right edge (Studio One [V]; Logic, Cubase with a sizing mode [U]).

### Take lanes and comping

- The shared model: loop- or re-record into the same track; each pass becomes a **lane under the track**; the user swipes over the best part of each lane and the main lane shows the resulting comp.
- Ableton: take lanes, add from lanes to the main lane, lanes can be renamed and auditioned, works across linked tracks [V].
- Logic: take folders with Quick Swipe Comping [V name]; Pro Tools: playlists with swipe comping [V via secondary source]; Studio One: layers [V term on the Events page]; Cubase: lanes with a Comp tool [U]; REAPER 7: fixed item lanes with comping [U].
- Details that matter: auto-crossfade at comp boundaries, lane solo/audition, colour per take, "flatten" to commit [U].

### Piano roll

Conventions shared by all:

- Vertical **piano keyboard at the left**, clickable to audition (Ableton "piano ruler" with a Preview switch [V]; FL preview keyboard [V]). Octave labels on C keys [U].
- Grid rows shaded to mirror black and white keys; bars and beats as vertical lines of graded strength [U].
- **Velocity lane at the bottom**, a stem with a handle per note (Ableton Velocity Editor shown by default, swappable with a Chance lane [V]; FL Event Editor with vertical lines and circular handles, target selectable among velocity, pan, pitch, etc. [V]).
- Note colour: Ableton colours notes by clip colour with **velocity shown as saturation** [V]; FL has 16 note colours acting as groups/MIDI channels [V]; Logic colours by velocity (cool to hot) by default and Cubase offers velocity/pitch/channel colour schemes [U].
- **Scale highlighting and folding**: Ableton Scale Mode with root and scale choosers, Highlight Scales (K), Fold to Scale (G), Fold to used notes (F) [V]; FL Snap to Scale with highlighted scale lanes [V]; Logic, Cubase, Studio One, Bitwig have equivalents [U].
- Drum mode: rows become named pads (Ableton with a Drum Rack [V]; FL drum sequencer paint mode [V]).
- Ghost notes from other tracks/clips shown dimmed (FL ghost notes; Ableton multi-clip editing with Focus Mode greying inactive clips [V]).
- Mouse grammar: double-click or pencil to add; drag body to move; drag right edge to resize; drag vertically with a modifier to change velocity (Ableton Cmd-drag [V]; FL Alt+wheel [V]); muted notes greyed (Ableton 0 key [V]).
- The editor header shows the selected note's position, pitch, velocity (Ableton shows this in the Status Bar [V]).

### Automation

- Two presentations: (a) an **overlay** drawn on the clip lane, switched on by a global mode (Ableton Automation Mode toggle shows or hides automation lanes [V]; Pro Tools track view selector switches the lane between waveform, volume, pan [U]); (b) **sub-lanes** unfolding under the track, one parameter each (Cubase, Logic, Studio One, REAPER envelopes, Bitwig automation lane toggle in the header [V for Bitwig]).
- Breakpoint envelopes: click the line to add a point (Bitwig pointer tool [V]), drag points, drag segments, modifier-drag for curves, draw mode for stepped data.
- Automation modes named almost identically everywhere: Off, Read, Touch, Latch, Write (Cubase Read/Write buttons and a global automation mode [V]; Logic Automation Mode button on the strip [V]; REAPER `trans.automode` [V]).
- "Automation follows events/clips" option (Cubase [V]; REAPER "envelope points move with media items" [V]).
- A parameter under automation is marked on its control (Ableton red dot, Bitwig coloured indicator) [U].
- FL is the outlier: automation is its own clip type on the playlist [V].

---

## 6. Visual language

All numbers in this section are [U] estimates unless marked. They are consistent with what these applications look like at 1x, but none comes from a manual. Measure before specifying.

### What they share

1. **Neutral, near-achromatic chrome.** Backgrounds are greys, not tinted navy or pure black. Typical dark-theme values: arrange background about 18-25% lightness, panels and headers 22-30%, raised controls 30-40%, text 75-90%. Ableton's default is a mid-grey, lighter than most; Live 12 ships cool/neutral/warm variants at medium or high tone, chosen from Appearance and Tone settings [V]. Bitwig and Studio One are dark charcoal; Logic dark grey with a slightly lighter control bar; REAPER and Pro Tools mid-dark grey; FL a dark blue-grey; Cubase dark slate with user-adjustable tint.
2. **Colour belongs to the user's content and to state, not to branding.** Saturated colour appears in four places only: track/clip colours, meters, state buttons (arm red, solo yellow, etc.), and one selection/focus hue. Bitwig is the only one with a visible brand accent (orange for active panel icons [V]), and even there the accent marks state.
3. **Fixed semantic colours.** Red means record or clip. Yellow/amber means solo or caution. Green means signal present/OK or play. Blue is commonly selection, loop, or monitoring. These are never reused decoratively.
4. **Density.** Collapsed track row about 18-24 px; default row about 40-70 px; header buttons about 16-22 px square with 1-3 px gaps; toolbar height about 28-40 px; mixer strip about 60-100 px wide normally and 30-45 px narrow; insert slot rows about 16-20 px; text 10-12 px for labels and 11-13 px for names. Padding inside panels is 2-6 px, not 16-24.
5. **Edges, not cards.** Regions are separated by 1 px lines or a one-step change in grey. Panels are flush. No drop shadows between panels, no gaps showing a background behind "cards". Corner radius is 0-3 px on buttons and clips (Logic regions and Live 12 controls are the roundest, roughly 3-4 px). CDM noted Live 12's rework cleaned up scrollbars, corner radii, padding and spacing [V], i.e. even small radii are a deliberate, restrained decision.
6. **Small square or rectangular toggle buttons** with a single letter or a simple glyph; on-state is a filled colour, off-state is the neutral raised grey. No pill shapes. No outlined "ghost" buttons.
7. **Typography.** One sans-serif family at two or three small sizes. Ableton uses its own typeface, Ableton Sans, introduced with Live 10 to improve label readability [V]. Logic uses the macOS system font (SF) [U]. The REAPER quick-start material and many UIs lean on condensed faces to fit labels [V for the PDF fonts only]. Labels are sentence case or title case at normal tracking; **all-caps with wide letter-spacing is rare** (Bitwig's ARRANGE / MIX / EDIT view words are bold capitals [V], a deliberate exception used for three words). Numerals are tabular in counters, dB readouts and timecode; counters are often the largest text on screen (about 18-28 px).
8. **Iconography.** Monochrome, 1-color glyphs at 12-16 px, mostly standard audio symbols: triangle play, square stop, circle record, loop arrows, metronome, speaker, power symbol for bypass, "fx", "e". Letters are preferred to icons for M/S/R because they are unambiguous at small size.
9. **Flat with residual skeuomorphism where it carries function.** Faders, knobs and meters keep their hardware shape because the mapping is useful; the rest is flat. Logic and Pro Tools retain light gradients and bevels on faders and knobs; Ableton, Bitwig, Studio One, FL and current Cubase are flat vector. Commentary notes that hardware heritage is the reason faders and knobs persist, and that flat design has otherwise taken over [V, opinion sources].
10. **Themes.** Dark is the default in all except Ableton (mid-grey default, several themes [V]) and Pro Tools (dark and classic light themes [U]). REAPER is fully themeable through its WALTER layout engine [V]. Cubase and Studio One expose colour/contrast sliders [U]. GUI scaling is a first-class setting (Bitwig header context menu has GUI scaling [V]; FL is vector-scaled [U]).
11. **Selection and focus.** Selected track header is a lighter grey or tinted with the track colour; selected clip is brighter or inverted with a contrasting outline; time selection is a translucent light band across tracks; the playhead is a thin 1 px line with a small triangular cap in the ruler [U].
12. **Meters always move.** A pro audio UI is recognisable in a still screenshot by the meters and waveforms. Even headers and collapsed strips carry a tiny meter.

### Why they read as "pro audio" and not "web dashboard"

| Generic AI/web dashboard | DAW |
|---|---|
| Cards with radius 8-16 px, shadows, gaps | Flush panels, 1 px separators, radius 0-3 px |
| 16-24 px padding, large touch targets | 2-6 px padding, 16-22 px controls, mouse precision assumed |
| One brand accent used on buttons, links, charts | No brand accent; colour is semantic state and user content |
| Pill buttons with text labels | Square letter/glyph toggles in tight clusters |
| Uppercase, letter-spaced captions over each section | Almost no captions; position and convention identify a control |
| Content scrolls in one column | Everything on one screen; panels resize and collapse |
| Text and charts | Waveforms, meters, grids, rulers: data drawn at pixel precision |
| Hover reveals actions | Controls always visible; hover reveals help text in a status line |
| Empty states and big headings | Dense from the start; an empty project still shows ruler, grid, transport |

---

## 7. Beginner support versus depth

### Help surfaces

- **Ableton Info View**: a box in the bottom-left that shows the name and function of whatever is under the pointer; toggled with `?`; users can attach their own notes to tracks, clips and devices [V]. **Learn View** opens by default on first launch with video-plus-text lessons that track completion (Cmd+Option+7) [V].
- **FL Studio Hint bar**: under the title, shows a short description on hover and the live value while a control is being adjusted; an optional larger floating hint panel; a built-in help tab with manual and an assistant [V].
- **Bitwig window footer**: on hover shows the object's name and state **plus the available click and modifier-click actions**, and highlights the matching action when a modifier key is held; shows parameter name and value for controls [V]. This is the best documented teaching device of the eight: it makes the modifier vocabulary discoverable.
- **Logic Quick Help**: shows a short description of the item under the pointer, at the top of the Inspector or in a floating window [V]; can follow the pointer as a tag [V via community answer].
- **Cubase**: status line, info line (editable fields for the selected event), tooltips [U].
- **REAPER**: tooltips and the Actions list as a searchable command palette [U].

Shared principle: **help is ambient and in a fixed place**, not modal. It never blocks work, and experts can switch it off with one key.

### Simplified modes and progressive disclosure

- Logic used to ship with "Enable Complete Features" off, giving a GarageBand-like streamlined interface, with advanced tools (and extra channel-strip and header controls) switched on in Settings > Advanced [V]. In Logic Pro 12 the full feature set is always on and the Advanced pane is gone [V]. Lesson: a global "advanced mode" switch was eventually removed by its owner; per-panel disclosure survived.
- Per-panel disclosure that all of them use: collapsible mixer racks/sections (Cubase, Bitwig, Studio One, Ableton [V]); configurable header controls (Logic popover, Cubase Track Controls Settings [V]); track height revealing controls (REAPER, Ableton [V]); Small/Narrow console modes [V].
- Bitwig **display profiles** rearrange the UI for the screen setup [V].
- Templates: Ableton Template Sets [V name], Logic and Studio One start pages with templates, Pro Tools Dashboard, Bitwig Dashboard [V that the Dashboard exists; U others].
- Smart defaults do a lot of the beginner work: smart pointer tools (section 2), adaptive grid, automatic short fades, automatic routing into groups, input monitoring "Auto".

### Expert vocabulary (the skill ceiling)

- **Single-key shortcuts** for the most frequent commands, without modifiers: tools (1-5 in Bitwig and Studio One; P/B/D/T/S/C/E in FL) [V]; view toggles (section 1) [V]; Ableton A/B/F/G/K/Z/X/U/H/W/0 [V for B, F, G, K, Z, X, U, H, W, 0]; Pro Tools "keyboard focus" a-z commands [U].
- Space is play/stop everywhere [V for Ableton, FL, REAPER]. Variants on modified Space (Ableton Shift+Space continue [V]; FL Ctrl+Space pause [V]).
- Shortcut editing by the user: Cubase Key Commands, Studio One Keyboard Shortcuts window [V], Logic Key Commands [V], REAPER Actions [U], Ableton Key Map mode [V].
- **Right-click context menus on everything**. Often the deeper settings live there: FL right-click on transport, tempo, metronome, snap, toolbar [V]; REAPER right-click on record arm for monitoring, on Snap for grid settings [V]; Pro Tools right-click on a meter for meter type [V]; Bitwig right-click on a timeline for the tool menu, on the header for scaling [V].
- **Modifier-drag conventions** (near-universal in spirit; keys vary):
  - Alt/Option-drag copies (Bitwig devices: drag moves, Alt-drag copies, Shift-drag layers [V]).
  - Shift constrains or fine-tunes (Ableton Shift fine adjustment [V]).
  - A modifier bypasses snap (section 2) [V].
  - Alt/Option-click applies to all, or resets a value (FL Alt+click resets a property [V]).
  - Double-click resets a control to default or opens the item's editor (Studio One double-click plug-in opens editor; Bitwig double-click device opens it in the Device Panel; Ableton double-click a clip opens Clip View [V]).
  - Cmd/Ctrl-click for additive selection or additive solo [V for Ableton solo].
- Number-entry: every numeric readout is a text field on double-click and a drag control on click-drag [V for Ableton position fields].
- Undo history as a visible list (Cubase toolbar History [V]; REAPER undo history [U]).

---

## 8. Plugin and effect handling

- **Insert slots are a vertical list of short text rows** on the strip, each showing the plug-in name. Empty slot at the end to add; click empty slot or a `+` to open a picker (Studio One `+` and FX Chains arrow [V]; Bitwig `+` opens the Pop-up Browser [V]; Logic Audio Effect slot [V]).
- **Bypass** is a small power or LED control per slot (FL mute/disable LED per slot plus a wet-mix knob per slot [V]; REAPER bypass button next to the FX button, Ctrl-click bypasses all [V]). Alt/Option-click on a slot bypasses in Logic and Pro Tools (Cmd-click) [U]. Bypassed slots are dimmed.
- **Reorder by dragging** within the list; **drag to another track moves, modifier-drag copies** (Studio One: drag to reorder, drag to another track to copy, drag the Inserts header to copy the whole chain [V]; Bitwig: drag moves, Alt-drag copies [V]).
- **Open**: double-click opens the plug-in window (Studio One, Bitwig [V]); Studio One single-click shows simplified inline controls [V].
- Two architectures:
  - Slot lists with floating plug-in windows: Pro Tools, Logic, Cubase, Studio One, FL, REAPER (REAPER has one FX-chain window per track with a list at left and the selected plug-in's UI at right [U]).
  - **Device chain** shown inline, left to right, in a bottom panel, with stock devices having their UI directly in the chain: Ableton Device View [V] and Bitwig Device Panel [V]. Third-party plug-ins there still open floating windows.
- Plug-in windows share a host-drawn header: bypass, preset menu with previous/next, compare/A-B, sidechain source, automation read/write, pin/keep-open (Studio One can tint the header with the channel colour: "Colorize Plug-in Header" [V]; the rest [U]).
- **Presets** at three levels: plug-in preset, whole-chain preset (Studio One FX Chains [V]; REAPER FX chains [U]), whole-strip preset (Logic Setting button stores the complete strip including routing and plug-ins [V]; Cubase track presets, Ableton racks [U]).
- **Stock channel EQ and dynamics surfaced on the strip**: Logic EQ display thumbnail (double-click inserts or opens Channel EQ) and gain-reduction meter [V]; Cubase per-channel 4-band EQ and Channel Strip modules [V]; FL 3-band EQ on every mixer track [V]; Bitwig mixer shows mini EQ curves and gain-reduction displays for devices [V]; REAPER can embed ReaEQ/ReaComp UIs in the TCP/MCP [V]; Studio One has an indicator showing whether a channel uses inserts/sends [V].
- Delay compensation and freeze are expected; latency-constrain toggle in the toolbar (Cubase [V]); track freeze/consolidate (FL, Logic [V names]).

---

## 9. Browser, library and drag and drop

- A **docked browser panel** with categories as tabs or a sidebar tree, a search field, and a result list: Ableton (left; Core Library, Packs, presets, samples, devices, user folders [V]); Studio One (right; tabs for Instruments, Effects, Loops, Files, each with its own F-key [V]); Bitwig Browser Panel and a Pop-up Browser for in-context insertion [V]; Cubase Media rack in the Right Zone [V]; Logic Library (patches) at the left and Loop Browser / Browsers at the right [U]; FL Browser at the left plus Plugin Picker (F8) and Playlist Picker panel [V]; REAPER Media Explorer window [U]; Pro Tools Workspace browser window and Clip List [U].
- **Audition on select**: a preview/headphone toggle plays the selected file, in sync with project tempo (Ableton Browser File Preview button [V]).
- **Drag and drop is the primary way to add anything**:
  - a sample or loop onto the timeline creates a clip, and creates a track if dropped on empty space (Ableton [V]; Studio One creates a new track when an event is dragged where no track exists [V]);
  - an instrument or effect onto a track header, strip, or device area inserts it (Ableton [V]; Studio One, Bitwig [V]);
  - an effect onto a clip applies clip-level FX (Studio One Alt-drag for Event FX [V]);
  - files from Finder/Explorer drop directly on the arrange view (all) [U];
  - dragging **out**: Ableton clips to the browser to save them [V]; clips to the desktop to export in Studio One and REAPER [U].
- Enter on a selected browser item loads it onto the selected track (Ableton [V]).
- Favourites/collections with colour tags, recent items, and user folders are standard [U].
- Tempo and key matching of dropped loops is expected and automatic (Ableton warping, Studio One File Tempo field in the inspector [V field]).

---

## Synthesis

### (a) Conventions shared by nearly all of them (users will expect these)

1. One main window: arrange view in the centre, track headers at its left, ruler on top, panels on the left/right/bottom that toggle with a single key.
2. Time runs left to right, tracks stack top to bottom, mixer strips run left to right in the same order as the tracks.
3. Transport with stop, play, record adjacent; Space toggles playback; record is red.
4. A position counter in bars/beats and a second in absolute time; tempo and time signature next to it; metronome toggle next to tempo.
5. Loop region shown as a brace in the ruler and toggled in the transport.
6. Snap toggle and grid value in the toolbar; a modifier temporarily bypasses snap.
7. M, S and record-arm buttons on every track header and every mixer strip, same state in both places. Record arm is red.
8. Each track has a colour; it marks the header edge, the track's clips and the strip's name plate.
9. Clips are trimmed by dragging edges, moved by dragging the body, faded by corner handles, split by a key; all edits are nondestructive.
10. Channel strip reads top to bottom: inserts, sends, routing, pan, buttons, fader beside meter, name at the bottom.
11. Fader with most resolution around 0 dB, reset by double-click or modifier-click, numeric readout that can be typed.
12. Meters green with a warm top zone, a held peak value, and a sticky red clip indicator cleared by click.
13. Returns/FX channels and the master are pinned at one end of the mixer and visually set apart.
14. Piano roll with keyboard at the left and a velocity lane at the bottom.
15. Automation as breakpoint envelopes on or under the track, with Read/Touch/Latch/Write modes.
16. Insert slots as a list: click to add, drag to reorder, per-slot bypass, double-click to open.
17. A browser panel; drag and drop from it and from the OS file manager onto tracks and timeline.
18. Right-click context menus on every object; double-click to open or reset; Alt/Option-drag to copy.
19. Ambient hover help in a fixed status area.
20. Undo for everything, including mixer moves.
21. Neutral grey chrome, small dense controls, colour reserved for content and state.

### (b) Differences in philosophy

| Axis | Linear tape model: Pro Tools, Logic, Cubase, Studio One, REAPER | Clip-launching: Ableton, Bitwig | Pattern-based: FL Studio |
|---|---|---|---|
| Primary object | A timeline of recorded regions | Clips in a grid of slots (Session View / Clip Launcher) that are launched in real time, then recorded into an arrangement; tracks are columns and scenes are rows [V] | Patterns built in a Channel Rack, placed as clips on a playlist; playlist tracks are not mixer channels by default [V] |
| Track = channel? | Yes, 1:1 | Yes, 1:1 | No, unless Track Mode links them [V] |
| Window model | Single window with zones (Pro Tools: two windows, Edit and Mix) | Single window, no floating editors | Free-floating windows |
| Tools | Tool palettes and edit modes; smart tools | Almost toolless (Ableton) or 5 tools (Bitwig) | Tool palette; left adds, right deletes |
| Effects | Slots + floating windows | Inline device chain in a bottom panel | Slots on a side panel of the mixer |
| Best at | Recording bands, editing, comping, mixing, post | Loop-based writing, live performance, sound design | Beat making, fast MIDI programming |
| Typical user's first action | Arm a track and record | Drop a loop in a slot | Click steps in the step sequencer |

Other splits:

- **Fixed vs infinitely configurable.** Ableton allows almost no layout customisation and is praised for coherence; REAPER allows everything (themes, layouts, mouse modifiers, actions) and is praised for power while its defaults are considered plain. Cubase and Pro Tools sit in between.
- **Mixer as place vs mixer as view of tracks.** Pro Tools and Cubase treat the console as a second workplace with its own window; Ableton and Bitwig treat it as another projection of the same tracks.
- **Global advanced mode vs local disclosure.** Logic tried a global switch and removed it in version 12 [V]; everyone else discloses per panel.
- **Help placement.** Ableton, Bitwig and FL dedicate permanent screen area to hover help; Pro Tools and REAPER rely on tooltips and manuals.

For Live Room, the product (one band, one room, live playing then recording) matches the **linear model** for the Studio tab. The band "takes" concept maps onto take lanes/comping rather than onto a clip launcher.

### (c) The most important UX patterns a new DAW must have to feel professional, ranked

1. **Sample-accurate, always-moving feedback**: playhead, meters and counters update smoothly (60 fps) and never stall while the UI is busy. Nothing else matters if this is missing.
2. **Complete, deep undo/redo**, including mixer and plug-in moves, with a visible history.
3. **Direct manipulation of clips with a smart pointer**: move, trim, fade, gain, split by zone on the clip, no tool switch needed; a palette or number keys for the rest.
4. **Snap with adaptive grid and a hold-to-bypass modifier.**
5. **Single-key panel toggles and Space for transport**, with a consistent, user-editable shortcut map.
6. **Track headers that reflow with height** and keep M / S / arm / meter visible at every size.
7. **Standard strip anatomy and standard semantic colours** (red arm/clip, yellow solo, green signal) identical in header, mixer and inspector.
8. **Faders and meters done properly**: dB-law fader, typed entry, reset gesture, fine-adjust modifier, peak hold, sticky clip light, peak+RMS, consistent scale across strips.
9. **Zoom and navigation fluency**: scroll-wheel and pinch zoom centred on the pointer, zoom to selection (Ableton Z / X [V]), fit project (H / W [V]), independent track-height zoom.
10. **Right-click context menus everywhere and consistent modifier-drag grammar** (Alt copy, Shift fine/constrain, Cmd add-to-selection, double-click reset/open).
11. **Loop/cycle brace and punch range edited directly in the ruler**; "loop to selection" in one key.
12. **Recording workflow**: arm, input monitor mode, count-in, metronome, loop recording into take lanes, swipe comping, automatic crossfades.
13. **Inspector/channel view for the selected track**: the full strip and track settings beside the arrange view, so the mixer need not be open.
14. **Insert slot handling**: drag reorder, drag/Alt-drag between tracks, per-slot bypass, chain presets, plug-in window header with bypass/preset/compare.
15. **Drag and drop from browser and OS** to timeline, header and strip, with sensible auto-create-track behaviour and tempo matching.
16. **Automation lanes** with breakpoint editing and Read/Touch/Latch/Write.
17. **Piano roll with velocity lane, scale highlight/fold, drum-name rows.**
18. **Folders and buses**: collapsible folders with overview, group solo/mute logic, half-lit indicators for inherited state, pinned returns and master.
19. **Ambient hover help line** that also shows modifier actions (Bitwig model) and the live value during a drag (FL model).
20. **Collapsible mixer sections and narrow strips**, plus a channel visibility filter, so one layout works from 4 to 100 tracks.
21. **Editable numeric fields everywhere** (drag to change, double-click to type), tabular numerals.
22. **Markers/locators and an arrangement overview** for navigation.
23. **Templates and a start page**; a first-run lesson set that can be dismissed and reopened.
24. **GUI scaling and at least one light and one dark theme.**
25. **State persistence**: the window layout, zoom, panel sizes and selection return exactly as left, per project.

### (d) Visual-design traits to borrow, and to avoid

Borrow:

- **Flush panel layout with 1 px separators.** Remove all card gaps, shadows and outer padding. Panels share edges and are resized at the divider.
- **Neutral grey ramp of 5-6 steps** for background, panel, control, control-hover, border, text. No hue in the chrome (or a barely perceptible warm or cool bias, as in Live 12's tone variants).
- **Semantic colour only**: red arm/record/clip, yellow or amber solo, green signal/play, one cool hue for selection and loop. The existing orange accent should become one of these roles (for example mute or automation, as in Pro Tools) or go; it should not be a general-purpose highlight.
- **Track colour as the main source of colour**: stripe in the header, clip fill, strip name plate. A curated palette of roughly 16-24 mid-saturation colours that all work with both white and black text.
- **Small square toggles with letters** (M, S, R/dot, I), about 18-20 px, 2 px gap, filled when on.
- **Tight rows**: about 22 px minimum track row, about 18 px insert slot rows, about 30-36 px toolbar. Verify against screenshots.
- **One typeface, 2-3 sizes** (about 11, 12, 13 px), sentence case, normal tracking; a tabular or monospaced-digit face for counters, dB and time; the transport counter as the single large type element.
- **Radius 2-3 px at most** on buttons, clips and fields; 0 on panels.
- **Functional skeuomorphism only**: real fader caps on a slot with a dB scale, arc-indicator knobs, segmented or smooth meters. Flat everything else.
- **Status/hint line** at the bottom edge for hover help and live values.
- **Waveforms and meters as the visual identity**: crisp filled waveforms in the clip colour, meters in every header and strip.
- **Disclosure by section headers and height**, with small chevrons, rather than by separate "simple" and "advanced" screens.
- **Selected-state clarity**: lighter header for the selected track, bright outline for selected clips, translucent band for time selection.

Avoid:

- Rounded cards floating on a darker background, drop shadows, glassy or gradient panels.
- Pill buttons and large text buttons for frequent actions.
- A single brand accent applied to buttons, sliders, tabs and highlights alike.
- Uppercase letter-spaced section captions on every panel. Reserve capitals for at most the three top-level view names.
- Generous padding and oversized hit targets on a desktop, pointer-driven tool. (The phone companion is a separate case.)
- Pure black backgrounds with neon accents, and tinted navy/purple "AI dashboard" darks.
- Hidden-until-hover controls for primary functions; controls should be visible and help should appear on hover.
- Decorative icons for things that have a standard letter or symbol.
- Animated transitions on panel open/close longer than about 100 ms; DAWs switch panels instantly.
- Modal dialogs for routine work (adding a track, naming, choosing inputs); use inline fields and popovers.
- Proportional digits in counters and dB readouts (they jitter).
- Heavy photoreal skeuomorphism (wood, brushed metal, screws); it dates the product and wastes space.

### Notes specific to Live Room

- The three tabs (Stage, Mixer, Studio) parallel Bitwig's ARRANGE / MIX / EDIT view words and Ableton's two views: a small number of full-window views over one set of tracks, switched by one key each. That is an accepted pro pattern; keep the transport and status line constant across all three.
- The per-player monitor mixes correspond to **cue mixes/cue sends** (Cubase Cue rack, Studio One Cue Mix section in the Channel Editor [V names]). Using that vocabulary and that strip position will make the feature legible to experienced users.
- Band "takes" should look and behave like take lanes with comping (section 5), since that is where every user's expectation for takes comes from.
- Recording a band means many armed tracks at once: arm, input meters and clip lights must be readable from a distance, which argues for wider meters and a "big meters" option like Bitwig's.

---

## Open items to verify on real installs or screenshots

1. All pixel sizes in section 6 (row heights, control sizes, font sizes, strip widths).
2. The mute/solo/monitor colour table in section 3, per DAW and per theme.
3. Fader maximums and printed dB marks per DAW.
4. Pro Tools: Mix-strip order, track header control order, F-key to tool mapping, Cmd+= and Transport shortcuts, track height names.
5. Logic: control bar layout and LCD modes, current track header control order and colours, I/D/F panel keys, current meter colours.
6. Cubase: zone key commands, tool number keys, track control colours, position of the Transport Bar, status/info/overview lines (the overview page returned 403).
7. Studio One: Bend/Listen number keys, Browser key (one source said F7 instead of F5), track header layout.
8. REAPER: default positions of transport and master strip, default-theme button look.
9. Meter ballistics (fall rates) for any DAW.
10. Comping details for Cubase, Studio One and REAPER.

---

## Sources

Official manuals and vendor pages read in this research:

- Ableton Live 12 manual: Live Concepts https://www.ableton.com/en/live-manual/12/live-concepts/ ; Arrangement View https://www.ableton.com/en/live-manual/12/arrangement-view/ ; Mixing https://www.ableton.com/en/live-manual/12/mixing/ ; Editing MIDI https://www.ableton.com/en/live-manual/12/editing-midi/ ; First Steps https://www.ableton.com/en/live-manual/12/first-steps/
- FL Studio online manual: Toolbar panels https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/toolbar_panels.htm ; Mixer https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/mixer.htm ; Piano roll https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/pianoroll.htm ; Playlist https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/playlist.htm
- Bitwig Studio user guide: Anatomy of the window https://www.bitwig.com/userguide/latest/anatomy_of_the_bitwig_studio_window/ ; The Window Footer https://www.bitwig.com/userguide/latest/the_window_footer/ ; The Arrange View and Tracks https://www.bitwig.com/userguide/latest/the_arrange_view_and_tracks/ ; The Mix View https://www.bitwig.com/userguide/latest/the_mix_view/
- Steinberg: Cubase Pro 15 Project Window Toolbar https://www.steinberg.help/r/cubase-pro/15.0/en/cubase_nuendo/topics/project_window/project_window_toolbar_r.html ; Cubase Pro 13 Track Controls https://www.steinberg.help/r/cubase-pro/13.0/en/cubase_nuendo/topics/tracks_about/tracks_about_track_controls_r.html (search summary) ; Project window zone pages (search summaries) ; Channel Settings https://steinberg.help/cubase_artist/v12/en/cubase_nuendo/topics/mixconsole/mixconsole_using_channel_settings_c.html (search summary)
- Apple Logic Pro help: Channel strip controls https://help.apple.com/logicpro/mac/10.2.1/en.lproj/lgcpbc219210.html ; Level meters https://help.apple.com/logicpro/mac/10.2.1/en.lproj/lgcp8e96d97b.html ; Track header overview https://help.apple.com/logicpro/mac/10.4.5/en.lproj/lgcpe53c68af.html ; Key commands table https://help.apple.com/logicpro/mac/10.2.1/en.lproj/lgcp02bf31b6.html (search summary) ; Quick Help https://help.apple.com/logicpro/mac/10.2.1/en.lproj/lgcpa0902aeb.html (search summary)
- Fender Studio Pro (Studio One) manual: Arrange View Mouse Tools https://fenderstudiopromanual.fender.com/en/Content/Editing_Topics/Arrange_View_Mouse_Tools.htm ; The Console https://fenderstudiopromanual.fender.com/en/Content/Mixing_Topics/The_Console.htm ; Channel Overview and Editor https://fenderstudiopromanual.fender.com/en/Content/Mixing_Topics/Channel%20Overview%20and%20Editor.htm ; Events https://fenderstudiopromanual.fender.com/en/Content/Editing_Topics/Events.htm
- REAPER: WALTER theme reference https://www.reaper.fm/sdk/walter/walter.php ; Quick Start guide and Cockos wiki pages on Transport, Main Window Toolbar and Mixer Control Panel (search summaries; the wiki itself redirected)
- Avid: Edit modes https://www.avid.com/pro-tools/user-guide/edit-modes ; Smart tool https://www.avid.com/pro-tools/user-guide/smart-tool ; Mix window https://www.avid.com/pro-tools/user-guide/mix-window (all via search summaries only; direct fetch returned 403)

Secondary sources:

- Sound On Sound: Pro Tools metering options https://www.soundonsound.com/techniques/pro-tools-metering-options ; Using Studio One's mixing console https://www.soundonsound.com/techniques/using-studio-ones-mixing-console ; Studio One shortcuts https://www.soundonsound.com/techniques/studio-one-shortcuts-efficient-workflows ; Pro Tools Smart Tool https://www.soundonsound.com/techniques/pro-tools-editing-smart-tool ; Ableton Live 10 review https://www.soundonsound.com/reviews/ableton-live-10
- Pro Tools accessibility guide, chapter 3 Basic Controls https://ptaccess.github.io/chapter03
- Berklee: Complete Features in Logic https://online.berklee.edu/help/en_US/logic/1617594-how-to-turn-on-complete-features-in-logic-pro ; The Tools of Pro Tools https://library.berklee.edu/node/336539
- Emerson College: What's in the Mix Window https://support.emerson.edu/hc/en-us/articles/21708868557979-What-s-in-the-Mix-Window (search summary)
- CDM on Live 12 themes https://cdm.link/2024/05/makeover-live-12-themes/ ; Letters from Sweden, Ableton Sans https://lettersfromsweden.se/ableton
- UX Collective, skeuomorphism in music production UI https://uxdesign.cc/why-is-skeuomorphism-hard-to-die-in-music-production-interface-design-a634efa3e089
- reaper.blog, the Track Control Panel https://reaper.blog/2012/10/reaper-101-the-track-control-panel
- Apple Community thread on Logic Pro 12 removing the Advanced pane https://discussions.apple.com/thread/256269832
