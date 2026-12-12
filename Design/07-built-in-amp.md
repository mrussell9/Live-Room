# The built-in amp: design spec

Phase 3 of `docs/nam-plan.md`, with the owner's answers in its section 8a. Mockup: `Design/mockups/amp.html`, for layout and words only: its head, cab and pedal are flat stand-ins and must not be shown to the owner (the owner, 2026-12-12: "that amp looks terrible"). There are no still pictures until the rendered gear of A16 exists. Rules this follows: `Design/02-direction.md` (above all **one home per setting**), `Design/03-stage.md` revisions U, T and S (the equipment room, the sidebar, the plugin beside it), and the glossary. Its proposed new words are in A12.

**Status:** proposed on 2026-12-12 and reviewed by the beginner-advocate the same day (A15 lists what changed). Revised the same day after the owner saw the mockup: the amp has no name (A12, A14.1), and its pictures are photoreal renders (A16). The engine is being built by plugin-host now. **Nothing here may be drawn before the engine part behind it exists** (A13 lists what each part needs).

**Its name is Neural Amp Modeler**, the name of what it is (the owner, 2026-12-12: "Shouldn't the plugin list just say NAM or Neural Amp Modeler or something"). It is not given a Live Room product name. It is listed like every other plugin: its name, then a grey maker line, **"Built in · plays .nam amp sounds"**. The name also helps players recognise the `.nam` files they add. **NAM** is used only where space is tight (A12). In this spec, "the amp" means this built-in plugin, and "an amp sound" means one `.nam` file.

---

## A1. What it is, in one paragraph

To a player, the built-in amp is a plugin like Tone King or Archetype Nolly. It is first in the plugin list for guitars and basses, it opens beside the sidebar in Gear, and it is saved with the band, in scenes and in presets. It differs in three ways:
- **It is always installed.**
- **Its page is ours:** three pages, Pedals, Amp and Cab, under one strip, in the manner of the Neural DSP plugins.
- **Its sounds are files that players add themselves:** amp sounds (`.nam`) and cabs (`.wav`). The first release has no sounds of its own (8a). The empty state is therefore the first thing every player meets, and it has to teach them (A6).

## A2. Where it shows

Everything in `03-stage.md` U and T holds. The amp opens where every plugin opens: in Sound, to the left of the sidebar.

| Way in | Opens on |
|---|---|
| **Open Neural Amp Modeler** on the sidebar's Sound card, a double-click on the player in the live room, **Sound** on their card | The page the player last looked at in this run of the app, else **Amp** |
| In the equipment room, a click on the **head** | **Amp** |
| In the equipment room, a click on the **pedals** | **Pedals** |
| In the equipment room, a click on the **cab** | **Cab** (new: the cab is a piece of its own; plan 3.2) |
| In the live room, a double-click on the head, pedals or cab | The same pages. A single click opens Gear, as on every piece |
| A phone or a scene changes the amp | Nothing moves. The page in view follows the new values, and the room shows the new head with T4's outline |

- **Turning a page is silent and free.** It never marks anything edited, and it works during a take (plan 2.8). So unlike the Neural DSP plugins (U13), a click on the pedals goes straight to the Pedals page.
- **The fold rule (U3) never applies.** The amp's page can be resized, so the sidebar always stays beside it, down to the smallest window. At 1240 x 660 the space beside the sidebar is 920 x 498: the strip and the page row keep their size, and the pictures below them scale down, keeping their shape.
- **Own window** works as for any plugin (S5): the same view in a window of its own, 1120 x 740 at first, which can be resized. The page shows in one of the two places, never both.
- **Hover lines in the rooms**, two sentences as in U3:
  - "Yash's amp. Crunch, for their electric, the live one. · Click: their gear · Double-click: the amp"
  - "Yash's cab. 2 x 12, for their electric. · Click: their gear · Double-click: the cab"
  - "Yash's pedals. · Click: their gear · Double-click: the pedals"
  - In the equipment room, "Click: the amp" (and the cab, the pedals), as for the other plugins there.

## A3. The page's frame

At 1440 x 900 the place is 1120 x 738. From the top (as built, 2026-12-12; the owner's notes on Neural DSP's strip and MixWave's chain are folded in):

```
+------------------------------------------------------------------------------+
|| INPUT LEVEL |  GATE (on)  |                              | OUTPUT LEVEL  || |
||    (o)      |    (o)      |                              |     (o)       || |
||   0.0 dB    |  -70.0 dB   |                              |    0.0 dB     || |
+------------------------------------------------------------------------------+
| CHAIN 64:        [pedal] ->  [head]  ->  [cab]                               |
|                   Pedals      Amp         Cab         (an off tile: dimmed,  |
|                                                        "Pedals off"/"Cab off")|
|               < Crunch                v >     [Cab (on)] on the Cab page     |
|  THE PAGE: the picture with our knobs on it                                  |
+------------------------------------------------------------------------------+
```

**One surface** (the owner, 2026-12-12: "this is not one warm surface"; rebuilt the same day). Each plate has **one ground colour**: its own wall just above the gear, in the middle (the median of the wall 8 to 32 px above the gear's top over its middle half; on the amp plates, where the head's handle reaches the plate's top, the wall in the plate's top 48 px). The whole page is filled with it, **flat**: behind the strip, the chain, the chooser and the gear. The plate's wall is taken away (the wall is what can be reached from the plate's top and sides through smooth pixels), so only the gear, its floor and its contact shadows are drawn, and their edges fade into exactly that colour over about 12 plate px; anything that reaches the plate's own edge (the floor, the cab under the head) fades over 24 pt there. **No light, glow, vignette or column** anywhere. The strip and the chain have no fill and no band; there is one hairline under the strip, a slightly darker shade of the ground. Dimmed (no sound, a missing one, Cab off), the gear fades toward the same ground, so the surface stays one. On the Pedals page the board is the gear, all of it; its colour along its top is the ground, and the board's top fades into it over 72 pt (a smooth step), so there is no edge where the flat ground meets the board's texture. Checked by numbers (Tests/amp_page.py 10b): the colour behind INPUT LEVEL, behind the chain, beside the chooser and 20 pt above the gear are within 3/255 on every plate. Overlays (the card, the list, the adding panel), pop-up menus and the sidebar stay app chrome (`--lr-bg-*`). Without the pictures (A13), plain `--lr-bg-1`.

**The strip** (96 pt), on every page. **Line work**, in the manner of the amp plugins players know (the owner liked the line style of both references), in our own drawing, no gradients and no 3D: each knob is a flat disc a shade darker than the ground with a 1.25 pt off-white outline, one off-white pointer line, a thin (1.6 pt) arc in the lit colour from the start to the value, and eleven small tick dots outside it. **Input level and Output level have 0 dB at 12 o'clock**, with a slightly larger tick there, and their arc grows from 0 dB up or down; each half of the travel is linear in dB (Input level: -12 to 0 to +12 dB, the same both sides; Output level: -24 to 0 on the left half, 0 to +12 on the right, so a step left is finer than a step right). Each column, centred on its knob: the label above in small capitals, the 40 pt knob, the live value under it, and **a knob's on/off switch under its value** (the Gate's; the owner, 2026-12-12: "under them so that the knob title can be centred above"). Every knob with a switch follows the same rule. Keyboard focus is a thin ring in the lit colour, never the system's blue. A thin vertical meter at each outer edge, 16 pt wide, drawn the same way (a thin off-white outline, the level a bar inside): the input's at the far left, its good zone a faint filled green band with thin green edges, the output's at the far right. Nothing else: no preset row (it is in the sidebar), no transpose, doubler or input-mode controls, no input or output processing sections. **Coaching** under the input meter, in grey: "Play something: the bar should move." until sound arrives; then "Play loud: the bar should reach the green." until it does; then nothing.

| Control | What it does | Words |
|---|---|---|
| **INPUT LEVEL** meter (far left) | Vertical, peak, the good zone a faint green band (where it starts and ends: plugin-host, A13; built with -18 to -6 dBFS, provisional). Red above the zone, latching for 2 s. It reads before the knob | Help, titled with the input ("Input 1"): "How loud Input 1 arrives from your audio interface. Turn up Input 1 on the interface until loud playing reaches the green." Red: "Too loud: turn down Input 1 on your audio interface." |
| **INPUT LEVEL** knob | Engine parameter `input`, -12 to +12 dB, 0 at the start: the instrument made louder or softer before the gate and the amp | Value "0.0 dB". If it is turned while the meter stays out of the green: "This knob does not move the meter. The meter shows Input 1 as your audio interface sends it: turn up Input 1 on the interface first." |
| **GATE** | A knob with its on/off switch under its value; the knob dims while the gate is off. Before the amp. Reads in dB, as the strip's other knobs do | Help: "Silences hiss and hum between notes. Turn it up until the hiss stops when you are not playing." Value "-70.0 dB"; at its lowest the line adds "· lets almost everything through: turn it up until the hiss stops." Double-click: -70 dB |
| **OUTPUT LEVEL** knob and meter (far right) | After everything. Its one job: matching this amp to the player's other sounds | Help: "Sets this amp as loud as the other sounds Yash uses, so switching does not jump. To be heard more in the band, use In the Main mix, top right." Value "0.0 dB" |

**Settled 2026-12-12 (ux-designer, after the architect's review):** the words are **Input level** and **Output level** everywhere: the strip (as INPUT LEVEL, OUTPUT LEVEL), the help line, and the phones' list of the amp's knobs, which takes the parameters' display names (plugin-host renames "Input" and "Output" to them; the ids `input` and `output` stay). The labels read INPUT LEVEL and OUTPUT LEVEL, not INPUT and OUTPUT, because the sidebar beside the page has a row called Input (the interface's input, "Input 1"): the glossary keeps Input for the sidebar's choice of the interface's input and Output for where a mix plays (A12). The small capitals are the owner's direction for this strip and an exception to 02's sentence case; the amp's knob names on the plate are printed the same way.

**Presets are not in the strip.** The plan puts them there, but the sidebar's Preset row already stands beside this page at every window size (it never folds, A2), and one setting gets one home (02 section 2). So **Save as a new preset...** goes in the sidebar's preset menu (A8), and the sidebar's Preset row gains ‹ › to step through presets (A8). When the amp is in its own window, the Stage behind it still shows the sidebar.

**Three loudness controls, three jobs.** Volume (on the head) is the amp's own loudness as you play it; Output level matches this amp to the player's other sounds; **In the Main mix** (top right, as built) is how loud the player is in the band. Each help line points to the next. A double-click puts each back to a value that sounds the same as before it was turned (engine: A13). If plugin-host cannot keep Volume and Output level both meaning something different, Output level's knob goes and its meter stays.

**The chain** (64 pt): the three pages as a short chain in signal order, **Pedals -> Amp -> Cab**, as **line art** (the owner, 2026-12-12: "I preferred the cartoon line work"): our own clean single-weight (1.4 pt) outline drawings of a pedal, a head and a cab (with as many speakers as this cab's look), about 56 x 40, in warm off-white on the surface, in a flat style; arrows between and our full words under them. The gear on the plates stays photoreal. The page in view is full strength with a 2 pt line under its word. A tile whose part is off is dimmed and says so: **Pedals off** while the Boost is off, **Cab off** while a cab is there and switched off, **No cab** while there is none. Every word and drawing is held to 4.5:1 against the surface behind it, on every plate (the app steps the colour lighter or darker until it is).

**The chooser** (44 pt) is filled solid dark warm (`#1d1711` at 70 %, 80 % under the pointer), with the name, arrows and caret in full warm off-white, so it reads on the brightest head. A click turns the page; with the page focused, Left and Right turn pages, and so do 1, 2 and 3. Turning a page changes no sound.

## A4. The three pages

Only what the engine backs (plan 3.1). The knobs are drawn by the app on the stage-artist's pictures, at the places given in their table.

### Pedals

- One pedal, seen from above in the middle of a board: the **Boost**.
- **Drive**: "How hard the Boost pushes the amp. More gives the amp more grit."
- **Tight**: "Takes the boom out before the amp, for a tighter sound with lots of gain."
- **The footswitch** turns the Boost on and off. Its light is green when on and fully dark when off. Help: "Boost on" / "Boost off · Click to turn it on". Under the pedal, always: "Boost on", or "Boost off · click the footswitch to turn it on".
- The pedal's name is printed on it in our words, "Boost". No maker.
- Nothing else is on the board. No empty slots and no "coming soon": delay and reverb are a later phase (8a), and nothing is drawn that does not play.

### Amp

- At the top: **the chooser:** ‹ **Crunch** ▾ ›. The arrows step through the amp sounds, and a click on the name opens the list (A5).
- Below: the head, front on, large. Under it the top of its cab, cut off by the page's foot, so that it reads as an amp standing on a cab.
- Six knobs on the head's panel, named by the app (not printed in the picture), in this order: **Gain · Bass · Middle · Treble · Presence · Volume**.

| Knob | Help (the second sentence is said in grey) |
|---|---|
| **Gain** | "How hard your guitar hits the amp. Each amp sound has its own amount of grit: for a much cleaner or much dirtier sound, choose another amp sound." |
| **Bass**, **Middle**, **Treble** | "More or less low (middle, high) sound. 5 changes nothing." |
| **Presence** | "The very top of the sound: bite and air. 5 changes nothing." |
| **Volume** | "How loud the amp is. It does not change the grit: for that, use Gain." |

- **The knobs read 0 to 10**, as an amp's do. On Bass, Middle, Treble and Presence, 5 is flat. While a knob is pointed at or turned, the help line gives its value and, for the tone knobs, the change in dB: "Treble 6.5 · +2.4 dB". Gain and Volume show only their number.
- The head's lamp and toggle are not switches. Help over them: "The amp is on whenever it has an amp sound."
- Under the chooser, in grey, once per player (for their first amp sound, before the cab's reminder): "This amp sound is a recording of one amp at one setting. Gain and the tone knobs work on top of it." It goes as soon as a knob is touched, and does not come back for that player.

### Cab

The page's help, when the pointer is over the cab: "A cab is a recording of a speaker cabinet through a microphone (other apps call these IRs)."

- At the top, the chooser: ‹ **2 x 12** ▾ ›, and at the right of the same row the switch **Cab** (on/off).
- Below, the cab front on, large, with a microphone on a short stand in front of one speaker.
- **Mic position**, under the picture: **Middle · Halfway · Edge**, as many of them as this cab has files for. Click a word, or drag the microphone: it snaps to the nearest one. The dots on the speaker show where each position is.
  - Help: "Where the microphone points at the speaker. Middle: brighter. Edge: warmer."
  - A cab with one file has no positions to choose: the microphone stands in the middle, and the line reads "This cab has one microphone position." The line stands under the chooser, clear of the microphone's stand.
  - **As built (2026-12-12):** every cab is one file (the engine has no positions yet), so the microphone always stands at Middle with that line, and no position words or drag are drawn.
- **Cab off:** the picture fades toward the ground, the positions go grey, and the line reads "Cab off: you hear the amp without its speaker cabinet. Most amp sounds sound thin and fizzy like this." The switch's help: "Click to hear the amp without the cab." (on) / "Click to hear the amp through the cab." (off).
- **No cab:** "No cab yet: you hear the amp without a speaker cabinet, so it may sound thin and fizzy. Add a cab above."
- **An amp sound that includes its speaker** (plan 2.4, `gear_type`): the cab turns off by itself and the line reads "This amp sound already includes its speaker, so the cab is off. Turn it on to add a second one." The switch still works.

### All three pages

**The knobs**

| Action | Result |
|---|---|
| Drag up or down | Turns the knob |
| Shift-drag | Turns it finely |
| Double-click | Back to its starting value: 5 on the tone knobs; Gate -70 dB; Input level 0 dB; Volume and Output level to the value that sounds as loud as before (A3) |
| Scroll | Turns it |
| With the knob focused, Up and Down | Turn it in 0.1 steps (Shift: 1) |
| Tab | Moves to the next knob, page after page |
| VoiceOver | "Gain, 6.5 of 10, Amp page" |

**During a take** every knob, the Boost, the Mic position and the Cab switch work, as do the choosers for amp sound and cab (they are settings changes like an amp preset: plan 2.8). If qa-tester's measurement fails and plugin-host refuses a change of sound during a take, those two choosers go grey with "Not while recording: press Stop first." **Add amp sounds...** is always grey during a take, because checking a file costs processing.

## A5. Choosing an amp sound or a cab

A click on the chooser's name opens **the list**. It is our own popover, drawn under the chooser and 320 wide, not a system menu, so that it can hold pictures and a button:

```
  Amp sounds                         (the band's, on this computer)
  [head] Clean            ✓
  [head] Crunch
  [head] Big high gain
  ------------------------------------------------
  + Add amp sounds...
```

- The rows are the amp sounds the band has added, in the order they were added. Each has its small head picture (the look chosen for it) and its name. The one playing is ticked.
- **One click chooses** and the list stays open, so several can be tried (as in T5's plugin list). Up and Down choose too. Escape, a click outside, or Return closes the list.
- **The sounds are the band's.** A sound one player adds can be chosen by every player, and a phone shows it too. The list's grey caption says so: "Every player can use these."
- **The row under the pointer shows "..."** at its right (as in T5). A click on it, or a right-click on the row, gives **Rename...** and **How it looks...** (the head pictures, A7). The name and the look are the band's for that sound.
- **Remove from the list...** is *not* drawn in the first release. A scene or preset may still name the sound, and the engine has no rule for that yet (A13).
- The cab's list is the same, with cab pictures, headed **Cabs**, ending in **+ Add cabs...**.
- **Previous and next** (‹ ›) step through the same list without opening it, and wrap round.

## A6. The empty state: a player with no sounds yet

This is what every player sees first in the first release. Choosing the built-in amp works at once and is never an error. It is a guitar with no amp sound yet, said plainly.

**What plays:** with no amp sound, the amp passes the guitar through its Gate, Boost and tone knobs, and through the cab if one is chosen, at an even level. It is never silent. (Engine requirement: A13. Until plugin-host confirms it, the sentence below says whatever the engine really does.)

**The Amp page, empty:**
- The plain head is drawn at 40 %, with its knobs working and in view: nothing covers them.
- Between the chooser and the head, a card 560 wide (the head moves down to make room):

> **No amp sound yet**
> An amp sound is a small file (.nam) made by recording a real amp. Add yours here. (If it came as a .zip, open it first.)
> Most amp sounds also need a cab (.wav), on the Cab page.
> **[Add amp sounds...]**   or drop .nam files on this page
> Until then you hear the guitar as it comes in, through the tone knobs.

- The chooser reads ‹ **No amp sound** ▾ ›, and its list holds only **+ Add amp sounds...**.

**The Cab page, empty:** the same card, headed **No cab yet**:

> A cab is a small file (.wav) made by recording a real speaker through a microphone. Most amp sounds need one: without it they sound thin and fizzy.
> **[Add cabs...]**   or drop .wav files on this page

**The sidebar's Sound card** says "No amp sound yet" in grey under the name. This is not orange: it plays, and nothing is broken. The live room draws the plain head on its cab.

**Where to find sounds** is not said (the owner, 2026-12-12: "We do not need to tell them where to get them just that they don't have any."). The card names no website and gives no search words.

**After the first amp sound, with no cab yet:** the help line says "Add a cab too: without one most amp sounds sound thin.", and the Cab page shows its empty card.

## A7. Adding amp sounds and cabs

**Ways in:**
- **+ Add amp sounds...** in the list or on the empty card. This opens the system file chooser, filtered to amp sound files (.nam), and several files can be chosen at once.
- **+ Add cabs...** does the same for .wav files.
- **Dropping files** anywhere on the page. While the files are dragged over it, the page shows "Drop to add 2 amp sounds", or "... 1 amp sound and 1 cab". A dropped `.nam` is an amp sound and a `.wav` is a cab. A `.zip`: "This is a .zip. Double-click it to open it, then drop the .nam and .wav files from inside." Any other file: "Only .nam and .wav files can be added here."

**The adding panel.** It is shown over the page, 520 wide and centred, with one row per file.

| Part | Holds |
|---|---|
| Title | **Add amp sounds** (or **Add cabs**, **Add amp sounds and cabs**; the button carries the count) |
| Each row | The name, from the file name and ready to change (a refused file's name is plain text) · its state · for an amp sound, **How it looks (picture only)**: the generic heads, the plain one chosen at first |
| States | "Checking..." (a spinner, at most a few seconds) · "Ready" · or one refusal sentence, in orange: |
| | "This file is not an amp sound Live Room can read: it may be damaged. Get the file again, or choose another." (a cab: "This file is not a cab Live Room can read: ...". A wrong ending is caught before: "Only .nam and .wav files can be added here.") |
| | "This amp sound is stereo. The built-in amp takes sounds made in mono. Look for a mono version of it." |
| | "This amp sound was made for 44.1 kHz. The built-in amp takes sounds made for 48 kHz. Look for a 48 kHz version of it, or choose another." |
| | "This amp sound is too heavy to play live with a whole band. Look for a smaller version of it (often called lite or feather), or choose another sound." |
| | Every refusal says what to do next. "48 kHz" and "44.1 kHz" never break across lines (a no-break space). |
| | "The band has this sound already, as Crunch." (the same contents under another name) |
| Foot | "Live Room keeps its own copy, so the sound stays if you move or delete your file." · **[Cancel]** **[Add 2 sounds]** (counts only the ready ones; grey until one is ready) |

- **After Add,** the first sound added starts playing for this player (they added it from their own page), and the others join the list. Under the chooser, for 4 seconds, the page says "Yash's electric now plays through Crunch." in the lit colour, and the help line says it too, with "1 more sound was added to the list."
- **A refused file** stays in the panel with its sentence, and is left out. It is never added half-way.
- **The same sound twice** is never added twice. If the panel had only that row, Add reads **Choose Crunch** and only chooses it.

## A8. Presets and "Put my edited ... back"

**The sidebar's Preset row** (T5) works as for the Neural DSP plugins: `presets::` gains a branch for this plugin (plan 2.8). For this amp the row gains **‹ ›** at its right to step through the band's presets, and while it reads *edited* a link under it, **Save as a new preset...**. The menu:

```
  Put my edited Crunch rhythm back          (only after a preset replaced an edited one, as today)
  ------------------------------------------------
  Clean bright
  Crunch rhythm   ✓
  ------------------------------------------------
  Save changes to Crunch rhythm             (only when a preset of the band's is edited)
  Save as a new preset...
```

- **A preset holds everything on all three pages except Input level and Output level:** the amp sound, the cab and Mic position, every other knob and switch. **Input level and Output level stay with the player** (the owner, 2026-12-12: "Keep with player"): they are kept in the player's settings and scenes, loading a preset never moves them, and turning them never makes the preset read *edited*. Their help lines say so: "It stays with Yash: presets do not change it."
- **The band's presets:** saved presets belong to the band. Every player with the amp sees them (in `<data folder>/Amp presets/`). Bundled presets, when there are any, are listed first under a grey line, "Built in", and cannot be overwritten.
- **Save as a new preset...** turns the Preset row into a field reading "New preset's name", with **Save** and **Cancel** beside it. Return saves. A name the band has already gets "There is a preset called Crunch rhythm. Replace it?" with **[Replace]** **[Cancel]**.
- **Edited:** the Preset row's grey "edited" after the name, as built.
- **Save changes to Crunch rhythm** when no other player has that preset chosen now: it saves, and the help line says "Saved for every player." When another player has it chosen now, it asks first:
  > Save changes to Crunch rhythm? John uses it too, and John's sound changes as well.
  > **[Save for everyone]** **[Save as a new preset]** **[Cancel]**

  (The owner decided on 2026-12-12 that presets are the band's: A14.5.) The app knows no one's gender, so the sentence repeats the name; for more than one player: "John and Mason use it too, and their sounds change as well."
- **Put my edited ... back:** brings back the edited sound, every knob and switch of it with its amp sound and cab, as for any plugin; **Input level and Output level stay as the player has them now** (plugin-host, 6db8ec9). A scene still puts both back.
- **No presets yet:** the row reads **No preset**, and its menu holds only **Save as a new preset...**.
- **A preset naming a sound the band does not have** (made on another computer): it loads, and the amp is as A9 describes.

## A9. A sound that is missing

A band file can come from another computer without its sounds (plan 2.4). In that case the instrument is silent, as with a missing plugin, and every place says the same thing in S3.1's way:

- **The sidebar's Sound card** is orange: "Yash's electric is silent: the amp sound Crunch is not on this computer." **[Find the file...]**
  - Find the file... opens the file chooser. The right file is recognised by its contents, whatever it is called, and plays at once.
  - Any other file: "That is not Crunch. Choose Crunch's file, or another amp sound."
- **The Amp page:** the head at 40 %, with the same card between the chooser and the head (as in A6, nothing covers the knobs), plus **Choose another sound** (opens the list).
- **The cab** is the same: "the cab 2 x 12 is not on this computer". Here the instrument is not silent: it plays with the cab off, and the line is grey: "Playing without its cab until it is found."
- The help line and **1 to fix** count the missing amp sound as they count a missing plugin. The take still records the player, silent, as for a missing plugin.

## A10. The sidebar and the plugin list

- **The plugin list (T5):** the built-in amp is the first row under "Made for electric" (and bass). Picture: the plain head. The row reads **Neural Amp Modeler**, with the grey maker line "Built in · plays .nam amp sounds", the same pattern as every other row (name, then maker). While the band has no amp sounds yet the grey line reads "Built in · no amp sounds yet". Never "missing on this Mac".
- **Choosing it** works like any plugin: T6's kept settings, **Put ... back**, "The sound changed: Neural Amp Modeler."
- **The instrument's row** in the sidebar shows the plugin's name as for any plugin: "Electric / Neural Amp Modeler".
- **The Sound card:** the rendered head on its cab (A16). The name, **Neural Amp Modeler**, and below it, where other plugins have their maker, what is loaded: "Crunch · 2 x 12" (with no amp sound: "No amp sound yet", in grey). Then **Open Neural Amp Modeler** (**Close Neural Amp Modeler** while it shows), **Change...** and the Preset row.
- **Credits** (03 P10, Live Room > Credits...) gains a section, **The amp**, read from the amps' `credits.json` (plan 4.1), with the licence notices the code's licences require. Each entry: what it is in our words, the author, the licence, and the full licence text behind a disclosure:
  - **NeuralAmpModelerCore**: "Runs the amp sounds." Steven Atkinson and contributors. MIT. The copyright line exactly as in the LICENSE file of the pinned version (v0.6.2).
  - **nlohmann/json**: "Reads the amp sound files." Niels Lohmann. MIT (if it arrives inside Core's tree, plan 1).
  - **Eigen**: "The arithmetic behind the amp." The Eigen authors. MPL-2.0, unmodified, with a link to its source.
  - Each amp sound or cab that comes with Live Room, if any (plan 4.1).
  architect keeps the licence table (plan 1); plugin-host checks the names and copyright lines against the pinned sources.
- **How it looks (picture only)** in the instrument's row is unchanged: it is the guitar's picture. The head's look belongs to the amp sound (A5), and there is no **Amp colour** for this amp (plan 3.2).

## A11. The phone, briefly

The phone's plugin page (the one reached by **Edit Tone King Imperial MKII X ›** today) becomes **Edit Neural Amp Modeler ›**, and the page's title is **Neural Amp Modeler**, with "Yash · Electric · Crunch" under it. Where a phone row is narrow (the player list's one-line rows) it says **NAM**. Its layout uses the same parts as the current phone pages (`Design/04-mixer-and-phone.md`):

- At the top, the preset with ‹ › and EDITED, as today.
- **Input level** (meter only), then **Gate** (on/off and a slider) and **Output level** (a slider).
- Three tabs: **Pedals · Amp · Cab**.
  - **Pedals:** Boost on/off, Drive, Tight.
  - **Amp:** the amp sound as a list to pick from (names with their small head picture), then the six sliders with **Volume first**, then Gain, Bass, Middle, Treble, Presence.
  - **Cab:** the cab as a list, Cab on/off, and Mic position as a three-way switch.
- **Adding sounds is the computer's.** The phone's empty state reads: "No amp sounds yet. Add them on the computer: Yash's gear, Open Neural Amp Modeler, Add amp sounds..."
- A missing sound is said in the same words as on the desktop.

Protocol: `amps`, `cabs`, `amp`, `cab`, `mic`, `ampSound`, `cabSound` (plan 2.8). mobile-app draws it in phase 6.

## A12. Words

**Proposed additions to `docs/glossary.md`:**

| Use | Means | Do not use |
|---|---|---|
| **Neural Amp Modeler** (**NAM** where space is tight) | The amp built into Live Room, under the name of what it is (the open-source NeuralAmpModelerCore). Offered first to guitars and basses. Plays amp sounds (.nam) and cabs that players add. Its maker line: "Built in · plays .nam amp sounds". **NAM** only where a row is too narrow for the full name, such as the phone's narrow rows | Live Room Amp, "Built-in amp" as a name, "our amp" |
| **Amp sound** | One `.nam` file: a recording of one real amp at one setting. The band's, chosen on the Amp page. "amp sound files (.nam)" where the file type must be named | Model, capture, profile, NAM, tone |
| **Cab** | One `.wav` file: a recording of a speaker cabinet through a microphone. Chosen on the Cab page. **Cab off**: the amp sound plays without one | IR, impulse response, cabinet sim, speaker |
| **Mic position** | Where the cab's microphone points at the speaker: **Middle**, **Halfway**, **Edge**, as many as the cab has files for | Mic placement, cap, cone, distance |
| **Add amp sounds...**, **Add cabs...** | Adds files the player has. The one name for these buttons everywhere: the list, the empty cards, the phone. Live Room keeps a copy in the band's folder | Import, load, upload, "Add your own sound" |
| **Pedals**, **Amp**, **Cab** (pages) | The built-in amp's three pages, turned by the row of pictures. Turning a page changes no sound | Tabs, sections, FX, stompbox |
| **Boost** | The pedal on the Pedals page. Its knobs are **Drive** and **Tight**, and it has a footswitch | Overdrive, TS, clean boost |
| **Gain** | On the built-in amp: how hard the guitar hits the amp | Drive (that is the Boost's), input |
| **Volume** | On the built-in amp: how loud it is, with no change to the grit | Master |
| **Presence** | The amp's knob for the very top of the sound | |
| **Gate** | Silences hiss and hum between notes. A knob and a switch, in the strip | Noise gate, expander, threshold |
| **Input level**, **Output level** | The strip's meter of what arrives, with its good zone, and its last level knob, which matches this amp to the player's other sounds (A3). Not **Input** (the sidebar's choice of the interface's input) and not **Output** (where a mix plays) | In, Out, Calibration, dBu |
| **No amp sound yet**, **No cab yet** | The empty states. Never orange: the amp plays | Error, missing (for this case) |
| **Find the file...** | For a sound the band file names but this computer does not have | Relink, locate |

**Words that do not appear:** NAM (except as the short name, above), model, capture, IR, impulse response, A1, A2, Lite, Full, calibration, dBu, threshold, fingerprint and `gear_type`. Credits carries the notices (A10, Credits).

**Two exceptions:** the Cab page's help says "(other apps call these IRs)", once; and the too-heavy refusal says "(often called lite or feather)", because that is what the smaller files are called where players get them. Neither is ever used as the app's own word.

## A13. What others must provide

| Who | What | Needed for |
|---|---|---|
| **plugin-host** | With no amp sound, the amp passes the input through Gate, Boost, tone and cab at an even level, never silent. Or say what it does, and A6's last sentence says that | A6 |
| | The Input level good zone (dBFS from and to), and a meter value for it | A3 |
| | Volume and Output level each with a starting value that sounds as loud as before it was turned (loudness matched to the dry input, or to the sound's own loudness). If both cannot mean something different, say so and Output level becomes a meter only | A3 |
| | Which other players have a preset chosen now, for the Save question | A8 |
| | A dropped `.zip` told apart from other files | A7 |
| | Each cab's number of Mic positions, and which is which (Middle, Halfway, Edge) | A4 |
| | Rename and How it looks for a sound, kept for the band (the sound index) | A5 |
| | "Remove from the list": what happens to scenes and presets naming the sound. Until there is a rule, not drawn | A5 |
| | The checks on arrival, each with its reason, so that the panel can give its sentence (A7). A duplicate is told by its fingerprint | A7 |
| | `presets::` for this plugin: list, status, load, save, replace, the band's folder | A8 |
| | Whether choosing another amp sound is allowed during a take (qa-tester's measurement) | A4 |
| | The page in view as the view's own state, with `showPluginPage` setting it | A2 |
| **stage-artist** | Generic heads (how many is the owner's, A14), the cabs, one Boost pedal from above, the page's background and a knob in two sizes. One knob table per head, giving the six knobs' centres; every head has its six knobs in one row on its panel, so the app's words always fit. Small pictures for the list (head, cab) and the page row (pedal, head, cab: 56 x 40). The plain head is the default | A3, A4 |
| **companion-sync, mobile-app** | A11 | Phase 6 |
| **qa-tester** | `Tests/amp_page.py`: every page in every state of A4 to A9 at 1440 x 900 and 1240 x 660; the clicks of A2; a page turned during a take; adding refused files | Phase 5 |

## A14. Open for the owner

1. **The name. Decided by the owner, 2026-12-12:** first no Live Room name ("why are we naming it?"), then: "Shouldn't the plugin list just say NAM or Neural Amp Modeler or something". It is **Neural Amp Modeler**, NAM where space is tight, with the maker line "Built in · plays .nam amp sounds" (A10 to A12).
2. **Heads** (A16 gives the stage-artist's brief for them). One look per amp sound is impossible, because players add the sounds. The proposal is **four heads**: plain, bright (a clean amp's look), dark (a high-gain look) and bass, plus **four cabs**: 1 x 12, 2 x 12, 4 x 12 and bass 4 x 10. A player picks the head for each sound they add. More heads cost more pictures.
3. **The picture budget** (plan 4.2): 25 MB for the rooms and 12 MB for the page. The page needs each head and cab front on, large, once, plus a pedal and a background. With four heads and four cabs that should fit in 12 MB, to be confirmed by the stage-artist.
4. **Where to find sounds. Decided by the owner, 2026-12-12:** "We do not need to tell them where to get them just that they don't have any." No website and no search words: the empty card says only that there are no amp sounds (or cabs) yet, with the Add button (A6).
5. **Presets shared by the band. Decided by the owner, 2026-12-12:** shared by the band. A preset one player saves is every player's, and saving one another player is using now asks first (A8).

## A15. The beginner-advocate's review (2026-12-12), and what changed

All fifteen points were taken, point 1 then undone by the owner's decision on A14.4 (2026-12-12). A14.4 and A14.5 are now decided (A14).

| # | The review said | What changed |
|---|---|---|
| 1 | The empty card gives no idea where to look | Search words were added, then taken out: the owner decided the app says only that there are none yet (A14.4, 2026-12-12). The A12 exception for them went too |
| 2 | Zips | A dropped .zip gets its own sentence; the card says "(If it came as a .zip, open it first.)" (A6, A7) |
| 3 | A cab is needed too | The empty card says so; after the first amp sound with no cab, the help line asks for a cab (A6) |
| 4 | Refusals must say what to do | Every refusal now ends with a next step; "48 kHz" never breaks (A7) |
| 5 | "Yash hears his guitar" | "you hear the guitar"; the Save question is built without a gendered word (A6, A8) |
| 6 | The cards covered the knobs they said still work | The empty and missing cards sit between the chooser and the head; the knobs are in view (A6, A9, mockup) |
| 7 | Saving a preset someone else is using | A question with Save for everyone / Save as a new preset / Cancel; otherwise "Saved for every player." (A8; presets are the band's, the owner's decision on A14.5) |
| 8 | Rename hidden under right-click | A "..." on the row under the pointer (A5, mockup) |
| 9 | Three loudness controls | Each has one job and its help points to the next; Output level matches this amp to the player's other sounds; double-click returns to the same loudness; Output level falls back to a meter if the engine cannot keep both (A3, A4, A13) |
| 10 | Presets in the sidebar | Kept; the Preset row gains ‹ › and a visible Save as a new preset... while edited (A3, A8, mockup) |
| 11 | Words | Gate reads 0 to 10 with dB in its help; the input meter names the input; the Cab help says "(other apps call these IRs)" (A3, A4). **As built:** Gate reads in dB, as the strip's other knobs do, with a plain line at its lowest (A3); waiting on the owner's word on Gate before this row is final |
| 12 | The plugin list with no sounds | Its grey line says there are none yet, and what plays until then (A10; "download" left out after A14.4) |
| 13 | The first sound's confirmation | Said on the page under the chooser for 4 s, as well as in the help line (A7) |
| 14 | Button names | **Add amp sounds...** and **Add cabs...** everywhere (A5 to A7, A11, A12) |
| 15 | The phone | Volume first among the sliders (A11, mockup) |
| | **After the owner saw the mockup (2026-12-12)** | No Live Room name: it is listed as **Neural Amp Modeler** (NAM where tight), maker line "Built in · plays .nam amp sounds", with a Credits entry for NeuralAmpModelerCore and its libraries (A10 to A12, A14.1). The flat drawn gear is retired; the page waits for the renders of A16 |

## A16. The page's pictures: the brief for stage-artist

The owner's verdict on the drawn gear (2026-12-12): "that amp looks terrible". The page's amp must look as real as Neural DSP's pages: **rendered, photoreal, generic gear**, front on, in the same light family as the rooms. Nothing in this section is drawn by the app except the knob names, the mic position dots and the page's controls (strip, page row, chooser). Same rules as the rooms: no maker's name, logo, badge, script plate or recognisable trade dress (no maker's panel layout, grille cloth pattern or piping); commercial-safe licences for every texture and model.

**Light.** The rooms' light family: warm key from upper left, soft fill, a dark stage-like floor and back, gentle falloff to the edges. The amp reads as standing in the room, not on white.

**Views (one camera per page, front on, eye level with the panel, a long lens so the front is nearly flat and knobs are not distorted):**

| Page | In view |
|---|---|
| **Amp** | The head, large, front on, its control panel the main subject; under it the top of its cab, cut off by the frame's foot, so it reads as a head on a cab |
| **Cab** | The cab, front on, grille large, with a dynamic microphone on a short stand in front of one speaker. The grille cloth thin enough that the speakers show faintly behind it, so the mic positions make sense |
| **Pedals** | A dark pedalboard seen from above, at a slight angle, with one **Boost** pedal in the middle: two knobs (Drive, Tight), a footswitch, one LED, the word "Boost" printed on it. Nothing else on the board |

**Gear to render (as proposed in A14.2, the owner to confirm the count):**

| Heads | Look |
|---|---|
| **Plain** (the default) | Black tolex, dark grille, brushed metal panel, black knobs |
| **Bright** (a clean amp's look) | Light cream tolex, light wheat grille, bright metal panel, cream or black knobs |
| **Dark** (a high-gain look) | Black textured tolex, black metal mesh front, black panel, black knobs with a light pointer line |
| **Bass** | Dark grey, a deeper head, plain panel |

| Cabs | |
|---|---|
| **1 x 12** | Open back, shown front on |
| **2 x 12** | Closed back |
| **4 x 12** | Closed back, straight front |
| **Bass 4 x 10** | Closed back |

Each cab matches every head in width or sits naturally under it (the Amp page shows the head on the top of the cab chosen on the Cab page). Cabs come in the plain colours, and also in the bright head's colours if the budget allows.

**Every head has the same panel plan:** an input jack at the left, then **six knobs in one row** at even spacing (Gain, Bass, Middle, Treble, Presence, Volume, in that order), then an **ON light**, then the power switch. The knob names are drawn by the app under each knob in the panel's print colour, so the panel carries no words; a 0 to 10 scale printed round each knob is welcome. The app reads the knob centres from a table.

**The knob style:** a real amp knob, about 25 mm across: a skirted black bakelite knob with a knurled side, a flat top with a white pointer line, and a slight sheen from the key light. One style on the plain, dark and bass heads; the bright head may use a lighter cap. The Boost's knobs are smaller (about 18 mm) in the same style.

**Layers (each one a separate image, aligned to the plate):**

| Layer | Why |
|---|---|
| **The plate** for each head on each cab, each cab with its mic, and the board with the pedal: everything that never moves, with the knob skirts' shadows but no knob caps | The page's background |
| **Knob filmstrip**: the knob cap rendered from the page's camera in the page's light, **101 frames** from 0 to 10 (a 300 degree turn, 7 o'clock to 5 o'clock), with its own contact shadow on a transparent ground. One per knob style and size | Knobs that turn, with the light staying put on the cap as it turns, as real |
| **ON light**: off and on (the on frame with its glow, to be added over the plate) | Lit when the amp plays; dark with no sound (A6) |
| **Footswitch**: up and pressed, with its shadow; the Boost's **LED** off and on (with glow) | The Boost on and off |
| **The microphone**: one layer per mic position (Middle, Halfway, Edge) for each cab, the mic and its stand with their shadow on the grille | Mic position, so the shadow falls rightly at each place |
| **Cab off**: none; the app dims the plate | |

**Sizes.** At 1440 x 900 the page's picture area is 1120 x 568 points (below the strip, page row and chooser), so the plates are **2240 x 1136 px** (2x), JPEG, and the app scales them down for smaller windows (920 x 498 at 1240 x 660) and up a little for larger ones. Masters at 4x stay in `art/`. Knob frames: **112 x 112 px** (2x of 56 pt) for the amp knobs and **88 x 88 px** for the Boost's, packed as one strip image per style, PNG with alpha. Lights, footswitch and mic layers at the plate's 2x scale, cropped to their area with their offset in the table.

**Small pictures**, from the same renders: the page row (pedal, head, cab) at **112 x 80 px**; the list's thumbnails (each head, each cab) at **88 x 60 px**; the Sound card's head on cab at **168 x 120 px**. All at 2x.

**The table** (JSON, beside the pictures, as for the rooms): for each plate its file, size and, in plate pixels, the six knob centres and radius, the ON light, the input jack, the footswitch and LED, and each mic position's centre on the speaker (for the dots).

**Budget:** the page's pictures within 12 MB (plan 4.2): about 4 heads x 4 cabs plates if every head is rendered on every cab, so stage-artist may instead render heads and cabs as separate plates that the app stacks (the head plate with its foot, the cab plate's top), which cuts it to 4 + 4. stage-artist to choose and say which.

**Until the renders exist** the page is not shown to the owner. The mockup's flat drawings are only for layout.

