# Live Room: audit of the current interface

Date: 2026-12-06. Read-only audit: nothing was built, launched or changed.

**Evidence used.** Six screenshots in `Design/current/` (2560x1600, i.e. a 1280x800 pt window at 2x, which is also the app's default size, `MainComponent.cpp` `setSize (1280, 800)`), and the source under `Source/` and `Assets/remote.html`.

**Seen vs inferred.** I saw rendered: Stage (nobody selected), Mixer tab (Main mix), Studio arrange, Studio with song mixer, Studio settings sheet, Export sheet. Everything else is reconstructed from code and marked *(from code)*: the member strip, the transport drop-down, all popup menus, Audio Settings, Room and Phones, MIDI Monitor, Hi-hat Pedal, Drum Notes, the piano roll, take lanes, automation lanes, the Studio empty state, the notice strip, and the whole phone remote. Sizes for those are from layout constants, not pixels.

---

## 1. Inventory

### 1.1 Window shell and top bar (on every tab)

Native macOS title bar; minimum size 1240x660 (`Main.cpp:1087`). **There is no application menu bar** (no `MenuBarModel` anywhere), so there is no File / Edit / View / Help, no list of shortcuts, no Undo menu item.

Top bar, 54 pt high (`MainComponent::topBarHeight`), fill `ui::card`, left to right:

| Item | What it is | Notes |
|---|---|---|
| Logo + "LIVE ROOM" | 28 pt drawn mark, 12.5 pt bold, kerning 0.16 | Decoration only |
| Stage / Mixer / Studio | Three `tab`-style buttons, 66 pt each, in one sunk slot | The only navigation |
| Add Member | `primary` (solid amber) button, 106 pt | Opens a popup: Saved members, New member (Drums, Guitar electric/acoustic, Bass, Keys, Vocals...), Forget a saved member |
| Record Band + INTO song | One 244x38 pt custom control (`RecordBandControl`): left 134 pt is the record press, right part shows "INTO / song name" with a chevron | Right part opens "Record into" menu: every song, "New song..." (inline text field). While recording it shows clock, take name, song. Ignores presses for 1 s after a change |
| Device read-out | Device name (11 pt medium) over "48.0 kHz · 512 samples · ~50.2 ms" (10.5 pt dim) | Not clickable. Also used for passing notices and plugin-scan progress |
| MASTER | Caption, horizontal slider with amber fill and round thumb, 2 px output meter under it, "0.0 dB" text box, LIMIT light | |
| Gear | Icon button | Popup menu: Audio Settings..., Second Audio Input >, Room and Phones..., **Recording**: Also record a separate file for each member, Show recordings in Finder; **Advanced**: Allow any plugin on guitars, basses and vocals; **Troubleshooting**: Rescan Plugins, MIDI Monitor... |

Notice strip *(from code)*: when the Studio has a message, a 34 pt brown strip (`0xff3b2c14`) appears under the top bar on every tab with a warning icon, the text and a "Dismiss" ghost button.

Second bar, 40 pt (`SetlistBar::height`), **Stage and Mixer only**:

- Transport button (190x28, sunk read-out): light, caption TRANSPORT / PLAYING / RECORDING, tempo "120 BPM", chevron. Opens the transport panel.
- SETLIST caption, then one chip per scene (number + name; the current one solid amber), or the sentence "No scenes yet. Set the band up for a song, then press Save Scene."
- Save Scene (ghost), previous / next arrows.
- Chip: click recalls, double-click renames, right-click: Update with the band as it is now, Rename, Move earlier, Move later, Delete scene.

Transport panel *(from code; `TransportControls`, a 336x150 call-out)*: Play/Stop (turns green), Record (turns red, shows a clock; right-click: "Also record a separate file for each member", "Show recordings in Finder"), TEMPO inc/dec box + Tap, TIME signature menu (n/4), beat lights, Click pill.

Keys on Stage and Mixer: Space = play/stop the click transport; Left/Right or PageUp/PageDown = previous/next scene. Nothing else.

### 1.2 Stage

- Room picture: a rendered 3D room with instrument sprites, amps on a back line, rugs. Fills everything between the bars and the bottom strip.
- Per member: sprite(s), a faint rounded "mat" (radius 10) under their gear, and a name plate (dark, radius 8, 38 pt high): name (12.5 bold), plugin name + " · muted" (10.5), and a 2 px level line along the plate's bottom edge.
- Interactions: click = select (amber ring on mat and plate); drag = move; drag an amp along the back wall; double-click = open the plugin window (or the plugin menu when none); right-click = plugin menu *(from code)*: Plugin for X (matching plugins, Other plugins, No plugin, Rescan plugins), Open plugin window, Drum Notes and Learn... (Superior Drummer members), Add/Remove microphone, Save X, Remove X.
- Empty state *(from code)*: dark card "The stage is empty / Use Add Member to bring in a drummer, guitarist or anyone else in the band."
- Bottom strip with nobody selected: one centred sentence, "Click a band member to choose their plugin, input and volume. Drag them to rearrange the room." (about 106 pt of height for one line of text in the screenshot).

### 1.3 Member panel (the bottom strip with a member selected) *(from code)*

`MemberStrip` / `RigRow`: one 58 pt row for the member's main instrument with column captions, plus a 38 pt row per attachment (microphone, second instrument, audio source). Columns, left to right:

Live/Off pill · MEMBER (name, click to rename) · INSTRUMENT (name, click to rename) · AMP menu (only Archetype Nolly and Tone King) · PLUGIN menu · Open Plugin · INPUT menu (submenus: the interface's inputs and stereo pairs, second input, MIDI devices) · MIDI tools (MIDI instruments: MIDI Monitor..., Hi-hat Pedal...) · VOLUME slider with text box · Mute (red when on) · Save · Add... · Remove (danger outline on the main row).

Add... menu: Microphone, Audio source (tablet, phone, player), Electric guitar, Acoustic guitar, other instrument types.

There is no pan, no meter beyond the plate's 2 px line, no monitor-mix control, no gain/trim, no tuner, no phantom/input level here.

### 1.4 Mixer tab

- Left list, 180 pt: MIXES caption; "Main mix" then one row per member (`nav` style, amber bar on the current one).
- Heading: "Main mix" (15 bold) + sentence "What goes to the main outputs and into recordings." / "X's mix" + "What X hears. Changes here affect nobody else's mix." Optional tinted notice box at the right ("This mix is off...", "Shares its output with ...").
- One `FaderStrip` per instrument/microphone: card (radius 8), name, instrument, optional MUTED / STANDBY tag (pill, radius 7.5), full-height fader with scale +12...-60, 6 px meter, dB text box, Mute button (main mix only; solid red when on).
- Right: the mix's own strip ("Main / Mix level", amber outline), OUTPUT menu (output pairs or Off), and for a personal mix a Click tick box *(from code)*.
- Empty state *(from code)*: "Add band members on the Stage tab and they will appear here."
- No pan, solo, EQ, sends, inserts, groups, or channel input here. No keyboard shortcuts of its own.

### 1.5 Studio

Takes everything under the top bar. Rows, top to bottom:

1. **Song tabs** (34 pt, `SongTabs`): one tab per open song with a green dot and an amber top line on the current one, a close cross *(on hover, from code)*, "+" (new song, inline name field), a chevron menu "Open a song again". Right-click a tab: Rename..., Put this tab away (the song is kept), Show its files in Finder.
2. **Transport bar** (52 pt, `TransportBar`): Back to start (Return), Play (Space), Record (R) · position display with four cells BAR / TIME / TEMPO / METER (tempo: drag or double-click; meter: click for a menu) · Loop (L), Punch, Click (K), Count-in menu (None, 1, 2... bars) · right side: Snap (N), Grid menu ("Beat"...), Split tool (T), Follow playhead (F), Export (Cmd-E).
3. **Track column header** (30 pt): TRACKS caption, gear (Studio settings), "+ Track".
   "+ Track" menu: Record a band member (tick list of members), Empty track: Audio track / MIDI track / New folder, Mixing: Bus (tracks play into it, or send to it) / Master track (everything passes through it).
4. **Ruler** (30 pt): bar numbers only. Drag = loop range; Alt-drag = punch range; right-click *(from code)*: Loop on/off, Set loop to selection, Record only inside the punch range, Set punch range to the loop / selection, Clear punch range, Add a marker at..., Rename this marker..., Delete this marker.
5. **Track headers** (256 pt wide, 80 pt high by default) and **lanes**.
6. **Status line** (24 pt): last action or next undo at the left ("Undo: Add tracks for Mason - Drums"), "All changes saved", Mixer button (X), HEIGHT - +, WIDTH fit - +.

**Track header** (`TrackHeader`): 4 px colour bar; name (double-click to rename); optional FX button (lit amber box when the track has effects); takes icon (only when takes exist); automation icon (menu: Volume, Pan); kind chip WET / DRY / MIDI / BUS / MAIN / OUT (a label, not a control); a sentence ("Audio track", "Bus: tracks play into it", "Everything passes through it", "Mason's sound as it was recorded", "Plays Mason's kit as it is set now"); R, M, S buttons (24x22); an unlabelled volume slider and an unlabelled pan slider; a 5 px meter at the right edge. Armed tracks get a red wash. Folder headers have an open triangle, M, S and, for the band folder, a take chooser with previous/next. Drag a header to reorder.

Track right-click menu *(from code)*: Rename..., Colour >, Effects..., Output: main mix / bus >, Sends (n) > (each bus > Off or a fixed list of dB levels), Separate outputs > (multi-output plugins), Move up, Move down, Delete track / Delete folder...

FX menu *(from code)*: numbered chain, each with Open..., Turn on/off, Move earlier, Move later, Remove; Add effect > (installed plugins by maker, "Built into macOS").

**Lanes** (`Lanes.cpp`): clips with a title strip, waveform or notes, fade handles (the white dots on the selected clip), a clip-gain read-out. Drag to move, Alt-drag to copy, edges to trim, Shift to bypass snap, rubber band to select, double-click an empty lane to move the playhead, double-click a MIDI clip to open the piano roll. Clip right-click: Split at..., Duplicate, Mute/Unmute, Rename..., Clip gain > (Louder by 1 dB, Quieter by 1 dB, Back to 0 dB), Remove fades, Takes >, Loop the selection, Zoom to the selection, Delete. Empty-lane right-click: Move the playhead to..., Select all clips, Split tool, Snap to the grid, Zoom to fit everything. Take lanes: drag across a take to choose it for that stretch; right-click: Use this take throughout, Name this take..., Delete this take, Flatten: keep only what is heard, Hide the take lanes. Automation lanes: click to add points, drag, Alt- or right-click a point to remove *(from code)*.

**Song mixer pane** (toggle with the Mixer button or X; `StudioMixer.cpp`, strips 92 pt wide): SONG MIXER caption, close cross; per track: colour top line, name, FX caption with the effect names (click for the FX menu), "-> Main mix" (output menu), "send Reverb" / "no sends", pan slider, fader (no scale), meter (no scale), dB value, M, S.

**Piano roll** *(from code; `PianoRoll`)*: lower pane, 220-460 pt. Strip with PIANO ROLL caption, clip name, Quantise (Q), Strength menu (percentages), Fold (drum kits: only the drums the clip plays), Close. Key column (note names or drum names), note grid, VELOCITY lane (62 pt), named event lanes (20 pt each, e.g. hi-hat pedal). Cmd-click to draw a note, drag to move, edge to resize, Alt-drag to copy, Shift for no snap; arrows nudge (Shift = octave), Delete, Cmd-A, Cmd-D, Q, Escape closes.

**Sheets** (dimmed view, centred card with shadow): 
- Studio settings: COLOUR TRACKS BY Instrument / Player / Each track's own; COLOUR SCHEME list of six palettes with swatches; Done.
- Export: RANGE Whole project / Loop range; "Also a separate file for each track (stems)"; SAVE IN path + Choose...; Cancel / Export; progress "Rendering n%" and a reveal button *(from code)*. No format, bit depth, sample rate, normalise or tail options.

**Empty state** *(from code)*: "Nothing recorded yet" (20 pt bold), a sentence pointing at Record Band, one arm button per member, an "Empty" track button.

**Studio keys** (`StudioView::keyPressed`): Space play/stop, Return to start, R record, L loop, K click, N snap, T split tool, F follow, X song mixer, M mute selected clips, Z zoom to selection, Shift-Z zoom to fit, `,` / `.` previous/next marker, Left/Right step a beat (Shift = a bar), Delete, Escape (cancel drag, leave split tool, deselect), Cmd-Z / Shift-Cmd-Z, Cmd-D duplicate, Cmd-T split at playhead, Cmd-A, Cmd-E export, Cmd-= / Cmd-- zoom. Wheel: Cmd = zoom width, Cmd-Alt = zoom height, Shift = scroll sideways.

### 1.6 Settings and utility windows *(all from code)*

- Audio Settings: JUCE's stock `AudioDeviceSelectorComponent` in a native 520x480 dialog. It is not drawn in the app's style beyond the typeface.
- Room and Phones (`RemotePanel`, call-out): QR code, address, "This room" name field, "Show this room in the list on phones" tick, password field + Remove.
- MIDI Monitor: text list, hint sentence, Clear, Copy.
- Hi-hat Pedal: pedal bar (OPEN / CLOSED), a 20-second rolling plot with a legend, verdict line, hint, Pause / Clear / Copy.
- Drum Notes (`DrumNotesPanel`): list of kit pieces (34 pt rows), per articulation rows with note boxes, Learn / Learn choke / Clear, "Last heard" line, a long hint paragraph.

### 1.7 Phone remote (`Assets/remote.html`) *(from code)*

Single-column web page, max width 560 px, system font at 16 px.

- Lock screen (password) when the room has one.
- "Who are you?": one large row per member with a "more" button (save/remove), "The band" section with a Record entry, "Other rooms on this network", add-someone controls.
- Person screen: name (tap to rename), "Not X?" button; **My sound** (each instrument: plugin view entry, presets, live/standby); **What I hear** ("My mix": Click toggle, "Plays from" output chooser, warning when shared or off, Overall level fader, one fader per source).
- Plugin screens drawn as hardware: Tone King and Nolly amps (knobs, switches, stomp boxes with foot switches), Mantra (vocals, EQ graph, key and scale pickers), Darkglass (bass, EQ), Superior Drummer (the kit from above, tap a piece for its level, articulations, pad notes, pedal positions, kit choices), a window view that mirrors a plugin's own window.
- Record screen: song, takes, Record / Stop, count-in state, lost-contact messages, Dismiss.

The remote shares the palette variables exactly (`--bg:#15171c; --card:#20232b; --line:#30343f; --text:#e9e6df; --dim:#8d919c; --accent:#e8a33d; --red:#d9534a; --green:#5fbf77`) but uses larger radii (10-16 px), 44 px touch targets, and switches the accent to cyan `#3fb6f0` on the Superior Drummer screen.

---

## 2. The design system as it is

### 2.1 Where it lives

- `Source/MainComponent.h`, `namespace ui`: palette, type scale, three layout constants, style names.
- `Source/Main.cpp`, `struct BandLook : LookAndFeel_V4`: draws every button, toggle, combo box, label, text editor, slider, popup menu and call-out.
- `Source/Studio/StudioLook.h`, `namespace studio::look` and `studio::icons`, `class IconButton`: Studio additions.
- Many one-off colours and radii are written inline in paint code (listed below).

### 2.2 Colour

```
ui::background 0xff15171c   window
ui::panel      0xff1b1e24   bars, bottom strip
ui::card       0xff20232b   top bar, mixer strips, menus, call-outs
ui::control    0xff2a2e38   resting fill of buttons and menus
ui::well       0xff0e1014   slider tracks, meters, fields
ui::line       0xff30343f   hairlines
ui::accent     0xffe8a33d   amber
ui::text       0xffe9e6df   warm off-white
ui::dimText    0xff8d919c
ui::red        0xffd9534a
ui::green      0xff5fbf77
ui::onAccent   0xff1a1206
studio::look::lanes    0xff13151a
studio::look::gridBar  0x16ffffff, gridBeat 0x09ffffff
studio::look::playhead 0xfff4f1ea
studio::look::mutedLit 0xffc4c8d2
```

Inline extras: selected tab and "quiet" lit button `0xff383d4a`; danger text and MUTED tag text `0xffee857d`; playing button `0xff2f6b46`; logo dot `0xffe5533d`; notice strip `0xff3b2c14` with text `0xfff3dcae`; plate subtitle `0xffa9adb7`; plate error `0xffff8a7d`; fader cap `0xffdcd9d2`; `meterAmber` for the meter's middle zone. Track colours come from six user-selectable schemes (Studio settings).

All five surface greys sit within about 8% lightness of each other and share one blue-grey hue. Separation is done with 1 px black or 5-8% white hairlines.

### 2.3 Type

One face, hard-coded: `Font (FontOptions().withName ("Helvetica Neue")...)`, weights Regular / Medium / Bold. The phone uses `-apple-system` instead, so the two already differ.

```
title    15.0 bold
heading  12.5 bold
strong   12.0 medium     (every button)
body     12.0 regular
small    10.5 regular
caption   9.0 bold, kerning 0.09, always upper case
```

Off-scale sizes in use: 20 bold and 13 (Studio empty state), 13.5 bold (song tab), 12.5 bold kerning 0.16 (LIVE ROOM), 11 medium (device name), 10.5 bold (chip numbers, narrow IconButtons), 8.0 medium (fader scale). No monospaced or tabular numeral face for time, tempo or dB read-outs.

### 2.4 Shape, size, spacing

```
ui::corner        = 5.0f   "corner radius of every control"
ui::controlHeight = 28     "height of every button, menu and field"
ui::gap           = 8
topBarHeight 54 · SetlistBar::height 40 · SongTabs::height 34
look::barHeight 52 · rulerHeight 30 · statusHeight 24 · headerWidth 256 · scrollBarSize 12
TrackHeader mainHeight 80 · mixer list width 180 · StudioMixer stripWidth 92
RigRow mainHeight 58 / extraHeight 38
popup menu row >= 26 · slider thumb radius 8 (14 px round thumb, 26x14 fader cap)
```

Radii actually drawn: 5 (controls), 4 (tick box, menu highlight, fader cap), 3 (track kind chip, clip corners), 2 (slider tracks), 7.5 (MUTED tag, a true pill), 8 (mixer strip cards, name plates, sheets), 10 (floor mats, empty-stage card). So "one radius" is the stated rule but six are in use. Buttons are rounded rectangles, not pills; only the status tags are pills.

Exceptions to the 28 pt rule: Record Band is 38 pt; tabs 32; Studio header buttons 22; R/M/S 24x22; status-line buttons 18-20; transport panel Play/Record 34.

### 2.5 Button styles (`ui::setStyle`, drawn in `BandLook`)

- default: `control` fill + 8% white outline.
- `primary`: solid amber, dark text (Add Member, Export, Done).
- `ghost` / `danger` / `previous` / `next`: outline only.
- `tab`: raised `0xff383d4a` when current. `nav`: `control` fill + 3x14 amber bar.
- `transport`: sunk read-out with a state-coloured outline. `gear`: icon only.
- `play` / `record`: default plus a drawn symbol.
- Toggles `pill` (amber when on), `mute` (red when on), `live` (amber, text Live/Off); default toggle is a 16 px tick box.
- Studio `IconButton`: flat; `outlined`, `quiet` (raised grey with amber icon), `lit` colour per button.

### 2.6 How state is coloured

| State | Stage / Mixer | Studio |
|---|---|---|
| Selected | amber ring / amber outline / amber nav bar | amber top line on song tab; clip handles |
| Primary action | solid amber | solid amber |
| Toggle on | solid amber (pill) | solid amber, or grey with amber icon (quiet) |
| Mute | **solid red** button, red-tinted MUTED tag | **pale grey** `mutedLit` |
| Solo | none exists | amber (the default `lit`) |
| Armed | none | solid red R + 7% red wash on the row |
| Recording | red outline on Transport read-out; red Record Band | red record icon; red "Recording" clip |
| Playing | green outline and light; green Play button | play icon swaps to stop |
| Meter | green to 85%, amber to 97%, red above | same |
| Problem | red or amber tinted box; brown notice strip | status-line sentence |

Amber therefore means: brand, primary action, selection, toggle on, solo, beat one, a hint ("Double-click to choose a plugin"), a warning tint, and the fill of every fader and slider. Red means mute on two tabs and record-arm on the third.

---

## 3. Why it reads as generic or "AI-made"

Named traits, with where to see them. Some of the examples in the brief are not accurate for this app and I say so.

1. **The blue-grey dark dashboard palette with one warm accent.** `#15171c / #1b1e24 / #20232b / #2a2e38` plus `#e8a33d` is the default look of generated dark UIs. Nothing in the chrome says "audio": no hardware cues, no density, no instrument colour outside the Studio lanes. Every screenshot's top 100 pt.
2. **One accent doing nine jobs** (section 2.6). In `studio-mixer.png` the Mixer toggle, Snap, Follow and the FX badge are all amber at once; in `mixer-tab.png` amber is the fader fill, the nav bar, Add Member and the Main strip's outline.
3. **Everything in a rounded card with a hairline.** Each mixer channel is its own floating card with gaps between (`FaderStrip::paint`, radius 8). Real consoles are contiguous strips divided by lines. Name plates, mats, sheets, notice boxes, position display: all rounded boxes.
4. **Letter-spaced upper-case micro captions everywhere**: TRANSPORT, SETLIST, INTO, MASTER, LIMIT, MIXES, OUTPUT, TRACKS, BAR, TIME, TEMPO, METER, HEIGHT, WIDTH, SONG MIXER, RANGE, SAVE IN, COLOUR TRACKS BY, plus the wordmark LIVE ROOM. `ui::caption()` and `look::drawCaption`.
5. **Explanatory sentences as permanent furniture.** "What goes to the main outputs and into recordings." "No scenes yet. Set the band up for a song, then press Save Scene." "Click a band member to choose their plugin, input and volume. Drag them to rearrange the room." "Bus: tracks play into it." "Everything passes through it." "Mason's sound as it was recorded." Menu items in the same voice: "Bus (tracks play into it, or send to it)", "Put this tab away (the song is kept)". Helpful once; after that they are noise in the place where status or controls should be, and they mark the app as written by a narrator rather than designed.
6. **Low density, large empty regions.** `mixer-tab.png`: six strips occupy 52% of the width, a blank area about 540 px wide separates them from Main; each strip spends about 1,170 px of height on one fader. `stage.png`: the bottom strip is about 106 pt for one sentence. `studio-mixer.png`: eight strips, right 42% empty. `studio.png`: 80 pt per track shows seven tracks in an 800 pt window.
7. **A bright photoreal 3D room inside flat dark chrome.** `stage.png`. The picture is warm, lit and detailed; the bars around it are flat blue-grey with system-like buttons. The two do not share a material, a light or a palette, and the dark name plates sit on the floor like tooltips. It looks like a game screenshot pasted into an admin panel.
8. **A filled amber call-to-action in the top bar** ("Add Member") beside an oversized outlined "Record Band" with a red dot: the SaaS header pattern (primary CTA + secondary CTA), not a tool's toolbar.
9. **Generic system type.** Helvetica Neue at 12 pt medium for every button; no numeric face. The transport display (`BAR 1.1 / TIME 0:00.0`) is bold Helvetica in a rounded box, which reads as a web stat card rather than a counter.
10. **Home-drawn rounded icons** (`studio::icons`, 16 px, 1.3-1.5 stroke, rounded caps). Loop, punch, metronome, magnet, scissors, follow are fine individually but have no labels and no shared grid weight with the 12 pt text; the two gears are two different drawings (`Main.cpp:155` and `StudioLook.h:220`).
11. **Soft drop shadows and dimmed-backdrop modals** for the sheets (`StudioView::Sheet::paint`: six stacked 5% black rounded rectangles) and call-outs (`drawCallOutBoxBackground`).
12. **Uniform visual weight.** Record, Export, Add Member, Save Scene, Mute and Snap all look like the same kind of object at the same size. There is no difference between a transport control, a mode toggle, a navigation item and a destructive action other than colour.

Not accurate for this app: "pill buttons" (buttons are 5 px rounded rectangles; only the MUTED/STANDBY tags and phone switches are pills), and "no zoom controls" (they exist, see 4.4).

---

## 4. Usability problems

Severity H / M / L. Hurts: B = beginner, E = experienced engineer.

### 4.1 Top bar and global vs local

| # | Problem | Sev | Hurts | Evidence |
|---|---|---|---|---|
| 1 | **Three different record functions with near-identical names.** Transport panel "Record" writes WAV files to a recordings folder (`engine.isRecording()`, tooltip "Record the band to WAV files"); "Record Band" records a band take into a Studio song (`studio.recordBand()`); the Studio's Record records armed tracks. Two of them also have their own "Also record a separate file for each member" setting, offered in two menus | H | both | `MainComponent.cpp:1209, 1290-1292, 2455-2520, 3292-3294`; `TransportBar.h:70` |
| 2 | **Two transports.** Top "TRANSPORT 120 BPM" (click and tempo for the live band) and the Studio transport bar (timeline). Space means "start the click" on Stage/Mixer and "play the song" in Studio. The Studio hides the first one, so the user never sees them side by side and cannot learn the relationship. Tempo appears to be copied between them in code (`Studio.cpp:431-550`) but is edited with two different controls | H | both | `MainComponent::keyPressed`, `resized` |
| 3 | **Stage-only actions are global.** "Add Member" is the brightest object on every tab, including the Studio, where it is irrelevant to editing | M | both | all screenshots |
| 4 | **"INTO Quiet 8856" duplicates the Studio's song tab** directly beneath it in every Studio screenshot; on Stage it is unexplained ("into" what?) | M | B | `studio.png` top-left |
| 5 | **Two gears.** Top-right gear opens a menu of app settings; the gear beside TRACKS opens "Studio settings", which holds only track colours. Neither is a settings window; audio setup is a stock JUCE dialog | M | both | `studio-settings.png`, `showSettingsMenu` |
| 6 | **Three masters.** MASTER slider in the top bar; "Main / Mix level" strip on the Mixer tab; a "Master" track (badge MAIN) in the Studio; outputs called "Main mix". A beginner cannot tell which one makes it louder; an engineer cannot tell the gain order | H | both | `mixer-tab.png` right, `studio.png` Master row |
| 7 | **Device read-out is passive and unjudged.** "MacBook Air Speakers · 512 samples · ~50.2 ms" is shown in the same quiet grey as a good setting. 50 ms is unplayable and the wrong device is selected, and nothing says so. Not clickable to fix | H | B | every screenshot, top right |
| 8 | **No CPU, dropout, disk-space or sample-rate-mismatch indicators** anywhere | M | E | no such code in `MainComponent` |
| 9 | **No application menu bar.** No File (new/open song), Edit (Undo), View, Help; shortcuts are only in tooltips | H | both | `Main.cpp` has no `MenuBarModel` |
| 10 | **Setlist bar is permanent chrome on the Mixer tab** and absent in Studio; "scenes" vs "songs" are two unrelated lists a band will think of as the same thing (the bar itself says "Set the band up for a song") | M | both | `SetlistBar`, `SongTabs` |

### 4.2 Duplicated or conflicting concepts

| # | Problem | Sev | Hurts | Evidence |
|---|---|---|---|---|
| 11 | **Two mixers, one word.** "Mixer" tab (live monitor and main mixes) and the Studio's "Mixer" button / SONG MIXER (playback of recorded tracks). They look different (cards vs strips), have different features (the live one lacks pan, solo, FX; the song one lacks scales and outputs) and nothing explains which signal each controls | H | both | `mixer-tab.png` vs `studio-mixer.png` |
| 12 | **Mute means two things and has two colours.** Stage/Mixer mute = "Silence this in every mix", solid red. Studio mute = playback mute, pale grey. Red in the Studio means armed | M | both | `BandLook::drawToggleButton`, `TrackHeader.cpp:150-153` |
| 13 | **Wet / dry / OUT / MAIN / BUS / MIDI chips look like buttons.** Same size and position as the FX button beside them but not clickable; the meaning is only in a tooltip | M | B | `TrackHeader::paint:552` |
| 14 | **Member / player / musician / band member / "who"** used interchangeably ("Add Member", "Record this player", "Whether this musician hears the click", "Colour tracks by Player", phone "Who are you?") | L | B | strings across `MainComponent.cpp`, `TrackHeader.cpp`, `remote.html` |
| 15 | **Take** means a whole-band recording ("Takes of the whole band") and a per-track alternative ("Takes of this part"); the code calls the second a "pass" | M | both | `TrackHeader.cpp:227`, `Lanes.cpp:966, 1530` |
| 16 | **Click / metronome**, **Transport / Play**, **Output / Plays from / Main outputs** vary between desktop and phone | L | B | `remote.html:1508`, `MixerPanel` |

### 4.3 Discoverability

| # | Problem | Sev | Hurts | Evidence |
|---|---|---|---|---|
| 17 | **Core Studio features exist only in right-click menus**: markers, punch range, clip gain, remove fades, comping commands, track colour, output routing, sends, effect order, delete track, separate plugin outputs | H | both | `Ruler.cpp:227-241`, `Lanes.cpp:1554-1616`, `TrackHeader.cpp:920-1012` |
| 18 | **Single-letter shortcuts with no reference**: R L K N T F X M Z `,` `.`; a stray keypress while the Studio has focus arms record or mutes clips | M | B | `StudioView::keyPressed` |
| 19 | **Stage interactions are invisible**: double-click for the plugin, right-click for the member menu, drag amps, the Live/Off switch for instruments. The only hint is one sentence that disappears when someone is selected | M | B | `RoomComponent`, `MemberStrip::paint` |
| 20 | **Scene management is right-click on a chip**; recording options are right-click on the Record button inside a drop-down | M | B | `SetlistBar::showChipMenu`, `TransportControls::mouseDown` |
| 21 | **Loop and punch ranges are set by dragging / Alt-dragging in a ruler that shows no handles** until one exists | M | both | `Ruler.cpp:145-161` |
| 22 | **Piano roll needs Cmd-click to add a note** *(from code, `PianoRoll.cpp:839`)*; there is no pencil tool or hint | M | both | |

### 4.4 Studio workspace

| # | Problem | Sev | Hurts | Evidence |
|---|---|---|---|---|
| 23 | **Track headers are tall and say little.** 256x80 pt each; two unlabelled sliders with no values (the value appears in the status line only while dragging, `a.say`), R/M/S with no legend, an automation glyph, a non-interactive chip, and a sentence. Seven tracks fit at the default size | H | both | `studio.png` |
| 24 | **Sends are a menu of fixed dB steps**, not a control; FX chains are nested popup menus with "Move earlier / Move later". No insert slots, no bypass buttons, no drag to reorder, no visible send levels | H | E | `TrackHeader.cpp:759-805, 856-877` |
| 25 | **No inspector.** Selecting a clip or track shows its properties nowhere; clip gain is +/-1 dB menu steps; fades have no numeric entry | M | E | `Lanes.cpp:1563-1567` |
| 26 | **No tool palette.** One hidden "Split tool" toggle; no pointer/pencil/eraser/range/fade tools, no visible current tool beyond a lit scissors | M | both | `TransportBar.h:74` |
| 27 | **No browser or library**: no way to see or drag in recordings, loops, files, plugins or presets; no import audio/MIDI command found | M | E | no such component in `Source/Studio/` |
| 28 | **Zoom and track-height controls are the smallest objects on screen**, at the far right of the status line (18-20 pt, captions HEIGHT / WIDTH). They exist, but nobody will find them | M | both | `studio.png` bottom right |
| 29 | **Ruler shows bars only**; time appears only in the transport display. No seconds/timecode ruler, no tempo or signature track, markers have no lane or list and are created from a context menu | M | E | `Ruler.cpp` |
| 30 | **Meters have no scale, no peak hold, no numeric peak, no clip latch** in the track headers (5 px) or the song mixer; the Mixer tab draws a -54...0 dB meter beside a +12...-60 fader scale, so the two do not line up and the meter looks like it is reading against the fader's ticks | M | E | `drawMeter`, `FaderStrip::paint:1645` |
| 31 | **No input-monitoring indicator and no input meter on an armed track**; arming is by member, not by input, and a non-member track's R is silently disabled | M | E | `TrackHeader::refresh` (`armButton.setEnabled`) |
| 32 | **Song mixer is a weaker copy of the headers** with half its width empty; the Master strip is not pinned to the right; strips have no scale, no arm, no input, no width control | M | E | `studio-mixer.png` |
| 33 | **Mixer pane and piano roll both claim the lower area** *(from code, `StudioView::resized`)*; at 800 pt with both open the lanes nearly vanish. No detachable or resizable panes | M | E | |
| 34 | **Export has no format choices** (file type, bit depth, sample rate, normalise, tail) and shows a truncated path | M | E | `studio-export.png` |
| 35 | **Status line mixes three things in one string**: next undo, last action, autosave state. "Undo: Add tracks for Mason - Drums" reads as a label, not a button, and there is no undo history | L | both | `studio.png` bottom left |
| 36 | **Chrome budget**: top bar 54 + tabs 34 + transport 52 + ruler 30 + status 24 = 194 pt, a quarter of an 800 pt window, before any track | M | both | constants in 2.4 |

### 4.5 Stage and Mixer tab

| # | Problem | Sev | Hurts | Evidence |
|---|---|---|---|---|
| 37 | **The Stage shows almost no live information.** Per member: a name, a plugin name, the word "muted" in grey, and a 2 px level line. No input level, no clip warning, no "no input chosen", no way to mute or set level without selecting and going to the strip | H | both | `stage.png`; `paintPlate` |
| 38 | **Two of three members are muted and the screen looks normal.** "· muted" is 10.5 pt grey text; on the Mixer tab the same state is five large red buttons | H | B | `stage.png` vs `mixer-tab.png` |
| 39 | **Member strip is one horizontal row of 12+ controls** *(from code)*: Live, name, instrument, amp, plugin, Open Plugin, input, MIDI tools, volume, Mute, Save, Add..., Remove. Remove (danger) sits beside Add and Save at the far right. At the 1240 pt minimum the volume slider gets what is left | M | both | `RigRow::resized` |
| 40 | **Mixer tab has no pan, solo, EQ, FX, groups or per-channel input**, and faders run to +12 dB with one sitting at +8.7 in the screenshot. For an engineer it is a volume list; for a beginner the 600 pt throw implies precision that is not needed | M | E | `mixer-tab.png` |
| 41 | **Personal mixes are hidden behind a left list** that looks like navigation; nothing shows that each member also controls theirs from a phone, or who is connected | M | both | `MixerPanel` |
| 42 | **Name plates cover the instruments** (Mason's plate over the kick drum, Yash's over the stands) and are the only dark objects in a bright picture | L | both | `stage.png` |

### 4.6 Onboarding, empty states, feedback

| # | Problem | Sev | Hurts | Evidence |
|---|---|---|---|---|
| 43 | **No first-run path.** A new user must discover: choose the interface (gear > Audio Settings), add members, choose an input and a plugin per member, set outputs per mix, connect phones (gear > Room and Phones). These live in four places and no screen sequences them | H | B | `showSettingsMenu`, `RigRow`, `MixerPanel` |
| 44 | **Empty states are sentences, not actions** (Stage, Mixer, setlist, song mixer). Only the Studio's has buttons *(from code)* | M | B | `MainComponent.cpp:265, 1483, 1924`, `StudioMixer.cpp:344` |
| 45 | **Feedback arrives in four places**: the device read-out area (notices, scan progress), the brown notice strip, the Studio status line, tinted boxes on the Mixer heading; plus the plate subtitle for plugin load errors. No single place to look, no history | M | both | `setStatus`, `noticeArea`, `Arrange::say`, `MixerPanel::paint` |
| 46 | **Refusals are terse status-line text** that vanishes: "Not while recording: stop first", "That take can't be renamed yet", "Select a clip to split it" | L | B | `Arrange.cpp:632, 716, 1319` |
| 47 | **Phones are invisible on the desktop**: the main way players set their own sound and mix is behind gear > "Room and Phones..."; no connected-phones indicator | M | both | `showPhones` |
| 48 | **No undo outside the Studio.** I found no undo for Stage or Mixer changes (removing a member, changing a plugin, overwriting a scene); Remove's tooltip tells the user to save first | M | both | no undo code in `MainComponent.cpp` |
| 49 | **Tooltips carry essential instructions** with a 700 ms delay (`TooltipWindow tooltips { this, 700 }`); several are two sentences long | L | B | throughout |
| 50 | **Accessibility**: 9 pt captions and 8 pt scale labels in `#8d919c` on `#1b1e24`; state carried by colour alone (armed, solo, current scene); 22 pt hit targets in track headers. The app is used from behind a drum kit and a guitar | M | both | constants in 2.3, 2.4 |

---

## 5. Shared vs per-tab: recommendation

The current top bar treats "everything important" as global. The owner's instinct is right: most of it belongs to a page.

### Keep shared (a thin, quiet system strip)

| Element | Why |
|---|---|
| App identity and the Stage / Mixer / Studio switch | Navigation |
| Engine status: interface name, sample rate, buffer, latency, CPU / dropouts, with a judged state (ok / warning / wrong device) that opens Audio Settings on click | One engine under all three tabs; the band needs to know it is healthy from anywhere |
| Output level: main meter with scale, limiter/clip indicator, one master level | Safety. Reachable in one move from any tab. There must be exactly one thing called master |
| Global recording state: a red indicator with clock and what is being recorded, and a Stop that always works | Recording continues across tabs; nobody should have to find the right tab to stop |
| Messages: one notice area and one history | Replaces the four places in 4.6 #45 |
| Phones: connected count, opens the QR panel | The remote is part of every session |
| Settings: one window with sections (Audio, MIDI, Recording, Phones, Plugins, Appearance, Studio) | Replaces two gears and a menu |
| A real menu bar (File, Edit, Track, Transport, View, Help) | Discoverability, shortcuts, Undo; standard on macOS |

### Stage only

- Add Member, saved members, remove/save member: they act on the room.
- The room, member selection, the member's rig (plugin, input, amp, instruments, microphone).
- Scenes / setlist: recalling the band's setup for a song is a rehearsal action. If the Mixer keeps a scene indicator it should be a small read-out, not the full bar.
- The live click and tempo ("band transport"): this is rehearsal tooling. Show it here in full; do not show it in the Studio at all.
- Record Band **as the big, drum-stool-sized button**: this is its natural home, with the target song shown beside it. The shared strip then only shows the state and Stop.

### Mixer only

- Mix selection (main and each personal mix), output assignment, per-mix click, shared-output warnings.
- Live channel strips with real meters, and whatever processing a live channel gets.
- A clear statement in the layout (not a sentence) that this is the live signal, and which phones are driving which mix.

### Studio only (a substantial, self-contained workspace)

- Songs: tabs or a song list, new / open / rename. The "INTO song" selector leaves the top bar.
- The only timeline transport: play, record, loop, punch, count-in, position, tempo, signature, metronome.
- Tools, snap and grid, zoom, markers, ruler formats.
- Track list with arm / monitor / mute / solo, inserts, sends, routing, automation.
- Inspector, browser/library, piano roll, song mixer, export.
- Studio undo history.

### The two decisions underneath

1. **One mixer concept or two?** The live mixer and the song mixer control different signals, so two surfaces are legitimate, but they must be the same component with the same strip anatomy and be named for what they control (for example "Live mix" and "Song mix"). Today they are two unrelated designs sharing a word.
2. **One record concept.** Keep "Record Band" (everything, one take, into a song) and Studio record (armed tracks). Retire or fold in the transport panel's WAV recorder; if it must stay, it is an option of Record Band, not a third button.

---

## 6. Strengths worth keeping

- **The Stage metaphor.** A band sees itself in a room; click a person to work on them. It is the app's identity and no DAW has it. It needs integration with the chrome, not removal.
- **Record Band as one press**, with the double-press guard and the count-in state. It solves the real problem: recording from a drum stool.
- **Plain-language intent.** "What X hears", "Shares its output with...: whoever listens there hears both mixes added together", "Its recording is still in the project's folder". The wording is good; it should move from permanent labels into empty states, tooltips, a help layer and the first-run path.
- **A real token set already exists** (`namespace ui`: palette, type scale, radius, control height, style names) and is shared with the phone via CSS variables. A redesign can change values centrally; most paint code already goes through `BandLook`.
- **Wet / dry / MIDI capture of every take**, with take lanes, comping by dragging, and flatten. This is a professional feature presented simply.
- **Track colouring by instrument or player with selectable schemes, including a colour-blind-safe one.**
- **Honest state handling**: controls disable while recording, combo boxes with nothing to choose draw as read-outs, "(not connected)" and "(unavailable)" devices are kept and named rather than dropped.
- **Double-click to reset, click a number to type it, Shift for fine**: consistent on sliders and faders.
- **The Mixer tab's fader scale** with a marked 0 dB, and the three-zone meter colouring.
- **Song tabs that "put away" rather than close**, autosave with "All changes saved", undo descriptions in words.
- **The phone remote's plugin faces** (amps, stomp boxes, the kit from above). They have more character and better hierarchy than the desktop, and show what the desktop could feel like.
- **Diagnostic tools built for the actual hardware**: MIDI Monitor, Hi-hat Pedal, Drum Notes with Learn.
- **Full keyboard coverage in the Studio**; it only lacks a menu bar to expose it.

---

## 7. Top 25 problems to solve, in priority order

1. Unify recording: three record functions, two stem settings (4.1 #1).
2. Separate global from per-tab: move Add Member, the setlist, the band transport and the song target out of the shared bar (section 5; #3, #4, #10).
3. One transport per context; Space must not mean two things without the user seeing why (#2).
4. Resolve "Mixer" vs "Song mixer": one strip design, two clearly named surfaces (#11).
5. One master: define and name MASTER / Main / Master track / Main mix and their order (#6).
6. Make engine health visible and judged: wrong device, high latency, dropouts, CPU; click to fix (#7, #8).
7. Add a macOS menu bar with every command and shortcut (#9).
8. First-run path and actionable empty states: interface, members, inputs, outputs, phones (#43, #44).
9. Redesign the track header: denser, labelled or self-evident controls, values visible, real arm / monitor / input, fewer sentences (#23, #31, #13).
10. Give the Stage live information and direct control: level, clip, mute state, missing input, per member, readable across a room (#37, #38).
11. Surface right-click-only features: markers, punch, clip gain, fades, routing, sends, colour, delete (#17, #20, #21).
12. Proper inserts and sends: slots, bypass, drag order, continuous send level (#24).
13. An inspector for the selected track or clip (#25).
14. A visible tool set and current-tool state in the Studio and piano roll (#26, #22).
15. Reclaim space: mixer strip height and width, empty regions, 194 pt of Studio chrome, the idle Stage strip (#36, section 3.6).
16. Meters with scales, peak hold and clip latch, on one dB scale that agrees with the fader beside them (#30).
17. One settings window; restyle Audio Settings; one gear (#5).
18. A colour system where each state has one colour: selection, toggle, solo, mute, arm, record, warning (2.6, #12).
19. Break the "generic dark dashboard" look: a palette, type and control language of its own, numerals suited to counters, strips instead of cards, and chrome that belongs with the room picture (section 3).
20. One vocabulary: member/player, scene/song, take, main/master, click, output (#14, #15, #16).
21. Rework the member panel: grouped, with destructive actions separated, and usable at 1240 pt (#39).
22. Ruler and navigation: time formats, marker lane, loop/punch handles, findable zoom controls (#28, #29).
23. One place for messages with history; refusals that say what to do next (#45, #46).
24. Browser/library and import; export formats (#27, #34).
25. Make phones visible on the desktop, add undo outside the Studio, and raise minimum text size, contrast and hit targets (#47, #48, #50).
