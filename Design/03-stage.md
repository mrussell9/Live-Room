# Stage tab: design spec

Mockups: `Design/mockups/stage.html` (seven screens, a to f). Rules this follows: `Design/02-direction.md`. Words used here are the glossary's: player, instrument, channel, scene, setlist, song, take, live / standby.

Things marked **New** do not exist in the app today. Things marked **Phone today** exist only on the phone remote today and would be new on the desktop. Both are listed again under Open questions.

---

## 1. The idea in five lines

1. The room stays and fills the tab. It is toned down (less colour, less brightness) so it sits inside the grey chrome instead of fighting it.
2. Every player has a **marker** on the floor in front of their gear. A marker is a small stack of real channel strips: one row per instrument, with a live light, mute, level, meter and clip light. You can see and fix the band from the drum stool without selecting anything.
3. **Perform** (default) is for playing: no building controls at all. **Edit** (key P) adds the building controls and the inspector. Switching never interrupts sound.
4. The **inspector** on the right replaces today's bottom strip. It shows the selected player and instrument top to bottom in the order the sound travels: input, sound, level, mixes, phone.
5. The drummer's tools (drum notes, hi-hat pedal, velocity curve, MIDI monitor) become one **Drum kit editor** in the lower zone instead of three separate windows.

---

## 2. Layout regions and sizes

Window 1440 x 900 (as mocked, including the 24 px macOS menu bar).

| Region | Size | Notes |
|---|---|---|
| Shell strip | 36 px high | Shared, not designed here. Copied from `shell.html` |
| Stage toolbar | 32 px high | Section 3 |
| Room | All remaining space; never hides | 1440 x 786 with panels closed |
| Inspector (right) | 300 px wide; drag the divider 280 to 380 | Edit only. Key I |
| Lower zone: Drum kit editor | 264 px high; drag 200 to 420 | Edit only, only for a drummer. Key E |
| Hover-help line | 22 px high | Shared |

**The room picture.** The render is scaled to cover the room area, anchored to the bottom so the floor is always visible and the ceiling crops first. It is shown at about 42% saturation and 46% brightness, with a soft dark fade at the top and side edges. Gear is drawn a little brighter than the room (80%) so the players stand out. Standby instruments are grey and faded, as today.

**Marker.** 340 px wide; a 22 px header and then, per instrument, a 26 px strip row plus a 17 px line for what it plays through. Narrow form: 196 px wide (section 9). Each marker sits on the floor in front of its player and moves with them. Markers never overlap each other: if two would collide, the later one slides sideways, then both switch to the narrow form.

---

## 3. Stage toolbar

Left to right. "Edit only" items are absent in Perform, not greyed.

| Control | What it does | Mode |
|---|---|---|
| **Perform / Edit** switch | Two-way switch. Always first, so it never moves | Both |
| **Add player** | Opens the Add player sheet (section 7) | Edit only |
| Previous scene (arrow) | Recalls the scene before this one | Both |
| **Scene selector** | Shows number and name of the current scene. A small dot after the name means the band no longer matches the saved scene. Click opens the setlist popover (section 8) | Both |
| Next scene (arrow) | Recalls the next scene | Both |
| **Next** read-out | Number and name of the scene that Next would recall. Click recalls it | Both |
| **Update** | Overwrites the current scene with the band as it is now | Edit only (Cmd S works in both) |
| **Save as new** | Saves the band as it is now as a new scene after the current one; asks for a name | Edit only (Shift Cmd S works in both) |
| **Click** button (metronome icon) | Band click on / off. Lit when on | Both |
| **Tempo** field | The song's tempo. Drag, scroll or type | Both |
| **Time signature** field | Click for a menu: 2/4 to 7/4 (today's choices) | Both |
| **Tap** | Tap in time to set the tempo | Both |
| Beat lights | Four dots (or as many as beats in the bar); the current beat is lit. Run whenever the click or the song runs | Both |
| **Into** selector | The song the next take goes into. Menu: every song, then "New song..." | Both |
| **Record take** | The largest button in the tab. Records every live instrument of every player into the Into song as a new take. Shows "Count-in 2" (blinking) during a count-in and "Recording take 4" (solid red) while recording. Pressing it again stops. Keeps today's one-second guard against double presses | Both |

With an empty room: the scene selector reads "No scenes", the arrows and Record take are disabled, and the help line says why.

---

## 4. The room and the markers

### 4.1 What a marker shows

Header (22 px):
- Identity colour stripe down the whole left edge of the marker.
- Player name.
- Phone light: green = this player's phone is connected, grey = no phone, orange = the phone lost contact.
- **Mix** link (Perform and Edit), only on a player with a mix of their own (the first eight players; the Main mix belongs to nobody): a small headphones icon and the word "Mix" at the right end of the header, left of the + in Edit. Quiet (secondary text) until the pointer is over it. A click opens the **Mixes** tab on *Name*'s mix (`04-mixer-and-phone.md`). It changes no sound, does not select the player (it is its own control, so a click on it is not a click on the marker), cannot start a drag, and leaves Perform / Edit and the level lock as they were. The Stage's selected channel is handed over as for the tab. Its words are "Mix" and the hover title "*Name*'s mix" because the destination is called that in the mix selector, and the icon says "headphones" without spending 60 px on the word; at 196 px (narrow markers) the name keeps about 100 px in Edit.
- A player whose mix plays from no output also has the orange line **No headphones chosen** under the header (worded like "No input chosen", short enough for a 196 px marker), and their Mix link is drawn orange too. The two stay separate: the line fixes where the mix plays (Edit, the inspector open at Hears through), the link shows what is in the mix. The line's help: "*Name* hears nothing: their mix is not sent to any headphones yet. Click to choose which headphone output they listen on. · Click: choose". The link's help then adds "*Name* hears nothing yet: click "No headphones chosen" on this marker to choose where they hear."
- Edit only: a drag grip at the left (drag the marker or the gear to move the player) and a plus button at the right (add an instrument or microphone to this player).

One row per instrument (the shared compact channel strip):

| Part | Meaning | Click |
|---|---|---|
| Live light | Green = this is the instrument being played now. Hollow = standby. Microphones and audio sources have no light: they are always on | Click a hollow light to make that instrument live (the player's other instruments go to standby). Works in Perform, because swapping guitars happens mid-rehearsal |
| Name | The instrument's name ("Electric", or the player's own name for it) | Click selects the instrument |
| R | Appears only during a count-in (blinking) and while recording (solid red): this instrument is being recorded | Indicator only |
| M | Mute: silences this channel in every mix. Blue when on; the name and meter dim | Click toggles |
| Level fader | The channel's level, same fader law as the Mixes tab | Drag; Shift fine; double-click 0 dB; scroll |
| Level number | Typed value in dB | Click to type |
| Meter | Stereo, green / yellow / orange-red, peak hold line | |
| Clip light | At the right end of the meter. Stays red until clicked | Click clears; Opt-click clears all |

Under each live row, one line (11 px, dim): **what it plays through**: plugin name, then its preset or kit ("Tone King Imperial MKII · Crunch 2"). This line is also where problems appear, with a coloured dot:

| State | Line reads |
|---|---|
| No input chosen | Orange dot, "No input chosen" |
| Input device not connected | Orange dot, "EFNOTE 5 not connected" |
| Plugin loading | "Loading Superior Drummer 3..." |
| Plugin failed | Red dot, "Tone King could not be loaded" |
| No plugin | "No plugin" |
| Tuner on (**New**) | The note and a small sharp / flat bar replace the right half of the line |

While a take is being recorded the recorded rows carry the red wash, so "who is being recorded" is visible as a block of colour from across the room.

### 4.2 In the room itself

| Action | Result | Mode |
|---|---|---|
| Click an instrument, an amp or a marker row | Selects it (thin light-blue ring on the floor, outline on its row). In Perform nothing else changes; in Edit the inspector follows | Both |
| Double-click an instrument or its row | Opens the plugin's own window. With no plugin: opens Edit and the Sound section | Both |
| Drag a player's gear or marker grip | Moves the player in the room | Edit only |
| Drag an amp | Slides it along the back wall | Edit only |
| Right-click an instrument | The same commands as the inspector, as a menu (nothing is only here) | Edit only |
| Click empty floor | Clears the selection | Both |

### 4.3 Perform and Edit compared

| | Perform | Edit |
|---|---|---|
| Purpose | Playing, recording, listening back | Building and changing the band |
| Toolbar | Scenes, click, tempo, Record take | Adds Add player, Update, Save as new |
| Markers | Live light, mute, level, meter, clip | Same, plus grip and plus button |
| Dragging gear | Off (a stray drag cannot move anyone) | On |
| Inspector, Drum kit editor | Closed and unavailable | Available (I, E) |
| Removing anything | Not possible | Inspector footer |
| Scaling | View menu: 100 / 125 / 150% for reading at a distance | 100% |

P switches. Escape in Edit returns to Perform. An empty room always opens in Edit. Starting Record take does not change mode.

---

## 5. Inspector (Edit, key I)

Shows one player and one of their instruments. Top to bottom:

**Player block** (identity stripe)
- Name field: click to rename the player.
- Phone read-out: "Connected", "No phone" or "Lost contact". Click opens Room and phones with this player's code.

**Instrument list**: the same compact strip rows as the marker, one per instrument and microphone. Click a row to show that instrument below. Last row: **Add instrument or microphone** (menu: Microphone, Audio source (tablet, phone, player), Electric guitar, Acoustic guitar, Bass, Keys, Drums, Vocals; the same choices as today).

**Instrument head**
- Name: what this instrument is called on the phone and in the Mixes tab. Empty goes back to the usual name.
- Picture: which guitar, bass or kit stands in the room. (Today this is fixed when the instrument is added; making it changeable is **New** and small.)
- **Signal chain**: one row of small blocks joined by lines, left to right: input, tuner, plugin, level, mixes. Each block has an on light. Click a block to jump to its section; a block with a problem is orange. This is the at-a-glance answer to "where does my sound go".

**Input**
- Source: the menu that exists today: the interface's inputs, stereo pairs, the second input device, MIDI devices (none, all, one). Devices that are away are listed with "(not connected)".
- When no input is chosen the section opens a short list of free inputs with live meters, so you play and click the one that moves.
- Level in: a meter of the raw input with a peak number (**New**: today there is no input meter).
- Tuner: on / off, with "Mute while tuning" (**New**).
- For an instrument played over MIDI: Activity (last note and velocity) and a **MIDI monitor** button instead of Level in and Tuner.
- Drums only: **Heard as** Plugin / Kit's own sound (the module's own audio on a stereo input pair; **Phone today**).

**Kit setup** (drums on Superior Drummer only): three summary rows, each with a button into the Drum kit editor (section 6): Pads, Hi-hat pedal, Velocity.

**Sound**
- Plugin: the menu that exists today (plugins for this instrument, Other plugins, No plugin, Rescan plugins). The light in the section title is green when the plugin is loaded, red when it failed.
- Window button: opens the plugin's own window.
- Preset: the plugin's presets where Live Room can read them (Neural DSP today), with previous / next. Shows "edited" when the plugin no longer matches the preset. (**Phone today**.)
- Amp shown (guitar and bass on Tone King, Archetype Nolly or Darkglass): Turquoise / Red / Brown / Cream / No amp, or Matches the plugin / No amp.
- Drums: the kit name as read from the plugin, and "changed" when it differs from the kit's defaults.

**Level**: M, fader, typed value, a full-width meter with a scale, peak number. Right after the Main mix row: **Open Main mix**, the Mixes tab on the Main mix with this channel selected (it sits here, not under the player mixes, because the Main mix is the mix it opens).

**Output to mixes**: one row per mix (Main mix, then each player's mix): this channel's level in that mix as a bar you drag, the value, and that mix's output. The player's own mix is in brighter text. (The levels exist today in the Mixes tab and on the phone; showing them here is a second view of the same numbers.)

**Phone**: which device is linked to this player, and a button to show their code.

**Footer** (always visible, apart from everything else): **Save player** at the left (saves the player with instruments, plugins and settings; "Save again" replaces the saved copy). **Remove...** at the right, red text, opens a small menu: Remove *this instrument* / Remove *player*; each asks to confirm and can be undone with Cmd Z.

Sections collapse; a collapsed section shows its value in its header ("0.0 dB", "4 mixes").

Nothing selected: "Nothing selected / Click a player to see their input, plugin and levels."

---

## 6. Drum kit editor (lower zone, Edit, key E)

Opens from the inspector's Kit setup section, from E with a drummer selected, or from Window > Drum notes / Hi-hat pedal / MIDI monitor. Three tabs.

**Header right side:** player · plugin · kit name (changed) · **Back to kit defaults...** (asks: notes, curves or both; **Phone today**) · close.

### Tab 1: Pads and notes (five columns)

| Column | Contents |
|---|---|
| Kit from above | The kit drawn as circles. The selected piece has the light-blue outline; a piece flashes green when hit. Click a piece to select it. Below: **Last heard**: note, velocity, and which piece and way of hitting it plays |
| Pieces | List of the kit's pieces with how many ways of hitting each has. Click to select |
| The selected piece | Title row with the piece's own **Level** (**Phone today**). Then one row per way of hitting it: name · its notes as small boxes · **Learn** · **Learn choke** (cymbals only) · **Clear**. Click a note box to type a note. A row that follows the pedal or a sensor says so and has no Learn. While learning, the row is highlighted and the button reads "Hit the pad..." or "Grab the cymbal..."; Escape stops |
| Velocity curve | On / off. The curve for the chosen drum (or the whole kit): hit strength in, how hard it plays out. Drag the points; recent hits show as green dots so you can see where your playing falls. **Straight** removes the curve. (**Phone today**) |
| Hi-hat pedal | A vertical bar: open at the top, closed at the bottom, with the pedal's current number. Lines mark where each sound begins (Open, Open 2, Half, Closed loose, Closed tight) with their numbers; drag a line to move it. The sound in use now is bold. Tick box: **Hits follow the pedal**. (**Phone today**, except the live bar) |

Each change is saved straight into the plugin; the help line says "Saving..." then the result, in the same sentences as today ("Note 40 · E1 now plays Snare: Rimshot (it played Snare: Center before).").

### Tab 2: Hi-hat pedal trace
Today's Hi-hat pedal window, unchanged in content: the pedal bar, the 20-second rolling picture of pedal messages and hits, the legend (sent on its own / sent with a hit), the verdict line, Pause, Clear, Copy.

### Tab 3: MIDI monitor
Today's MIDI monitor: the list of what arrives from every device, Clear, Copy.

---

## 7. Add player sheet and the first-run guide

**Add player sheet** (Add player, or Shift Cmd N). One page:
- Left: **Saved players** (click one and they are added at once as they were saved; "Forget" appears on the row under the pointer and asks to confirm) and **New player**, six picture tiles: Drums, Electric, Acoustic, Bass, Keys, Vocals.
- Right, for a new player: Name; Input (a short list of free inputs with live meters plus "MIDI" and "Choose later"; the one that hears you is offered); Sound (the best matching plugin is pre-chosen); Hears through (the output for their headphone mix; "Nowhere yet" when unset, "Nowhere yet (every headphone output is in use)" when no output is free); tick box "Show the code for their phone (their own mix)".
- Footer: Cancel, **Add *name*** (Return). Every field has a default, so type-tile then Return is as fast as today's menu.

**First-run guide** (empty state button "Set up the room...", or Help > Set up the room). The same fields, one step per page in a small window:

1. **Choose your audio interface**: list with a judged latency per device; buffer; test tone.
2. **Who is playing?**: name and the six tiles.
3. **Play something**: inputs with live meters; the input that hears the player lights up and is chosen.
4. **Choose a sound**: matching plugins, the kit's own sound (drums), or none; a level and meter to hear it; Open plugin.
5. **How *name* hears**: headphone output, click in their mix, and the phone code. Then **Add another player** (back to step 2) or **Done**.

"Skip setup" on step 1 leaves the empty room with its two buttons.

**Empty room** (nobody added): title "The room is empty", one sentence, buttons **Add player** and **Set up the room...**. The Stage is in Edit; the engine read-out in the shell is already judged (orange for laptop speakers).

---

## 8. Scenes and setlist popover

Click the scene selector. 440 px wide.

- One row per scene: grip (drag to reorder), number, name, linked song, tempo. The current scene has a play mark and the row highlight; the next one says "Next"; a dot marks unsaved changes.
- Click a row: recall. Double-click the name: rename.
- Below the list, for the selected scene: **Linked song** (a song or "No song"; a linked scene takes that song's tempo and makes it the Into song) and **Unsaved** (a plain list of what differs: "Yash · Electric level, John · Bass preset"; **New**).
- Buttons: **Update** (Cmd S; Edit only), **Save as new...**, **Rename**, **Back to saved** (back to the saved scene; **New**), and apart at the right **Delete...** (confirms; undoable).

No scenes yet: "No scenes yet / Set the band up for a song, then save it as a scene." with one button, **Save as new...**.

---

## 9. Narrow windows

Mocked at 1100 px wide with the inspector open, the worst case. (The agreed minimum width is 1240; see Open questions.)

Toolbar items leave in this order as the window narrows: beat lights, Next read-out, Save as new (still in the popover and on Shift Cmd S), the "Into" label, the Add player text (the plus icon stays), the time signature (moves into the tempo field's menu), Update. Perform / Edit, scene selector with arrows, click, tempo, Tap, Into and Record take never leave.

Markers switch to the narrow form when the room is under 900 px wide or when two would collide: live light, name, R, M, meter with clip light. The fader and number go; levels are then set in the inspector, the Mixes tab or by scrolling over the meter. The header keeps the name, the Mix link and (Edit) the grip and +.

The inspector keeps its width and scrolls. The room crops its sides before it shrinks; players are never cropped (the room zooms out instead once a player would leave the view).

---

## 10. States

| State | What you see |
|---|---|
| Playing (signal) | Meters move; live light green |
| Muted | M blue; name, meter and sound line dim to 45% |
| Standby | Row dim, meter off, hollow live light; the gear in the room is grey |
| Selected | Light-blue ring on the floor, 1 px light-blue outline on the row and the marker; marker one shade lighter |
| Clipped | Clip light red until clicked; the help line's message area names the channel and the time |
| No input / device away | Orange dot and words on the sound line; the chain block in the inspector is orange |
| Plugin failed | Red dot and words on the sound line; red light on the Sound section |
| Count-in | R on each live row and the Record take button blink twice a second; the button reads "Count-in 2" |
| Recording | R solid red; red wash on each recorded row; Record take solid red "Recording take 4"; the shell shows take, song, clock and Stop. Add player, Remove, plugin and input choices are disabled, and the help line says "Not while recording: press Stop first". A live instrument left out of the take (no input chosen, with an amp or effect plugin or without; a drum kit or keyboard with its plugin and no MIDI device chosen) has no R and reads "No input chosen: not being recorded" ("No drum kit chosen: not being recorded", "No keyboard chosen: ...") in orange on its row, and one sentence over the back of the room names them all ("Not being recorded: Yash's vocals (no input chosen), Mason's drums (no drum kit chosen).") until Stop |
| Song playing back (Space) | Beat lights run; the shell's play state shows; markers keep working so the band can play along |
| Scene edited | Dot after the scene name; the help line's right end reads "Scene edited" |
| Tuner on (**New**) | Note name and sharp / flat bar on the sound line; M lit if "Mute while tuning" is ticked |
| Phone lost contact | Orange phone light on the marker; a message in the help line |
| Learning a drum note | Row highlighted in the editor; help line "Listening: hit the pad..." |
| Empty room | Section 7 |

---

## 11. Keyboard

Global keys from the direction apply (Space play / stop the song or stop a recording, R Record take, K click, Shift T tap tempo, Page Up / Page Down scenes, Cmd S / Shift Cmd S scenes, Cmd Z undo, Cmd . all sound off, ? help line).

| Key | On the Stage |
|---|---|
| P | Perform / Edit |
| Escape | Stop learning; else close a popover or sheet; else return to Perform |
| I | Inspector (Edit) |
| E | Drum kit editor (Edit, drummer selected) |
| Shift Cmd N | Add player |
| Left / Right | Previous / next player |
| Up / Down | Previous / next instrument of that player |
| M | Mute the selected instrument |
| T | Tuner for the selected instrument (**New**; proposal) |
| Return on a selected row | Make that instrument live (proposal; Return is "go to start" only when nothing is selected) |
| Double-click / Cmd Return | Open the plugin window |
| Delete | Remove the selected instrument (Edit; confirms) |
| Shift Cmd P | Room and phones |

---

## 12. Hover-help text

Name in bold, then the sentence, then actions.

| Control | Help line |
|---|---|
| Perform / Edit | **Perform / Edit.** Perform is for playing; Edit adds the controls for changing the band. Sound is never interrupted. · P |
| Add player | **Add player.** Adds a drummer, guitarist, bassist, keyboard player or singer to the room. · Shift Cmd N |
| Previous / next scene | **Previous scene / Next scene.** Recalls *name*. · Page Up / Page Down |
| Scene selector | **Scene.** A saved setup of the band: who is live, plugins, presets, levels and mixes. · Click: setlist · Cmd S: update |
| Next read-out | **Next scene.** *Name*. · Click: recall · Page Down |
| Update | **Update scene.** Replaces *name* with the band as it is now. · Cmd S |
| Save as new | **Save as new scene.** Keeps the band as it is now as a new scene after this one. · Shift Cmd S |
| Click | **Click.** Plays a click on every beat, in the mixes that have it switched on. · K |
| Tempo | **Tempo.** The song's tempo; the click follows it. · Drag: change · Shift-drag: fine · Click: type |
| Time signature | **Time signature.** Beats in a bar. · Click: choose |
| Tap | **Tap tempo.** Tap in time four times. · Shift T |
| Into | **Record into.** The song the next take is added to. · Click: choose or make a new song |
| Record take | **Record take.** Records every live instrument into *song* as a new take. · R · Space: stop |
| Marker header | ***Name*.** *n* instruments. · Click: select · (Edit) Drag: move in the room |
| Phone light | **Phone.** *Name*'s phone is connected and controls this player. / No phone linked. · Click: show the code |
| Live light | **Live.** The instrument being played now. · Click: switch to this instrument |
| Instrument name | ***Instrument*.** *Name*'s *instrument*. · Click: select · Double-click: open the plugin window |
| R light | **Recording.** This instrument is being recorded into take *n*. |
| M | **Mute.** Silences this channel in every mix. · M · Opt-click: all channels |
| Level fader | ***Instrument* level.** *value* · Level in the Main mix: the room's speakers, and its recordings when played back. Headphones are set in each player's mix. · Drag: change · Shift-drag: fine · Double-click: 0 dB · Click the number: type |
| Meter | **Level.** Peak *value* dB. |
| Clip light | **Clip.** This channel overloaded at *time*. · Click: clear · Opt-click: clear all |
| Sound line | **Sound.** *Plugin*, preset *name*. · Double-click: open the plugin window |
| Gear in the room | ***Name*'s *instrument*.** · Click: select · Double-click: plugin window · (Edit) Drag: move |
| Amp in the room | ***Name*'s amp.** · Click: select · (Edit) Drag: slide along the wall |
| Inspector: player name | **Player name.** Shown in the room, the Mixes tab, on phones and on tracks. · Click: rename |
| Inspector: instrument name | **Instrument name.** What this is called on *name*'s phone and in the Mixes tab. Clear it to go back to the usual name. |
| Picture | **Picture.** Which instrument stands in the room. It changes nothing about the sound. |
| Signal chain block | ***Block*.** *state*. · Click: show this section |
| Source | **Input.** Where *name*'s *instrument* arrives. Play it: the input that hears it lights up. · Click: choose |
| Level in | **Input level.** The raw signal before the plugin. Aim for yellow on loud playing, never red. |
| Tuner | **Tuner.** Shows the note being played. · T |
| Heard as | **Heard as.** The plugin's drums, or the kit module's own sound on its two inputs. |
| Plugin | **Plugin.** What *instrument* plays through. · Click: choose |
| Window button | **Plugin window.** Opens the plugin's own window. · Cmd Return |
| Preset | **Preset.** *Plugin*: the plugin's own presets. *Name* is loaded. · Click: choose · arrows: previous / next |
| Amp shown | **Amp shown.** Which amp stands on the back wall, or none. |
| Mix row | ***Instrument* in *mix*.** *value* · How loud this is in that mix. · Drag: change · Double-click: 0 dB |
| Open Main mix (Level section) | **Open Main mix.** Opens the Mixes tab on the Main mix, with this channel selected. |
| Mix link on a marker | ***Name*'s mix.** What *Name* hears in their headphones. Opens *Name*'s mix in the Mixes tab; nothing changes until you move something there. (No output: *Name* hears nothing yet: click "No headphones chosen" on this marker to choose where they hear.) · Click: open |
| Save player | **Save player.** Keeps *name* with instruments, plugins and settings, to add back later from Add player. |
| Remove... | **Remove.** Takes this instrument, or *name* and everything they play, out of the room. Undo brings them back. |
| Add instrument or microphone | **Add to *name*.** A microphone, an audio source or another instrument. |
| Kit piece | ***Piece*.** *n* ways of hitting it. · Click: select |
| Note box | **Note.** The note that plays *piece: way*. · Click: type a note |
| Learn | **Learn.** Then hit this pad on the kit: the note it sends will play *piece: way*. · Esc: stop |
| Learn choke | **Learn choke.** Then grab the cymbal: the note its choke comes on will play *piece: way*. · Esc: stop |
| Clear | **Clear.** Takes every note away from *piece: way*. |
| Velocity curve | **Velocity curve.** How hard a hit plays for how hard it arrives. Dots are your recent hits. · Drag a point: change · Double-click a point: remove |
| Straight | **Straight.** Removes the curve: hits play as they arrive. |
| Pedal line | ***Sound* begins at *n*.** Where along the pedal's travel this sound starts. · Drag: move |
| Hits follow the pedal | **Hits follow the pedal.** A hit on the hi-hat plays whichever sound the pedal position calls for. |
| Back to kit defaults | **Back to kit defaults.** Puts this kit's notes, curves or both back as the kit came. |
| Setlist row | ***Scene name*.** · Click: recall · Double-click: rename · Drag: reorder |
| Linked song | **Linked song.** Recalling this scene sets this song's tempo and makes it the song takes go into. |
| Back to saved | **Back to saved.** Puts the band back to the saved scene. |

---

## 13. Where every existing function lives now

Nothing the Stage can do today is removed. "Shell", "Settings" and "Menu" entries belong to the shared design and are listed so nothing falls between designers.

### Top bar and setlist bar

| Today | New home |
|---|---|
| Add Member menu: New member (types) | Toolbar > Add player sheet > New player tiles; File > Add player... |
| Add Member menu: Saved members | Add player sheet > Saved players; File > Saved players |
| Add Member menu: Forget a saved member | Add player sheet > Forget on the row |
| Guitar: electric or acoustic asked when adding | Two separate tiles |
| Record Band button, count-in state, clock | Toolbar > Record take; clock and Stop in the shell |
| One-second guard on Record Band | Kept on Record take |
| INTO song chooser, "New song..." | Toolbar > Into selector |
| Transport panel: Play / Stop (click transport) | Click button (K). Space now plays the song |
| Transport panel: Record to WAV files | Folded into Record take; "Also write a WAV file per player" in Settings > Recording |
| Transport panel: "Also record a separate file for each member" | Settings > Recording |
| "Show recordings in Finder" | File > Show song files in Finder |
| Tempo box (up / down) | Toolbar > Tempo field |
| Tap | Toolbar > Tap (Shift T) |
| Time signature menu | Toolbar > Time signature field |
| Beat lights | Toolbar > beat lights |
| Click pill | Toolbar > Click button |
| Scene chips: click to recall | Setlist popover rows; arrows; Page Up / Down |
| Scene chip: double-click to rename | Setlist popover: double-click, or Rename |
| Scene chip menu: Update with the band as it is now | Toolbar > Update; popover > Update; Cmd S |
| Scene chip menu: Move earlier / Move later | Popover: drag the grip |
| Scene chip menu: Delete scene | Popover > Delete... |
| Save Scene | Toolbar > Save as new; Shift Cmd S |
| Previous / next arrows | Toolbar arrows; Page Up / Down (Left / Right now move between players) |
| "No scenes yet..." sentence | Popover empty state; selector reads "No scenes" |
| Device read-out, MASTER, LIMIT, gear | Shell |
| Gear: Audio Settings, Second Audio Input | Settings > Audio. A second input's channels appear in the inspector's Source menu as today |
| Gear: Room and Phones | Shell phones button; marker phone light; inspector Phone section |
| Gear: Allow any plugin on guitars, basses and vocals | Settings > Plugins; the Plugin menu's "Other plugins" group |
| Gear: Rescan Plugins | Settings > Plugins; also last item of the Plugin menu |
| Gear: MIDI Monitor | Window > MIDI monitor; Drum kit editor tab 3; inspector Input > MIDI monitor |

### Room

| Today | New home |
|---|---|
| Room picture, gear, amps, rugs | Kept, toned |
| Name plate: name | Marker header |
| Name plate: plugin name | Sound line under each row |
| Name plate: "muted" | M lit blue, row dimmed |
| Name plate: 2 px level line | Real meter with clip light on each row |
| Name plate: plugin load error, loading | Sound line with red dot / "Loading..." |
| Standby gear shown grey | Kept; the row is also dim with a hollow live light |
| Click to select | Kept (both modes) |
| Drag a player | Edit only |
| Drag an amp along the back wall | Edit only |
| Double-click: plugin window (or plugin menu when none) | Kept; with no plugin it opens the inspector's Sound section |
| Right-click menu: plugin list, Other plugins, No plugin, Rescan | Inspector > Sound > Plugin menu (right-click still offers it in Edit) |
| Right-click: Open plugin window | Double-click; inspector window button; Cmd Return |
| Right-click: Drum Notes and Learn... | Inspector > Kit setup > Edit; key E; Window > Drum notes |
| Right-click: Add / Remove microphone | Marker plus button; inspector > Add instrument or microphone; Remove... for the microphone |
| Right-click: Save / Save again | Inspector footer > Save player |
| Right-click: Remove | Inspector footer > Remove... |
| Empty-stage card | Empty state with two buttons |
| Bottom sentence "Click a band member..." | Help line; inspector empty state |

### Member strip (bottom panel)

| Today | New home |
|---|---|
| Live / Off pill | Live light on the row (marker and inspector) |
| Member name (click to rename) | Inspector player block |
| Instrument name (click to rename) | Inspector > Name |
| Amp menu | Inspector > Sound > Amp shown |
| Plugin menu | Inspector > Sound > Plugin |
| Open Plugin | Inspector window button; double-click |
| Input menu (inputs, stereo pairs, second input, MIDI: none / all / one; "(not connected)") | Inspector > Input > Source, same contents |
| Input tooltip when a MIDI device is away | Sound line and help line |
| MIDI tools: MIDI Monitor... | Inspector > Input > MIDI monitor |
| MIDI tools: Hi-hat Pedal... | Inspector > Kit setup > Trace; Drum kit editor tab 2 |
| Volume slider and number | Level fader and number on the row; inspector > Level |
| Mute | M on the row |
| Save | Inspector footer |
| Add... (Microphone, Audio source, Electric guitar, Acoustic guitar, other types) | Marker plus button; inspector list's last row |
| Remove (member or one instrument) | Inspector footer > Remove... |

### Drum windows

| Today | New home |
|---|---|
| Drum Notes: piece list | Editor tab 1: Pieces column and the kit from above |
| Drum Notes: notes per way of hitting | Editor tab 1: note boxes |
| Learn, Learn choke, Clear | Same row |
| "Follows a pedal or sensor (CC4)" | Same row, in words |
| Last heard line | Under the kit drawing; also inspector > Input > Activity |
| Kit name "(changed)" | Editor header; inspector > Sound |
| Status and result sentences | Help line and Messages |
| Long hint paragraph | Help line on Learn / Learn choke |
| Escape stops listening | Kept |
| Hi-hat Pedal window (bar, plot, legend, verdict, Pause, Clear, Copy) | Editor tab 2, complete; the live bar also in tab 1 |
| MIDI Monitor (list, Clear, Copy) | Editor tab 3 |

### Keys

| Today | New |
|---|---|
| Space: start / stop the click | K for the click; Space plays the song |
| Left / Right, Page Up / Page Down: scenes | Page Up / Page Down: scenes. Left / Right: players |

---

## 14. What a beginner sees first, what an expert can reach

**Beginner, first launch:** an empty room, one title, one sentence, two buttons. "Set up the room..." walks through five small steps where the main trick is "play something and the right input lights up". After that they are in Perform: the band in the room, one mute and one level per instrument, a big Record take. No inspector, no editor, nothing to break. Orange words on a marker tell them what is missing in plain language.

**Regular use:** switch guitars by clicking a live light; mute from the marker; change scene with Page Down; press R to record; Space to listen back.

**Expert:** P for Edit; the inspector's signal chain, input meter, presets and per-mix levels; E for the Drum kit editor with note boxes you can type into, velocity curves and pedal positions; every command in the menu bar with its key; drag to rearrange; right-click for speed.

Nothing is hidden behind a setting. The only switch is Perform / Edit, and it is the first control in the toolbar.

---

## 15. Open questions for the owner

1. **Add player is absent in Perform.** The direction says building controls are absent in Perform, but the shell example draws Add player with Perform on. I followed the rule (Add player shows only in Edit; an empty room opens in Edit). Shift Cmd N still works in Perform and switches to Edit. OK?
2. **Levels on the markers in Perform.** You can move a fader from the room view while playing. Good for quick fixes, but a stray drag changes a level. Options: keep as drawn; or View > Lock levels in Perform (meters and mute only). Which default?
3. **Tuner is new.** The project lead asked for tuner state on the Stage, but the app has no tuner today. It needs engine work. Build it, or drop it from this round?
4. **Desktop gets drum tools that only the phone has today:** velocity curves, hi-hat pedal positions, "hits follow the pedal", per-piece level, back to kit defaults, kit's own sound, and plugin presets. I put them in the Drum kit editor and the inspector because the engine already supports them. Confirm, or keep them phone-only and show them read-only here.
5. **The hi-hat pedal bar** only moves continuously if the kit streams the pedal position. Your `Tests/hat_record.py` check at the kit is still open. If the EFNOTE sends the pedal only with hits, the bar will jump with each hit and the help line should say so.
6. **One docked editor instead of three floating windows.** Drum notes, Hi-hat pedal and MIDI monitor become tabs in the lower zone. If you want one of them on a second screen while playing, we need a "detach" button. Needed?
7. **Narrow window.** I was asked to show 1100 px; the direction keeps the minimum at 1240. At 1100 it works but markers lose their faders. Keep 1240 as the minimum, or allow 1100?
8. **More than four or five players.** Markers are 340 px wide; a sixth player forces everyone to the narrow form. Is three to five the real band size (your notes say one band, one room)?
9. **Solo.** The direction gives the Stage marker M only, but the global S key solos the selected channel. I left S off the marker; if solo is on anywhere, affected rows show the dim blue M. Should the Stage have an S button at all?
10. **Leaving a player out of a take.** Record take records every live instrument. There is no way on the Stage to say "not John this time" other than muting or standby. Wanted?
11. **Scenes and songs.** I added "Linked song" per scene (the direction allows it), a list of what changed since the scene was saved, and Revert. The last two are new. A scene with no song: does it store its own tempo? I assumed yes.
12. **How dark the room is.** I took the render down to roughly half brightness and under half colour so the grey chrome and the markers read clearly. If that loses too much of the room's warmth, the better fix is a new, darker render (evening light) rather than a lighter filter.
13. **Picture choice.** Letting the player change which guitar or kit picture stands in the room is a small new thing in the inspector. Keep or drop?
14. **Return key** on a selected row makes that instrument live, which differs from "go to start" when nothing is selected. Acceptable, or pick another key?
15. **Space** now plays the song on the Stage instead of starting the click (already open in the direction). The click moves to K. From the drum stool, is K reachable enough, or do you want a pedal / MIDI note to toggle it?

---

## 16. Notes for whoever builds it

- Stage-only components are prefixed `st-` in `stage.html` and use tokens only: marker, sound line, live light, signal chain, mix row, Drum kit editor columns, sheet rows, setlist rows. The strip rows, buttons, fields, meters, faders, menus, help line and empty state are the shared ones from `tokens.css`, unchanged.
- The only raw colour values in the mockup are in `mk-` scaffolding, the logo copied from the shell, and the black fades over the room picture.
- The room and gear are the real images from `Assets/` (`room.jpg`, instrument and amp PNGs) with CSS filters standing in for the toning; positions are illustrative.
- A marker row and an inspector list row are the same component with the same data; so is a strip in the Mixes tab. Selecting one selects the others.
