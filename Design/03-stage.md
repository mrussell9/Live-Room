# Stage tab: design spec

Mockups: `Design/mockups/stage.html` (built by `Design/mockups/src/build_stage.py`; four screens, a to d: recording with Yash selected; a warning opening its menu in Player settings; eight players in two lanes at 1240; the empty room). Rules this follows: `Design/02-direction.md`, above all **one home per setting** (section 2 there). Words are the glossary's: player, instrument, channel, scene, setlist, song, take, live / standby, Player settings.

---

## Revision (2026-12-07): one home per setting

The owner reviewed stage 3 in a running copy and found far too much redundancy. He approved one rule: **every setting has exactly one home.** The Stage is the home of *who is in the band and what they play*. How loud anything is, in any mix, is the Mixes tab's.

**Removed from the Stage**

| What | Why | Its one home now |
|---|---|---|
| Perform / Edit switch, key P, Escape "back to Perform", View > Stage: Edit | Two modes existed to protect levels on the Stage; with no levels on the Stage there is nothing to protect | One Stage |
| View > Lock levels in Perform, the locked-fader message and the switch's pulse | Same | (gone) |
| Fader and typed level on each marker row | A level is a Mixes setting | Mixes, Main mix |
| The sound line under every row (plugin and preset) | Not a warning; the marker is for status. Problems keep their line (4.2) | Player settings > Sound |
| Drag grip and + button on the marker header | The + duplicated the panel's Add row; the grip is not needed (drag the gear) | Player settings list; drag the gear |
| Inspector sections **Level** (Main mix row, Mute tick, Open Main mix) and **Output to mixes** (a row per mix, Hears through) | Levels, mute in a mix and outputs are Mixes settings; the Mute tick duplicated the marker's M | Mixes; M on the marker |
| Live lights and M on the inspector's instrument list | Duplicated the marker | Marker |
| Update and Save as new in the toolbar | Duplicated the setlist popover | Setlist popover; Cmd S, Shift Cmd S |
| The Next arrow beside the Next read-out | Two buttons doing one thing | One **Next** button that names the scene |
| Plugin list in the right-click menu; the menus opened by clicking a marker's warning line | Second controls for the input and the plugin | Player settings (a warning now takes you there) |
| Key I (inspector), View > Stage: Inspector | The panel is not a toggle any more (section 5) | (gone) |

**Moved or renamed**

| What | Now |
|---|---|
| The inspector | **Player settings**: the only place a player is set up; shown whenever the band has players |
| "No headphones chosen" (click) | Opens the Mixes tab on that player's mix with its **Hears through** menu open |
| Add player | In the toolbar at all times, first item |
| Marker placement | A lane along the front of the room; markers never overlap each other or the gear (section 4.3) |

Nothing the engine can do is lost: every removed control has its home in the table, and section 13 checks each against the engine.

**Fixes after the final passes (2026-12-08).** From the beginner-advocate: the Mix link is no longer orange while a player has no headphones chosen (the orange line is the one warning; 4.1); every row of Player settings' instrument list says "live" or "standby", the warning dot stands left of the name, and a click on the word switches it (5). From the qa-tester: the lane rule takes a third lane (or more) instead of letting a ninth player's marker leave the room (4.3); the live light is drawn disabled while a take is recorded and refuses a click there, as the phone's Live button now does (4.1, 4.5).

**Owner's review (2026-12-08).** The owner used stage 3b in a running copy. Changes from it:
- **Player settings closes** (replaces "always shown" and "a click on empty floor keeps the selection"). A close **×** at the right of its header, a click on empty floor and Escape each deselect and close it; selecting a player (their gear, an amp, their marker, a marker row, Left / Right, Add player, a warning line) opens it again at its remembered width. Closed, the room takes the whole width and the marker lane re-flows by its rule (4.3). The app opens with it closed (nobody selected). Removing the selected player still selects their neighbour (5).
- **Song**, not "Into": Record take's song menu is captioned **Song**, its hover help says "Record take records into this song", and the field that New song... opens shows "New song's name" when empty (3).
- **Type one point larger everywhere** (`02-direction.md` 3.2): every size in the type scale grows by one point, set once at the font function, so markers, Player settings, the toolbar and the help line all grow together. Checked at 1240 x 760.

**Fixes after the beginner-advocate's pass on the owner's review (2026-12-08).** The "Song" caption is the **last** thing the toolbar gives up, not the third: a bare song name beside Record take did not say what it was (3). The marker's help line says "Click to open their settings" while Player settings is closed, and "Their settings are at the right" only while it is open (9). The leaders are drawn by the room, under the markers, so with 12 players no line crosses another marker's words (4.3).

**Found and deliberately left (not second homes of a setting):** Record take sits at the right end of both the Stage and Mixes toolbars, but it is one window-level command placed in the same slot, not two controls. Stop is in the shell, on Record take while recording, and on Space: three ways to one command. **Found and left for stage 4 (Studio is outside this revision):** the tempo, time signature and click on the Stage toolbar are the same values as in the Studio's toolbar; the one-home rule says one of them should become a read-out.

---

## 1. The idea in five lines

1. The room fills the tab, toned down to sit inside the grey chrome. It is the band at a glance.
2. Every player has a **marker** in a lane along the front of the room, joined to their gear by a thin line. A marker is status: name, a live light, M and a meter per instrument, and orange words when something is missing. No levels.
3. There is **one Stage**. Clicking a player selects them; **Player settings** at the right then shows everything about how they are set up. Dragging the gear moves them.
4. Nothing on the Stage changes how loud anything is in a mix. That is the Mixes tab, reached from each marker's **Mix** link.
5. The toolbar holds the band's things: Add player, scenes, click and tempo, Record take.

---

## 2. Layout regions and sizes

Window 1440 x 900 as mocked (including the 24 px macOS menu bar); smallest window 1240 x 660.

| Region | Size | Notes |
|---|---|---|
| Shell strip | 36 px | Shared |
| Stage toolbar | 32 px | Section 3 |
| Room | All remaining space | 1140 x 786 at 1440 x 900 with Player settings |
| Marker lane | Along the bottom of the room | Section 4.3 |
| Player settings (right) | 300 px; drag the divider 280 to 380 | Open while a player is selected; closed, the room takes its width. Section 5 |
| Hover-help line | 22 px | Shared |

**The room picture.** Scaled to cover the room area, anchored to the bottom (the ceiling crops first), at about 42% saturation and 46% brightness, with a soft dark fade at the top and sides. Gear is drawn at 80% so the players stand out. Standby instruments are grey and faded.

---

## 3. Stage toolbar

Left to right. Nothing in it changes with a mode, because there is none.

| Control | What it does |
|---|---|
| **Add player** (plus icon and words) | Opens the Add player sheet (section 7). First, so it never moves. Disabled while recording |
| Previous scene (arrow) | Recalls the scene before this one |
| **Scene selector** | Number and name of the current scene. Click opens the setlist popover (section 8), where scenes are updated, saved, renamed, reordered and deleted |
| **Next** button | "Next: 3 Harbour lights" with an arrow. Recalls that scene. It replaces both the Next arrow and the Next read-out |
| **Click** (metronome icon) | The band click on / off (K). Lit when on. Who hears it is each mix's own setting, on the Mixes tab |
| **Tempo** field | The song's tempo. Drag, scroll or type |
| **Time signature** field | Menu: 2/4 to 7/4 |
| **Tap** | Tap in time to set the tempo (Shift T) |
| Beat lights | One dot per beat; the current beat is lit. Indicator only |
| **Song** and **Record take** | The window's own control, at the right end (as on Mixes): the song the take is recorded into (caption "Song"; help "Record take records into this song"; its menu ends with New song..., which opens a field showing "New song's name" when empty), and the largest button. Unchanged: count-in, "Recording take 4", the one-second guard, the refusal that says who cannot be recorded |

With no players: the scene selector reads "No scenes", the arrows, Next and Record take are disabled, and the help line says why.

As the window narrows, items leave in this order: beat lights, the scene name on the Next button (it keeps "Next" and the arrow), the Add player words (the plus icon stays), the time signature, and last the "Song" caption (beginner-advocate, 2026-12-08: it was third, and a bare "Untitled ▾" beside Record take said nothing). At 1240 everything still fits, with the type a point larger (owner's review, 2026-12-08); the Add player button is as wide as its words.

---

## 4. The room and the markers

### 4.1 What a marker shows

Header (22 px):
- The player's identity colour as a 3 px stripe down the whole left edge.
- The player's name.
- **Mix** link at the right end, on a player with a mix of their own (the first eight players): a headphones icon and the word "Mix", quiet until the pointer is over it. A click opens the **Mixes** tab on *Name*'s mix and changes nothing else. It stays neutral grey while the player has no headphones chosen: the orange line below says so, once (two orange things for one problem read as two problems).

Under the header, only while the player's mix plays from no output: the orange line **No headphones chosen**. A click opens the Mixes tab on *Name*'s mix with the **Hears through** menu already open under the toolbar's Hears through control; Escape closes the menu and leaves you on the mix.

One 26 px row per instrument, the compact strip with no fader:

| Part | Meaning | Click |
|---|---|---|
| Live light | Green: the instrument being played now. Hollow: standby. Microphones and audio sources have none (always on). While a take is recorded it is drawn disabled (green dimmed, hollow greyed) | Hollow: make this instrument live (the player's others go to standby, as the phone's Live button does). Green: nothing; the light never puts an instrument on standby (owner, 2026-12-07). Standby is set in Player settings (**State**, or the state word in its list); M is the way to silence. While a take is recorded: nothing changes, and the help line says "Not while recording: press Stop first." The phone's Live button is refused the same way while recording |
| Name | The instrument's name | Selects the instrument (and its player) |
| R | Only during a count-in (blinking) and while recording (solid red): this instrument is in the take | Indicator only |
| M | Mute: silences this channel for everyone (the room and every headphone mix). Blue when on; the name and meter dim | Toggles |
| Meter | Stereo, green / yellow / orange-red with a peak line, as wide as the row allows (36 px or more) | |
| Clip light | At the meter's right end; stays red until clicked | Click clears; Opt-click clears all |

A row that is recorded carries the red wash while the take runs.

### 4.2 Warning lines

A row has a second, 17 px line only when something stops the instrument sounding or being recorded as meant. There is no line when all is well: what the instrument plays through is in Player settings.

| State | Line reads | Colour |
|---|---|---|
| No input chosen | "No input chosen" | Orange |
| An instrument played over MIDI with no device | "No drum kit chosen" / "No keyboard chosen" / "No MIDI device chosen" | Orange |
| Device chosen but away | "EFNOTE 5 not connected" | Orange |
| A MIDI instrument with no plugin (it makes no sound) | "No sound chosen" | Orange |
| Plugin loading | "Loading Superior Drummer 3..." | Grey, until loaded |
| Plugin failed | "Tone King could not be loaded" | Red |
| While a take is recorded, a live instrument left out of it | "No input chosen: not being recorded" (and the other reasons, same form) | Orange, until Stop |
| On standby with a missing input | As above | Grey (it is not sounding anyway) |
| The player's own instrument muted in their own mix (M on the Mixes tab, 04 1.4.3) | "Muted in your mix" | Mute blue, underlined: a click opens that player's mix on the Mixes tab, where M releases it. Shown only when no line above applies (those come first), and only on the marker of the player whose mix it is (added 2026-12-08) |

**Why a warning keeps a line and the plugin name does not.** A warning is something a player must act on before the band can play or record; it must be visible from the drum stool without selecting anyone, which is what the marker is for. The plugin name is a setting the player chose and rarely needs to see mid-song; it lives with its control.

**A click on a warning line** (other than "Muted in your mix", which opens the player's mix) selects that instrument and opens the menu that fixes it from its row in Player settings (Source for input and MIDI problems, Plugin for sound problems), so the fix happens in the one home and the user learns where it is. Not while recording: the help line says "Not while recording: press Stop first".

Over the back of the room, while a take is recorded and someone live is left out, one sentence names them all: "Not being recorded: Yash's vocals (no input chosen), Mason's drums (no drum kit chosen)." until Stop. (Unchanged.)

### 4.3 Where markers stand: the lane

Markers never overlap each other, and never cover a player's gear.

**The lane.** Markers stand in a lane along the bottom of the room: 8 px in from the room's left, right and bottom edges. Markers in a lane are top-aligned; the lane is as tall as its tallest marker. The players' gear always stands above the lane: a player's position on the floor is drawn no lower than 12 px above the lane's top (the stored position is not changed by this; it is only where the gear is drawn, so the player returns to their spot when the lane gets shorter).

**Width.** With *n* players in one lane and the lane *L* px wide (room width minus 16), every marker is the same width:

  *w* = (*L* - 8 x (*n* - 1)) / *n*, but no narrower than 168 and no wider than 240.

**How many lanes.** Let *k* be how many 168 px markers with 8 px gaps fit side by side in *L*: *k* = floor ((*L* + 8) / 176), at least 1. The markers take as few lanes as hold them all: ceil (*n* / *k*), so one lane while they fit, then two, then three... Lanes are stacked with 8 px between them, the lowest on the bottom. In order from left to right by where the players stand, players are dealt to the lanes in turn from the upper lane down: with two lanes the 1st, 3rd, 5th... go in the upper lane and the 2nd, 4th, 6th... in the lower one; with three, the 1st, 4th, 7th... upper, the 2nd, 5th, 8th... middle, the 3rd, 6th, 9th... lowest. No lane then holds more than *k*, so every marker is 168 px or wider and none leaves the room. Each lane has its own width by the formula above. Eight players always fit in two lanes at 1240; more than eight (the app allows them; the ninth on has no mix of their own) can take a third.

| Window | Room with Player settings | Fits in one lane (*k*) | 8 players | 12 players |
|---|---|---|---|---|
| 1240, Player settings 280 | 940 | up to 5 (178 px each at 5) | two lanes of 4, 225 px each | three lanes of 4 |
| 1240, Player settings 380 | 840 | up to 4 | two lanes of 4 | three lanes of 4 |
| 1440 | 1140 | up to 6 (180 px each at 6) | two lanes of 4, 240 px each | two lanes of 6 |
| 1920 | 1620 | up to 9 | one lane, 193 px each | two lanes of 6 |

(Fewer players get wider markers, up to 240 px.)

**Order and position inside a lane.** Each marker's wished-for centre is the centre of its player's gear. Markers are sorted by that x (equal x: the older player first). A left-to-right pass places each at its wished-for left edge, moved right if it would overlap the one before it (8 px gap) or cross the lane's left end; a right-to-left pass then moves any that cross the lane's right end, or the marker after them, back to the left. Because the widths were chosen so that all of them fit, the result never overlaps.

**The leader.** A 1 px line in the player's identity colour at 60% runs from the front edge of the player's gear down to the top edge of their marker, meeting it at the point nearest the gear's centre (at least 12 px in from the marker's corners). Because markers keep the players' left-to-right order, leaders never cross. The selected player's leader is drawn in the selection colour. Leaders are drawn **under** the markers (by the room, beneath the marker layer), so a line never crosses a marker's words (beginner-advocate, 2026-12-08: with 12 players they did). With two lanes or more, the lower lanes' leaders would run behind the upper markers, so they are drawn only for the player under the pointer and the selected player, and pass behind the upper lane's markers (a permanent web of them is not wanted). Pointing at a marker also rings that player's gear on the floor, so the link is never lost.

**Height.** A marker is 22 + 26 per instrument + 17 per warning line + 2 px. A typical band (two or three instruments each) makes a lane about 110 px high; two lanes about 230 px of the 786 px room at 1440 x 900. With the window at its smallest height (660) and two lanes, the gear stands in the back half of the room; nobody is cropped (the room zooms out before a player would leave the view). When the lanes rise so far that less than about half the floor's depth would be left above them (three lanes in a small window, or two in a short one), the room picture moves up: the ceiling crops more, the gear keeps about half the floor's depth above the lanes, and under the picture its front edge of floor carries on behind the lanes.

**Dragging.** Drag a player's gear (not the marker) to move them in the room; drag an amp to slide it along the back wall. A drag starts only after the pointer has moved 4 px, so a click is never a move. While dragging, the player's marker slides along its lane to follow, and changes place with a neighbour when the player passes them. Markers themselves cannot be dragged: a press on a marker selects. Moving a player changes no sound.

### 4.4 In the room itself

| Action | Result |
|---|---|
| Click an instrument, an amp, a marker or a marker row | Selects it (thin light-blue ring on the floor, outline on the marker and the row). Player settings shows that player and instrument |
| Double-click an instrument in the room or its marker row | Opens the plugin's own window (with no plugin: selects it and opens Player settings' Plugin menu) |
| Drag a player's gear | Moves the player (4.3) |
| Drag an amp | Slides it along the back wall |
| Right-click an instrument or marker | A short menu of commands for it: Open plugin window, Drum pads..., Hi-hat pedal... (a kit on Superior Drummer), Save player, Remove... . No settings: the plugin list is in Player settings |
| Click empty floor | Deselects: nobody is selected and Player settings closes; the room and its lane take the whole width (owner's review, 2026-12-08). Escape and the × in Player settings' header do the same |

### 4.5 How accidental changes mid-song are avoided without a Perform mode

- Nothing on the Stage sets a level. A stray click or drag cannot make anyone louder or quieter in any mix.
- The marker's only switches are the live light and M: deliberate single clicks on small targets, the same two things a player has on their phone. Which instrument is live cannot change while a take is recorded, from the Stage, Player settings or a phone.
- Dragging moves pictures only, and only after 4 px.
- Changing an input or a plugin takes two clicks (open the menu, choose), lives in Player settings away from the room, and is disabled while recording.
- Remove... asks to confirm. Add player, Remove and input and plugin choices are disabled while recording.
- Overwriting a scene (Update) is in the setlist popover, not one click away in the toolbar.

---

## 5. Player settings (the panel at the right)

**Name.** "Player settings": it says whose settings and what kind of thing, and it is not the Studio's "Inspector" (that word now belongs to the Studio only).

**When it shows** (owner's review, 2026-12-08, replacing "always shown"). Open while a player or instrument is selected, closed while nobody is. Selecting opens it: a click on a player's gear, amp, marker or marker row, Left / Right, Add player (the new player), a warning line (which then opens its menu here), or selecting a channel on the Mixes tab and coming back. Three ways close it, each also deselecting: the **×** at its header's right, a click on empty floor, Escape (when no menu, popover or sheet is open; those close first). It opens at its remembered width (280 to 380, kept in `stage-view.xml`). The app opens with it closed, since nobody is selected at launch. Removing the selected player selects their neighbour, so it stays open on them. With an empty band it is not there and the room shows its empty state.

Closing it gives the room its width: the room picture rescales, the gear stands where it did in the picture, and the marker lane re-flows by 4.3 (wider markers, or fewer lanes). The owner accepted that the room changes width when a player is first selected; nothing under the pointer moves on a click inside Player settings itself.

Top to bottom:

**Header** (22 px panel header): "Player settings", and at its right a **×** (20 px, quiet grey, lighter on hover) that closes it.

**Player** (identity stripe): **Name** field (click to rename; the name on the phone, in the Mixes tab and on tracks).

**Instruments**: one 22 px row per instrument and microphone: identity stripe, a coloured dot left of the name if it has a warning (a 12 px place is kept for it on every row, so the names line up), the name, and at the right its state as a word, "live" or "standby", on every row. A microphone or audio source always reads "live" (grey, not a switch). Click the name to show that instrument below. Click the word to switch it: "live" puts it on standby, "standby" makes it live (the player's others go to standby). The same rule as **State**, of which it is the short way: refused while a take is recorded ("Not while recording: press Stop first."), and drawn grey then. Mute is switched on the marker only. Last row: **+ Add instrument or microphone** (menu: Microphone, Audio source (tablet, phone, player), Electric guitar, Acoustic guitar, Bass, Keys, Drums, Vocals).

**Instrument**: **Name** (what it is called on the phone and in the Mixes tab; empty goes back to the usual name). **State** (instruments that have a live light only): a menu, **Live** / **Standby**. Live does what the marker's light does (the player's others go to standby); Standby puts this one on standby, the only place that does. Disabled while recording.

**Input**
- **Source**: the interface's inputs, stereo pairs, the second input device, MIDI devices (none, all, one); away devices "(not connected)". Orange text when nothing is chosen; grey on standby.
- For an instrument played over MIDI: **MIDI monitor...**.

**Kit setup** (a kit on Superior Drummer): **Drum pads...** and **Hi-hat pedal...**, opening today's windows.

**Sound**
- **Plugin**: plugins for this instrument, Other plugins, No plugin, Rescan plugins. Its light is green when loaded, red when it failed. Under the name, read-only and dim: the preset or kit, where Live Room can read it.
- **Open plugin window** (Cmd Return).
- **Amp shown** (guitar and bass on Tone King, Archetype Nolly or Darkglass): Turquoise / Red / Brown / Cream / No amp, or Matches the plugin / No amp.

**Footer**: **Save player** (or "Save again") at the left; **Remove...** at the right in red text: Remove *this instrument* / Remove *player*, each asking to confirm.

Not in Player settings, on purpose: any level, mute, the player's mix, its output, the click. Those are the Mixes tab's. The marker's Mix link is the way there.

Sections collapse; a collapsed section shows its value in its header ("In 2", "Tone King").

---

## 6. Drum windows

Unchanged from stage 3 (owner: no docked drum kit editor, Superior Drummer has its own). **Drum pads...**, **Hi-hat pedal...** and **MIDI monitor...** are floating windows, opened from Player settings, the right-click menu and the Window menu.

---

## 7. Add player sheet

Add player (toolbar), or Shift Cmd N, or File > Add player. One page:
- Left: **Saved players** (click one and they are added as they were saved; "Forget" on the row under the pointer, with a confirm) and **New player**: six tiles, Drums, Electric, Acoustic, Bass, Keys, Vocals.
- Right, for a new player: **Name**; **Input** (free inputs, "MIDI", "Choose later"); **Sound** (the best matching plugin pre-chosen); **Hears through** (the output for their headphone mix; "No headphones chosen" when unset, "No headphones chosen (every headphone output is in use)" when none is free); tick box "Show the code for their phone".
- Footer: Cancel, **Add *name*** (Return).

**Hears through here is the one exception to "one home"**, and it is deliberate: the sheet creates a player, and asking where they will hear while creating them is the beginner's path to "hear yourself". After the sheet closes, the player's Hears through is set only on the Mixes tab. The sheet's field carries the same words and menu as the Mixes control. (Owner, 2026-12-07: kept.)

**Empty room** (nobody added): title "The room is empty", one sentence, one button **Add player** (the empty-state pattern of the direction, section 5; the toolbar's Add player is also there).

---

## 8. Setlist popover

Click the scene selector. 440 px wide.

- One row per scene: grip (drag to reorder), number, name, tempo. The current scene has a play mark and the row highlight; the next one says "Next".
- Click a row: recall. Double-click the name: rename.
- Buttons: **Update** (Cmd S; overwrites the current scene with the band as it is now), **Save as new...** (Shift Cmd S), **Rename**, **Back to saved**, and apart at the right **Delete...** (confirms).
- No scenes yet: "No scenes yet / Set the band up for a song, then save it as a scene." with **Save as new...**.

This popover is the one home of scene management. The toolbar only moves between scenes.

---

## 9. Narrow windows

The smallest window is 1240. Toolbar items leave as in section 3. Player settings keeps its width (280 to 380) and scrolls. The lane takes two rows when one does not fit, three when two do not (4.3). The room crops its sides before it shrinks; players are never cropped (the room zooms out instead). There is no separate narrow marker form: the width formula covers it.

---

## 10. States

| State | What you see |
|---|---|
| Playing (signal) | Meters move; live light green |
| Muted | M blue; name and meter dim to 45% |
| Standby | Row dim, meter off, hollow live light; the gear in the room is grey |
| Selected | Light-blue ring on the floor, outline on the marker and row, leader in the selection colour; Player settings open on it |
| Nobody selected | No ring or outline; Player settings closed, the room the whole width (the app opens this way) |
| Clipped | Clip light red until clicked; the help line's message area names the channel and the time |
| A problem | Warning line on the row (4.2); a dot on the instrument's row in Player settings; orange text in the field that fixes it |
| No headphones chosen | Orange line under the header; the Mix link stays neutral grey (one orange thing per problem) |
| Count-in | R on each recorded row and the Record take button blink twice a second |
| Recording | R solid red; red wash on each recorded row; "Recording take 4"; the shell shows take, song, clock and Stop. Add player, Remove, input and plugin choices, the live lights, State and the list's state words are disabled with "Not while recording: press Stop first". Left-out instruments: their line and the sentence (4.2) |
| Song playing back (Space) | Beat lights run; markers keep working |
| Empty room | Section 7 |

---

## 11. Keyboard

Global keys from the direction apply (Space, R, K, Shift T, Page Up / Page Down scenes, Cmd S / Shift Cmd S, Cmd 1-3, ?, Cmd .).

| Key | On the Stage |
|---|---|
| Shift Cmd N | Add player |
| Left / Right | Previous / next player |
| Up / Down | Previous / next instrument of that player |
| M | Mute the selected instrument (the marker's M) |
| Return | Make the selected instrument live |
| Cmd Return, double-click | Open the plugin window |
| Delete | Remove the selected instrument (confirms) |
| Escape | Close a popover, sheet or menu; with none open, deselect and close Player settings |
| Shift Cmd P | Room and phones |

Gone: P, I, Escape "back to Perform".

---

## 12. Hover-help text

Name in bold, then the sentence, then actions.

| Control | Help line |
|---|---|
| Add player | **Add player.** Adds a drummer, guitarist, bassist, keyboard player or singer to the room, or brings back a saved player. · Shift Cmd N |
| Previous scene | **Previous scene.** Recalls *name*. · Page Up |
| Scene selector | **Scene.** A saved setup of the band: who is live, plugins and levels. · Click: setlist, where scenes are saved and changed |
| Next | **Next scene.** Recalls *name*. · Page Down |
| Click | **Click.** The band's click on or off. Who hears it is set in each player's mix, on the Mixes tab. · K |
| Tempo | **Tempo.** The song's tempo; the click follows it. · Drag: change · Shift-drag: fine · Click: type |
| Time signature | **Time signature.** Beats in a bar. · Click: choose |
| Tap | **Tap tempo.** Tap in time four times. · Shift T |
| Marker header | Player settings open: ***Name*.** *n* instruments. · Click: select · Their settings are at the right. Closed: ***Name*.** *n* instruments. · Click to open their settings (nothing is at the right then) |
| Mix link | ***Name*'s mix.** What *Name* hears in their headphones, on the Mixes tab. · Click: open (No headphones chosen: *Name* hears nothing yet; their mix plays from no output.) |
| No headphones chosen | **No headphones chosen.** *Name* hears nothing: their mix is not sent to any headphone output yet. · Click: choose where they hear, on the Mixes tab |
| Live light | **Live.** The instrument being played now. To put it on standby: Player settings, State. M silences it. / **Standby.** Loaded but silent. · Click: switch to this instrument / (while a take is recorded) **Live.** Which instrument is live can't change while a take is recorded. · Press Stop first |
| Instrument name | ***Instrument*.** *Name*'s *instrument*, playing through *plugin*. · Click: select · Double-click: open the plugin window |
| R light | **Recording.** This instrument is being recorded into take *n*. |
| M | **Mute.** Silences this instrument for everyone: the room and every player's headphones. · M · Opt-click: all |
| Meter | **Level.** How loud this is right now. The white line holds the last peak. Louder in *Name*'s headphones: Mix link. Louder in the room: Mixes tab, Main mix. |
| Clip light | **Clip.** This channel overloaded at *time*. · Click: clear · Opt-click: clear all |
| Warning line | ***Problem*.** What it means, in one sentence. · Click: fix it in Player settings |
| Gear in the room | ***Name*'s *instrument*.** · Click: select · Double-click: plugin window · Drag: move in the room |
| Amp in the room | ***Name*'s amp.** · Click: select · Drag: slide along the wall |
| Player settings | **Player settings.** How *Name* is set up: their instruments, inputs and sounds. Levels and headphones are on the Mixes tab. |
| × (Player settings' header) | **Close Player settings.** Gives the room the whole width. Click a player to open it again. · Escape · A click on empty floor does the same |
| Song (Record take's song menu) | **Song.** Record take records into this song. · Click: choose another, or start a new song |
| New song's name field | **New song's name.** Record take records into this song. · Return: make it · Escape: keep the song you had |
| Player name | **Player name.** Shown in the room, the Mixes tab, on phones and on tracks. · Click: rename |
| Instrument row | ***Instrument*.** *Live / Standby*. *Problem, if any*. · Click live: put it on standby (Click standby: make it live (the player's others go to standby)) · Click the name: show its settings. A microphone: "Microphones and audio sources are always live; M on the marker silences them." While recording: "Not while recording: press Stop first." |
| State | **State.** Live: the instrument being played now. Standby: loaded but silent. · Click: choose |
| Instrument name field | **Instrument name.** What this is called on *Name*'s phone and in the Mixes tab. Clear it to go back to the usual name. |
| Source | **Input.** Where *Name*'s *instrument* plugs in: the number on the interface's front (or the MIDI device it is played from). · Click: choose |
| Plugin | **Plugin.** The amp, effect or instrument plugin it plays through. · Click: choose |
| Open plugin window | **Plugin window.** Opens the plugin's own window, with all its controls. · Cmd Return |
| Amp shown | **Amp shown.** Which amp stands in the room for this instrument. Only the picture; the sound is the plugin's. · Click: choose |
| Add instrument or microphone | **Add to *Name*.** A microphone, an audio source or another instrument. |
| Save player | **Save player.** Keeps *Name* with instruments, plugins and settings, to add back later from Add player. |
| Remove... | **Remove.** Takes this instrument, or *Name* and everything they play, out of the room. Asks first. |
| Setlist row | ***Scene name*.** · Click: recall · Double-click: rename · Drag: reorder |
| Update (popover) | **Update scene.** Replaces *name* with the band as it is now. · Cmd S |
| Save as new (popover) | **Save as new scene.** Keeps the band as it is now as a new scene after this one. · Shift Cmd S |
| Back to saved | **Back to saved.** Puts the band back to the saved scene. |

---

## 13. Every removed thing, checked against the engine

Each removed control set a value the engine keeps. The value still has a home, so nothing is lost.

| Engine value (`Engine.h`) | Was set on the Stage by | Its one home now |
|---|---|---|
| `Member::gainDb` (an instrument's Main mix level) | Marker fader and number; inspector Level > Main mix | Mixes, Main mix, the channel's fader |
| `Member::muted` (mute for everyone) | Marker M; inspector Mute tick | Marker M (only) |
| `Member::standby` (live / standby) | Marker live light; inspector list's live light | Make live: marker live light (and Player settings > State, or the list's "standby" word). Put on standby: Player settings only (State, or the list's "live" word). Neither while a take is recorded (the phone's `live` command is refused then too) |
| `sendDb` / `setSendDb` (a channel in a player's mix) | Inspector Output to mixes rows | Mixes, that player's mix, the channel's fader |
| `Member::mixOutput` / `setMixOutput` (Hears through) | Inspector Hears through; "Hears nothing" line | Mixes toolbar, Hears through (the marker line opens it); first value from the Add player sheet |
| `Member::inputChannel`, `midiInput` | Inspector Source; marker sound-line click; Mixes Input slot | Player settings > Input > Source |
| `Member::plugin` (`assignPlugin`, `clearPlugin`) | Inspector Plugin; right-click list; sound-line click; Mixes Effects slot | Player settings > Sound > Plugin |
| `Member::pos`, `ampX` | Drag in Edit | Drag the gear / amp (always) |
| Scenes (`updateScene`, `addScene`) | Toolbar Update / Save as new; popover | Setlist popover; Cmd S / Shift Cmd S |

Perform / Edit and Lock levels were the panel's own (`<data>/stage-view.xml`), never in the engine or the band's session; dropping them loses nothing. An old `stage-view.xml` with `editing` or `lockLevels` in it is read and ignored.

**Phones (stage 5, `Assets/remote.html` unchanged now).** The phone is the player's own remote, a separate surface; the rule is for the Mac. But its words should match: the phone's Live button and M are the marker's; its "Instrument setup" sheet is Player settings; its "Plays from" is Hears through. See `04-mixer-and-phone.md` section 1.12 for the level controls.

---

## 14. Where every older function lives now

From the app before the redesign (the stage 3 mapping, revised).

| Before | Now |
|---|---|
| Add Member menu: new member types, saved members, forget | Add player sheet (toolbar, Shift Cmd N, File > Add player) |
| Record Band, count-in, clock, INTO song, one-second guard | Record take and its Song menu at the toolbar's right end; clock and Stop in the shell |
| Transport panel: click Play / Stop | Click button (K) |
| Record to WAV files | Gear menu, Recording group (unchanged from stage 3) |
| Tempo, Tap, time signature, beat lights | Toolbar |
| Scene chips: recall, rename, update, move, delete; Save Scene; arrows | Toolbar: previous, selector, Next. Popover: everything else |
| Gear: Audio settings, second input, Room and phones, Rescan, MIDI monitor | Shell gear and menus, as in stage 3 |
| Name plate: name / plugin name / muted / level line / errors | Marker header / Player settings > Sound / M lit / meter / warning line |
| Click to select; drag a player; drag an amp | Kept; drags always available |
| Double-click: plugin window | Kept |
| Right-click: plugin list, Other plugins, No plugin, Rescan | Player settings > Sound > Plugin |
| Right-click: Open plugin window, Drum notes, Save, Remove | Right-click menu (commands only) and Player settings |
| Right-click: Add / Remove microphone | Player settings: + Add instrument or microphone; Remove... |
| Member strip: Live pill, Mute | Marker live light, M |
| Member strip: names, Amp, Plugin, Open Plugin, Input, MIDI tools, Save, Add, Remove | Player settings |
| Member strip: Volume slider and number | **Mixes**, Main mix |
| Drum Notes, Hi-hat Pedal, MIDI Monitor windows | Unchanged windows |

---

## 15. What a beginner sees first, what an expert can reach

**Beginner.** An empty room with one button, Add player. The sheet asks name, input, sound and where they hear. Then the band stands in the room, each with a marker: a green light, M and a meter per instrument. If something is missing, orange words say what, and a click on them goes to the setting that fixes it. To make someone louder in their headphones: the Mix link. Nothing on the Stage can be knocked out of place by a stray drag.

**Regular use.** Switch guitars with the live light; mute from the marker; change scene with Page Down or Next; R to record; Space to listen back.

**Expert.** Arrows to move between players and instruments, M, Return to make live, Cmd Return for the plugin window, right-click for commands, Cmd S to update the scene, and every command in the menu bar with its key.

---

## 16. Owner's answers (2026-12-07)

1. Hears through in the Add player sheet: **kept** as the one exception.
2. Live light: **one-way** (beginner-advocate's fix, adopted). A click only makes an instrument live; standby is set in Player settings > Instrument > State. M stays the way to silence.
3. Player settings: **always shown** while the band has players. *Revised by the owner's review of 2026-12-08: it closes (×, empty floor, Escape) and opens when a player is selected (5).*
4. Markers: **the front lane**, joined to the gear by a thin line; the hover ring on the gear stays.
5. Right-click: **kept**, commands only.
6. Still open from stage 3: tuner, phone lights on markers, solo on the Stage (no).

Beginner-advocate fixes also adopted: the meter's help names both places a level lives ("Louder in *Name*'s headphones: Mix link. Louder in the room: Mixes tab, Main mix."); the Mixes tab opened by its tab button, View > Mixes or Cmd 2 shows the Main mix (only the Mix link and the warning line open a player's mix); "No headphones chosen" is the one wording for an unset Hears through everywhere (Mixes toolbar, header band, Add player sheet), replacing "Nowhere yet". Not adopted: a warning when a player's own channels are all the way down; naming the interface's physical sockets.

The questions as they were asked:


1. **Hears through in the Add player sheet** is a second place to set a player's output, at the moment they are created. Keep it as the one exception (recommended: it is the beginner's way to hear themselves at once), or drop it from the sheet so the player's mix on Mixes is the only place?
2. **Live light toggles both ways.** Clicking a green light puts the instrument on standby, as the phone's Live button does. With Perform gone, that is one click away mid-song. Keep, or make standby a Player settings choice only (then the light only switches *to* an instrument)?
3. **Player settings is always shown** while the band has players (300 px). The alternative, opening it only when a player is clicked, makes the room and the lane jump on every first click. Keep it always shown?
4. **Markers 168 to 240 px in a front lane, two lanes when they do not fit.** Is the front lane acceptable for the room's look (the floor's front edge is now covered), or would you rather markers float under each player with a guaranteed gap even if it means smaller markers?
5. **Right-click** keeps a short menu of commands (plugin window, drum windows, save, remove). Keep for speed, or drop it entirely?
6. Carried over from stage 3 and still open: tuner (not built), phone lights on markers (needs the server to know which phone is which player, stage 5), solo on the Stage (no).
