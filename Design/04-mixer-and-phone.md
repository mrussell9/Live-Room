# Mixes tab and phone remote: design spec

Mockups: `Design/mockups/mixer.html` (six desktop states at 1440 x 900) and `Design/mockups/phone.html` (nine phone screens at 390 x 844). Both are static pages built on `tokens.css`. Their sources are `Design/mockups/src/build_mixer.py` and `build_phone.py`; run either to rebuild its page.

This spec follows `02-direction.md`. Where it adds something the direction does not have, it says **New**. Where the engine has to learn something, it says **Engine**. Words are from the direction's glossary: player, instrument, channel, Main mix, *Name*'s mix, Output master, click, take.

---

## Part 1. Mixes tab

The tab is called **Mixes** on screen (tab button, View > Mixes, Cmd 2, help texts): it holds the Main mix and one mix per player. It was "Mixer" until the owner renamed it; the code keeps `MixerPanel`, `cmdMixer`, `mixertab`. The Studio's **Song mixer** keeps its name.

**Ways in.** The tab button or Cmd 2 (the Main mix, the Stage's selected channel handed over); the Stage inspector's **Open Main mix**, in its Level section (the Main mix, that channel selected); the **Mix** link in a player's marker header on the Stage (that player's mix, the Stage's selected channel handed over as for the tab, nothing else changed; Perform and Edit alike, see `03-stage.md` 4.1).

### 1.1 The idea in one paragraph

You choose whose mix you are working on in the toolbar: the Main mix (what the room hears and what is recorded) or one player's headphone mix. The same row of channel strips then shows that mix. When it is a player's mix, the screen changes colour in three places so it cannot be mistaken for the Main mix. A second view, the Send overview, shows every channel in every mix as one grid for the person at the Mac. On the right, always in the same place, sit the strip of the mix you chose and the Output master.

### 1.2 Layout regions (1440 x 900 window)

| Region | Size | Holds |
|---|---|---|
| Shell strip | 36 px high | Unchanged from `shell.html` (tabs, recording state, engine, phones, Output master, settings) |
| Mixes toolbar | 32 px high | Mix selector · More me · Copy mix from · Output and click of the chosen mix · Strips / Send overview · Wide / Narrow · Inspector |
| Mix header band | 26 px high | Name of the chosen mix, one line of facts, warnings at the right. Tinted in a player's mix |
| Channel area | fills the rest; 760 px high at 900 | Groups of strips, one group per player, then a Room group. Scrolls sideways when full |
| Group header | 20 px high, as wide as its strips | Collapse arrow, player name, phone mark, 3 px identity stripe at the left |
| Channel strip | 84 px wide (Wide) or 44 px (Narrow) | The shared strip, section 1.4 |
| Pinned strips | 2 x 100 px at the right edge | The chosen mix's own strip, then the Output master. Never scroll away |
| Inspector | 264 px, right, toggled with I | The selected channel or the selected mix |
| Hover-help line | 22 px | As everywhere |

Fader length is capped at 500 px. On a tall window the spare height opens as blank strip above Pan, not as longer faders (the audit's "one fader runs the full window height").

With three players (nine channels) the Wide view uses 760 of 1236 px; the rest is plain background. Narrow fits 26 channels without scrolling with the inspector closed.

### 1.3 Toolbar, left to right

| Control | What it does | States |
|---|---|---|
| **Mix selector** | One button for the Main mix, then one per player in Stage order. Each has the player's identity stripe at its left edge and a phone mark | Chosen: lit (neutral). Phone mark: grey = no phone, green dot = that player's phone is connected, ring round the dot = being adjusted from the phone right now |
| **More me** | A short horizontal fader with a centre mark, and a typed dB field. Raises (or lowers) the player's own channels against everyone else, in this mix only. Range -12 to +12 dB, 0 at centre | Disabled in the Main mix (help line says "Choose a player's mix to use More me") |
| **Copy mix from** | Menu: Main mix, each other player's mix. Replaces this mix's channel levels and pans with the chosen one's. Undoable. Also holds "Reset to Main mix" | Disabled in the Main mix |
| **Output** | Menu of the interface's outputs: Off, single outputs, stereo pairs (as today). Shows the chosen mix's output | Orange text when Off or shared |
| **Click** (metronome icon) | Whether this player hears the click | Lit = on. Disabled in the Main mix (the Main mix has no click today) |
| **Strips / Send overview** | Switches the channel area between faders and the grid | G toggles |
| **Wide / Narrow** | Strip width | Disabled in the Send overview |
| **Inspector** | Opens the right panel | I toggles |

Output and Click also appear on the mix's own strip (below). They are the same two values shown where a console would have them; changing either place changes both.

### 1.4 The channel strip in the Mixes tab

The shared `.lr-strip`, top to bottom. No I and no R: live strips are never armed here.

| Section | Main mix | A player's mix |
|---|---|---|
| **Input** | Small menu: which interface input (or MIDI device) feeds this channel | Same, same value (an input belongs to the channel, not the mix) |
| **Effects** | Slots. The first holds the instrument's plugin (Mantra, Tone King...). Green light = on; click the light to bypass; double-click the name to open the plugin; "+" adds another | Same |
| **Sends** | One bar per player: how loud this channel is in that player's mix. Each bar has that player's identity stripe. Drag sideways or type | Not shown: in a player's mix the big fader *is* that send |
| **Pan** | Left-right position in the Main mix | Left-right position in this player's headphones only |
| **M** | Mute for everyone (blue). This is today's Mute | Mute in this mix only (blue). If the channel is muted for everyone, M is dim blue and the name dims |
| **S** | Solo (yellow): the Main mix plays only soloed channels | Solo in this mix only, to check what the player hears |
| **Fader + meter** | Channel level in the Main mix. Fader scale at the left, meter scale at the right, peak-hold line, clip light on top | Channel level in this player's mix. The meter is the same channel signal |
| **Read-outs** | Typed dB value; peak read-out (red after a clip) | Same |
| **Name plate** | Identity stripe, channel name, player name | Same, plus an **own** tag on the chosen player's own channels |

Sections Input, Effects and Sends each collapse to a one-line title (click the title; Option-click collapses that section on every strip).

**Narrow strips (44 px).** Input and plugin as short one-word slots, sends as bars with a stripe and a number (no names), M S, narrow fader, meter with ticks, value, and a **short name** (up to six characters, made automatically from the name, editable in the inspector: Vox, E-gtr, Ac-gtr). **New.**

**Groups.** Channels sit under their player. Click the arrow in a group header to collapse the group to one 44 px summary strip: M and S act on all its channels, the meter shows the loudest of them, the plate says how many channels are inside. Double-click the summary to open it again.

**Room group. New, Engine.** Two channels that belong to nobody: **Song** (playback of the current song and of takes being listened back) and **Click**. In a player's mix their faders set how loud playback and the click are for that player; the click's M is today's Click tick box. In the Main mix the Click strip is dimmed and marked "Players only", because the Main mix carries no click today. If the engine cannot give the click or playback a level per mix yet, these two strips ship with M only.

**Kit pieces. New on the desktop, optional.** Mason's Drums strip can open into its pieces (Kick, Snare, Hi-hat, toms, cymbals) as extra narrow strips in his group. They set the level inside Superior Drummer's own mix, which the phone can already do. They have no input, effects or sends, and the value is applied when the mouse is released. See open question 6.

### 1.5 The pinned strips

**The mix's own strip** (100 px, one shade lighter). Its plate reads "Main mix" or "Yash's mix". In a player's mix it takes a wash of that player's colour.
- **Output**: the same menu as the toolbar.
- **Stereo / Mono**: Mono plays the whole mix equally from both outputs of a pair, or from the single output chosen. **Engine** for the pair case; choosing a single output already makes a mix mono today.
- **Click** tick box (player mixes only).
- **M**: silence this whole mix without losing its output choice. **New.** S is not available.
- Fader: the mix level (today's "Mix level" strip). Wide meter with peak hold and clip light.

**Output master** (100 px). The same control as the one in the shell strip, drawn as a strip: limiter slot with the "Lim" light, M, fader, wide meter, the interface's name. Moving either moves both.

### 1.6 "You are editing Yash's mix": how the state is shown

All of these appear together and only in a player's mix:

1. Yash's button is lit in the mix selector.
2. The mix header band fills with Yash's identity colour (24% over the panel), carries a 3 px line of the full colour on its top edge, and starts with a solid tag "Editing" followed by "Yash's mix". The Main mix band is plain grey.
3. The fader wells of every channel strip take a light wash of Yash's colour (7%); Yash's own channels a stronger one (20%) and an **own** tag.
4. The pinned mix strip is washed in Yash's colour and its plate reads "Yash's mix".
5. The band shows a **Back to Main mix** button (key 0).

This is identity colour, never a state colour. See open question 3 about two identity colours that sit close to mute blue and record red.

### 1.7 Send overview (G)

For the person at the Mac. A grid: one row per channel (grouped under player headers), one column per mix.

| Part | Size | Content |
|---|---|---|
| Column header | 40 px high | Mix name with its identity stripe on top, phone mark, output and width; an orange warning replaces the output line when the mix is off or shares its output |
| Row header | 280 x 26 px | Identity stripe, channel name, plugin or state, M (mute for everyone), small level meter with clip light |
| Cell | 26 px high | The level of that channel in that mix as a bar with its number. Drag sideways, double-click for 0 dB, type a value. A player's own channels carry the **own** tag and a faint wash of their colour |
| "The mix itself" rows | 4 x 26 px | More me · Mix level · Click in this mix · Output with Stereo / Mono, one cell per mix |
| Output master | 100 px, pinned right | As in the strip view |

Arrow keys move the selected cell. Double-click a column name to open that mix as faders. Muted and standby rows are dimmed across the whole row.

### 1.8 Inspector (I)

Shows whatever is selected; one thing at a time.

**A channel selected** (mockup e):
- Title: identity stripe, name, "Yash · electric guitar · live".
- **Channel**: Name, Short name, State (Live / Standby).
- **Input**: From (menu), Signal (a live input meter, so you can see the cable works before touching anything else).
- **Effects**: the plugin slot with Open, Preset with previous / next, "+ Add effect".
- **In the Main mix** (or "In Yash's mix"): Level, large M and S, Pan, Peak with Clear.
- **In each mix**: one compact row per mix with a short fader and value: this channel's row of the Send overview. The current mix is highlighted; the owner's mix has the **own** tag.
- **Recording** (collapsed): what a take keeps for this channel (Wet, Dry, MIDI), read-only here.

**A mix selected** (click its pinned strip or the mix header band; mockup b):
- Title: "Yash's mix · Headphone mix · 9 channels".
- **Output**: Plays from (menu), Width (Stereo / Mono), and a table of every interface output and which mix uses it ("1-2 Main mix", "3-4 Yash's mix", "7 Mason's mix, mono", "8 Free"). The row of this mix is highlighted. Shared or missing outputs show orange.
- **Level**: Mix level, More me, which channels count as "me", Click in this mix.
- **Phone**: connected or not, and the last change made from it.
- **Start again from**: Copy mix from, Reset to Main mix, Clear "more me".

Nothing selected: the standard empty state, "Click a channel or a mix to see its details."

### 1.9 States

| State | Looks like |
|---|---|
| Main mix chosen | Plain grey band; strips show Sends; More me, Copy mix and Click disabled |
| A player's mix chosen | Section 1.6 |
| Playing | Meters move; peak line holds 3 s |
| Clipped | Clip light on the meter red until clicked (Option-click clears all); peak read-out red; a message in the help line |
| Muted for everyone | M lit blue; name and meter at 45% |
| Muted in this mix only | M lit blue in that mix; the Main mix view shows nothing |
| Muted for everyone, seen from a player's mix | M dim blue; name dimmed; plate says "muted" |
| Muted by another channel's solo | M dim blue until the solo clears |
| Soloed / solo-safe | S lit yellow / yellow outline |
| Standby (instrument not live) | Controls at 42%, meter off, plate keeps its stripe and says "standby"; M and S disabled |
| Selected | Plate one step lighter with the 1 px selection outline; the inspector follows |
| Fader focused | 1 px selection outline on the cap; arrow keys nudge |
| Typing a value | Field outlined; Return accepts, Escape cancels |
| Mix off (no output chosen) | Orange dot and "Off: no output chosen" in the band, the column header and the inspector; the mix's Output menu text is orange |
| Output shared by two mixes | Orange "Yash's and John's mixes share Outputs 3-4" in the band and inspector (today's red box) |
| Output not connected | Menu reads "Outputs 5-6 (unavailable)" in orange, as today |
| Phone connected / adjusting | Green dot on the phone mark / ring round the dot. While a phone is moving a fader, that fader moves on the Mac |
| All eight player mixes taken | The ninth player's button is disabled; help line: "Live Room can carry eight player mixes, and they are all taken." |
| Recording | Nothing changes here except the shell's red dot and Stop. Strips do not turn red: recording is shown on Stage and Studio |
| Group collapsed | One summary strip |
| No players | Empty state (mockup f): "No players yet", one sentence, **Go to Stage** (default), **Add player...**, **Set up the room...**. The Main mix and Output master strips stay so the output can be chosen first |

### 1.10 Keyboard (Mixes tab has focus)

| Key | Action |
|---|---|
| 0 | Main mix |
| 1 to 9 | That player's mix |
| G | Strips / Send overview |
| I | Inspector |
| Left / Right | Select previous / next channel (in the overview: move the cell; Up / Down too) |
| Up / Down | Nudge the selected fader 0.5 dB (Shift: 0.1) |
| M / S | Mute / solo the selected channel, in the mix shown |
| Opt S | Clear all solos |
| Opt M | Clear all mutes made in this mix. **New** |
| Return | Type a value for the selected fader |
| Cmd C / Cmd V on a mix button | Copy / paste a whole mix. **New**, same as Copy mix from |
| Cmd Z / Shift Cmd Z | Undo / redo, including changes made from a phone |
| Space, R, K, Cmd 1-3, ?, Cmd . | Global, as in the direction |

Mouse gestures are the direction's: drag, Shift-drag fine, double-click reset, click the number to type, scroll 0.5 dB, Option-click a letter for all strips, Cmd-click S for exclusive solo, Shift-click S for solo-safe.

### 1.11 Hover-help text

Shown as **name** then the sentence, then the actions.

| Control | Help line |
|---|---|
| Mix selector, Main mix | **Main mix** What the room hears and what is recorded. · 0 |
| Mix selector, player | **Yash's mix** What Yash hears in his headphones. Changes here affect nobody else. · 1 |
| Phone mark | **Yash's phone** Connected and controlling this mix. (or: No phone connected. Open Room and phones to show the QR code.) |
| More me | **More me** Raises Yash's own channels against everyone else in this mix only. · Drag · Shift-drag fine · Double-click 0 dB · Click the number to type |
| Copy mix from | **Copy mix from** Replace this mix with a copy of another one. Undo brings the old mix back. |
| Output (toolbar, strip, inspector) | **Output** Which outputs on the interface this mix plays from. Yash's headphones should be plugged in there. |
| Stereo / Mono | **Width** Mono plays the same sound in both ears, for a single-output feed or one-ear monitoring. |
| Click button / tick | **Click in this mix** Whether Yash hears the click. · K turns the click on and off for the band |
| Strips / Send overview | **Send overview** Every channel in every mix as one grid. · G |
| Wide / Narrow | **Strip width** Narrow fits more channels and hides names of sends. |
| Inspector button | **Inspector** Details of the selected channel or mix. · I |
| Mix header band | **Yash's mix** You are editing what Yash hears. · 0 goes back to the Main mix |
| Group header | **Yash** His channels. · Click the arrow to collapse · Double-click to select his mix |
| Input | **Input** Which socket on the interface this channel listens to. |
| Effects slot | **Mantra** Plugin on this channel. · Double-click open · Click the light to bypass · Drag to reorder |
| Empty slot | **Add effect** Put a plugin on this channel. |
| Send bar | **Vocals to John's mix** How loud Yash's vocals are in John's headphones. · Drag sideways · Double-click 0 dB · Type a value |
| Pan | **Pan** Left-right position in this mix. · Double-click centre |
| M, Main mix | **Mute** Silences this channel in every mix. · M · Opt-click all |
| M, player mix | **Mute in Yash's mix** Silences this channel for Yash only. · M · Opt-click all |
| M, dim | **Muted for everyone** Muted in the Main mix; unmute it there. |
| S | **Solo** Hear only the soloed channels in this mix. · S · Cmd-click only this · Shift-click solo-safe · Opt S clear |
| Fader, Main mix | **Electric · fader** Level of Yash's electric guitar in the Main mix. · Drag · Shift-drag fine · Double-click 0 dB · Scroll 0.5 dB |
| Fader, player mix | **Electric in Yash's mix** How loud this is in Yash's headphones. (same actions) |
| Meter | **Level** How loud this channel is right now, before the fader. The white line holds the last peak. |
| Clip light | **Clip light** This channel went over 0 dB. The light stays on until you click it. · Click clear · Opt-click clear all |
| dB field | **Level** Click to type a value in dB. |
| Peak read-out | **Peak** The loudest level since you last cleared it. · Click to clear |
| Name plate | **Electric** Yash, electric guitar. · Click select · Return rename |
| Standby strip | **Acoustic (standby)** Not sounding. Yash makes it live from his phone or on the Stage. |
| Collapsed group strip | **John, 2 channels** Group is collapsed. · Double-click to open · M and S act on both |
| Mix strip fader | **Mix level** Overall level of Yash's mix, after all channels. |
| Mix strip M | **Mute mix** Silences this whole mix and keeps its output choice. |
| Output master strip | **Output master** Level of everything leaving the interface, before the limiter. Same control as in the top bar. |
| Lim light | **Limiter** Lit while the limiter is turning the output down. |
| Overview cell | **Electric in Mason's mix** How loud Yash's electric guitar is in Mason's headphones. · Drag sideways · arrows move · G back to strips |
| Overview column name | **John's mix** · Double-click to open as faders |
| Song strip | **Song** Playback of the current song and of takes you listen back to. |
| Click strip | **Click** Level of the click in this mix. |

### 1.12 Where the old Mixer tab went

| Today | New home |
|---|---|
| Left list "MIXES": Main mix, one row per member | Mix selector in the toolbar (keys 0 to 9) |
| Heading "Main mix" / "X's mix" | Mix header band |
| Sentence "What goes to the main outputs and into recordings." / "What X hears. Changes here affect nobody else's mix." | Mix header band in short form; full sentence in the help line |
| Notice "This mix is off. Choose its output on the right to hear it." | Orange warning in the band, on the Output menu and in the inspector |
| Notice "Shares its output with ...: whoever listens there hears both mixes added together." | Same places; full sentence in the help line and inspector |
| One fader strip per instrument and microphone, each member's things together | Channel strips under player group headers |
| Strip title (member) and subtitle (instrument's own name) | Name plate: channel name, player name; group header |
| MUTED / STANDBY tags | M lit blue with dimmed name; standby dimming with "standby" on the plate. No pills |
| Fader, -60 to +12 dB, 0.1 steps, same law | Kept exactly (direction section 4) |
| Double-click fader to 0 dB; click the number to type | Kept; listed in the help line |
| Fader in Main mix sets the channel's level; in a member's mix sets that member's send | Kept: same fader, meaning follows the chosen mix |
| Scale beside the fader (numbers dropped when narrow) | Fader scale left, meter scale right; Narrow strips show ticks only |
| Level meter beside the fader | Scaled meter with peak hold and clip light |
| Mute button (Main mix only), "Silence this in every mix" | M on each strip in the Main mix; in the overview's row header; dim M in player mixes |
| The mix's own strip "Main / Mix level" or "*Name* / Mix level" with meter | Pinned mix strip |
| OUTPUT menu: Off, single outputs, stereo pairs; "(unavailable)" when missing | Output menu on the mix strip, in the toolbar and in the inspector |
| Click tick box (member mixes only), "Whether this musician hears the click" | Click tick on the mix strip, metronome button in the toolbar, Click strip's M |
| Empty state "Add band members on the Stage tab and they will appear here." | Empty state with buttons (mockup f) |
| Strips squeeze between 72 and 112 px to fit | Wide (84) / Narrow (44) switch and sideways scrolling |
| Selected mix falls back to Main mix if its player is removed | Kept |
| Tooltips on fader, mute, output, click | Help line text (1.11) |

New in the Mixes tab (did not exist): More me, Copy mix / Reset to Main mix, pan, solo, mute within one mix, Input and Effects on the strip, Sends on Main-mix strips, Send overview, inspector, groups that collapse, short names, Stereo / Mono switch, mix M, phone marks, Song and Click strips, kit pieces, undo.

### 1.13 Beginner and expert paths

**Beginner (drummer setting up for a rehearsal).** Opens Mixes: sees faders with names, in the Main mix. Moves a fader; the help line says what it did. Someone says "more me": clicks that player's name, the screen changes colour, drags More me. Presses 0 to come back. Never opens the inspector, the overview or a section.

**Expert.** Presses 1 to 9 to jump between mixes, G for the whole grid, types values, Option-clicks to clear, Cmd-click solos into one player's ears to hear what they hear, copies one mix to another as a starting point, uses Narrow strips with kit pieces open, keeps the inspector open on the output table.

Nothing is removed for the beginner; the deeper things are closed by default (inspector closed, Strips view, Wide strips, Effects and Sends open but ignorable).

---

## Part 2. Phone remote

### 2.1 Structure

One job per screen, chosen from a bar at the bottom. Portrait only layouts; landscape simply gives longer faders.

| Tab | Who sees it | Job |
|---|---|---|
| **My mix** | every player | What I hear |
| **My sound** | every player | My instruments: live, mute, volume for everyone, presets, the plugin's controls |
| **Kit** | players with drums on Superior Drummer | The kit from above and everything about its pieces |
| **Song** | every player | Record take, count-in, takes, listen back |

Fixed parts of every screen: status bar (the phone's own) · **name bar** 52 px (identity colour stripe, player name, what this screen is, connection light, "..." menu) · content · **tab bar** 49 px plus the home-indicator area. While the band is recording, a 34 px **recording strip** sits under the name bar on every tab (red dot, "Recording · Take 5", clock); tapping it opens Song.

Sizes: every touch target is at least 44 x 44 px; fader thumbs are 30 x 34 inside a 62 px row; the More me thumb is 52 x 58. Text 15 px, names 17 to 20 px, small labels 12 px, the More me value 40 px. Radius 8 px on controls. Colours are the desktop tokens, unchanged: blue = mute, yellow = solo, red = record and clip, green = live, signal, connected; neutral white-grey = a toggle that is on; the stripe is identity colour.

### 2.2 Screens

**1. Who are you?** (first open, or after "Not Yash?")
- Room name with its connection light.
- One 68 px row per player: identity stripe, name, instruments. A green "John's phone" note where another phone already controls that player (you may still pick it). "..." on each row: Save / Save again, Remove from the room (asks first), as today.
- "+ Add a player": today's list (saved players, then Electric guitar, Acoustic guitar, Bass, Drums, Keys, Vocals).
- "The band": **Song and takes** row, so someone can record without picking a player (today's Record entry).
- Foot: "Other rooms on this network" (today's list of rooms, password marks included); in the phone app also "Change room".
- The choice is remembered per room on the phone, as today. No account, no sign-in.

**2. My mix**
- **More me** card first: a wide track with a centre mark, labelled More band · Even · More me, the value in large type. Drag anywhere along it; double-tap for even.
- **Groups**, 62 px rows: Vocals, Guitars, Bass, Drums (made automatically from instrument types; a group with one channel is just that channel). Each row: identity stripe, name, count or owner, value, a fader with a real meter under it (green / yellow / red, clip light at the end), and an arrow to open the group.
- Buttons: **Click** (lit when I hear the click), **All channels** (opens every group), **Undo** (steps back my last changes on this phone).
- **Dock**, always above the tab bar: **M** (mute me: silences my instruments for everyone; blue when on) and **My headphones** (overall level of my mix, with its meter).
- "..." in the name bar: Headphone output ("Plays from", with the same warnings as today), Copy the Main mix, Reset More me, Not Yash?, Rename me.

**3. My mix, a group open**
- The group's channels appear under it, indented, each with its own fader: "Electric **own** Yash", "Acoustic **own** Yash · standby" (dimmed, still adjustable), "Electric John · standby".
- When the page is scrolled, More me shrinks to a 70 px bar that stays at the top.
- A group fader moves all its channels together and keeps their differences.

**4. My sound, guitarist**
- **Instrument switch**: one segment per instrument (Vocals, Electric, Acoustic); a green dot marks the ones that are live.
- **Card**: **Live** (green when sounding; tap to go to standby; only one instrument is live at a time, microphones always are), **M** (mute for everyone), **Volume for everyone** with meter.
- **Preset bar**: previous, name (tap for the preset folders), "edited" mark, next, **Bypass**.
- **Section tabs**: Utility, Amp, Pedals, Cab, EQ, Post FX, exactly today's sections and contents.
- **The amp**, drawn as hardware as today: Imperial MK II badge, Amp on, Rhythm channel (Volume, Treble, Bass), Lead channel (Volume, Tone, Mid bite), Reverb, Tremolo (Speed, Depth), Rhythm / Lead switch. Knobs: drag up or right, double-tap resets, the big read-out appears while dragging. The amp picture keeps its own colours (it is a picture of a thing, like the Stage's room); the chrome round it is neutral.
- "..." in the name bar: **Instrument setup** sheet with today's set-up items: rename this instrument, Sound (which plugin), Amp in the room (colour or none), Input, **Plugin window on the Mac** (today's Window view with zoom), Add an instrument or mic, Remove this instrument.

**5. My sound, vocals (Mantra)**
- Same switch, card (no Live button for a microphone) and preset bar.
- Tabs: Correction, Harmonies, FX, Setup, as today.
- Modules as a row of 62 x 56 tiles (Tune, Gate, Sculpt, De-esser, EQ, Comp, Saturate; scrolls sideways). The open module is outlined; an off module is grey.
- The open module's panel: on/off switch, **Key** row (opens Setup's key and scale), then wide bars you drag sideways (Attack is the large one), then switches. Everything today's Mantra screen has stays, in the same four tabs.
- Darkglass (bass), Nolly and any other plugin use the same frame: switch, card, preset bar, section tabs, then today's drawing or the generic control cards.

**6. Kit (drummer)**
- Preset bar (kit preset, previous / next) and **Kit setup**.
- **The kit from above.** Tap a piece to select it (cyan selection outline, the app's one selection colour); tap the floor for the whole kit. A green ring flashes on a piece when its pad is hit.
- Buttons: **Whole kit**, **Follow the kit** (hitting a pad selects its piece), **Window**.
- **Piece panel**: name, what is loaded, **Change drum**; **Level** with minus, fader, plus; then rows that open: **Level of each hit**, **Velocity curve**, **Notes**; for the hi-hat also **Pedal** (Follow the pedal, Pedal positions).
- Whole kit selected: All levels, the curve for every pad, Reset every note, Macros, as today.
- The drummer's My sound tab holds the rest of today's drum card: Live, Mute, Volume for everyone, and **Superior Drummer / Kit's own sound (USB)**.

**7. Song**
- **Song** row: choose the song to record into, New song, Rename this song.
- **Record take**: a 96 px button with a red centre. One tap starts (count-in first if set), one tap stops; a second tap within a second is ignored, as today. Under it: takes so far, "Everyone is recorded at once".
- **Count-in bars**: Off 1 2 3 4.
- **Takes**, newest first: name, length and time; the one the band hears is marked "Heard"; a 44 px play button (green while playing, with position); "..." for Rename and Delete (with Undo).
- While recording, songs and takes are locked and say why.

**8. Reconnecting**
- The name bar's light turns orange and a band appears: "Reconnecting to Live Room... Your mix is safe on the Mac and still playing. These are the last levels this phone saw."
- Everything below is dimmed and does not respond. Nothing is sent.
- On return, the phone first reads every value from the Mac, shows them, then unlocks. The phone never sends a stored value, so a level cannot jump. Same player, same tab, same scroll position.
- After 30 seconds the band adds: "Is this phone on the room's Wi-Fi?" and a **Try again** button. On the Song tab during a take it reads "The recording carries on at the Mac", as today.

**9. Room password** (only when the room has one): room name, password field, **Join**, "That is not the password." Asked once, then remembered on this phone, as today.

### 2.3 Phone behaviour rules

- **Levels live on the Mac.** The phone shows them and asks for changes. After a touch, incoming values for that control are ignored for about a second so it does not fight the finger (today's behaviour).
- **Relative drag.** Touching a fader track does not jump the level; the thumb moves from where it is. The value shows large while dragging.
- **Sleep.** The page asks the phone to stay awake while open (and says so once). If it sleeps anyway, screen 8 covers the gap.
- **A phone is bound to one player** until "Not Yash?" is chosen from the "..." menu. It cannot open another player's mix.
- **No set-up on the main screens.** Adding players, inputs, plugins and outputs are in "..." sheets, because they exist today and must not be lost, but they are out of the way while playing.
- **Messages.** Refusals and results appear as one line above the tab bar for five seconds ("Live Room did not answer, so nothing was changed."), with Undo where there is one.

### 2.4 Where every phone feature went

| Today in `remote.html` | New home |
|---|---|
| Lock screen: room name, password, Join, wrong-password text, other rooms | Screen 9 |
| "Who are you?": room name, hint, one row per member with instruments | Screen 1 |
| "..." on a member: Save / Save again, Remove from the room (with confirm) | Screen 1, "..." on the row |
| "+ Add a member": saved members, new member kinds | Screen 1, "+ Add a player" |
| "The band" > Record entry (song, take count, live state) | Screen 1 "Song and takes"; Song tab; recording strip on every tab |
| "Other rooms on this network"; "Change room" in the phone app | Screen 1 and 9 foot |
| Person screen title (tap to rename); "Not X?" | Name bar; "..." > Rename me, Not Yash? |
| "My sound" list of instrument cards | My sound tab, one instrument at a time via the switch |
| Instrument name (tap to rename) | "..." > Instrument setup > Rename |
| Live / Off button (one instrument at a time) | **Live** button on the card; green dots on the switch |
| Mute | **M** on the card; **M** in the My mix dock mutes all my instruments |
| "Volume for everyone" fader with meter | Card on My sound |
| "Sound" chooser (plugin, "No plugin", "(other)" plugins) | Instrument setup > Sound |
| "Edit *plugin* >" | Not needed: the plugin's controls are the My sound tab itself |
| Drums: Plugin / "Kit's own sound (USB)", and the hint about the stereo input | Drummer's My sound card |
| Drums: "Kit setup >" | Kit tab, **Kit setup** |
| "Amp" chooser (Turquoise, Red, Brown, Cream, Show the amp, No amp in the room) | Instrument setup > Amp in the room |
| "Input" chooser, "(not connected)" | Instrument setup > Input |
| "Remove *instrument*" (with confirm) | Instrument setup > Remove |
| "Loading *plugin*..." and plugin error note | Shown in place of the plugin area on My sound |
| "+ Add an instrument or mic" (Microphone, Audio source, instrument kinds) | Instrument setup > Add an instrument or mic |
| "What I hear" > My mix: Click toggle | My mix, **Click** button |
| "Plays from" chooser; "Choose the output your headphones..."; "Shared with ...: you will hear both mixes added together."; "(not connected)" | My mix "..." > Headphone output; the same warnings also show as an orange line under the name bar until fixed |
| "Overall level" fader with meter | My mix dock, **My headphones** |
| One fader per source, mine first ("Me · Vocals", "John · Bass"), each with meter | Groups, opening to channels with **own** tags; "All channels" opens everything |
| "Live Room can carry eight personal mixes, and they are all taken." | My mix empty state |
| Double-tap a fader for 0 dB | Kept on every fader |
| Haptic tap on buttons and knob steps (phone app) | Kept |
| Plugin screen header: plugin name, person · instrument, Back, Window | Name bar shows them; no Back needed; Window in "..." and on the Kit tab |
| Window view: live picture of the plugin window, tap to click, zoom 1x 2x 3x, Done | Unchanged, opened from "..." > Plugin window on the Mac |
| Preset bar: previous / next, name, "edited", "Not a saved preset", Bypass | Preset bar on My sound and Kit |
| Presets sheet: folders, counts, current mark, "edited · tap to reload" | Unchanged, opened from the preset name |
| Section chips / tabs per plugin | Section tabs under the preset bar |
| Generic plugin controls (switch, options, menu, slider, pages of 20, "More" card) | Unchanged inside My sound |
| Knob, slide switch, stepper, tiles, stomp box, wah treadle, graphic EQ, mic pad, big read-out while dragging | Unchanged; restyled with the tokens |
| Tone King: Utility, Amp, Pedals, Cab, EQ, Post FX with all their controls | Unchanged (Amp shown in mockup 4) |
| Nolly: amp tiles, per-amp EQ, cab link, pedals, post FX, utility | Unchanged |
| Mantra: Correction (Tune, Gate, Sculpt with Start analysis, De-esser, EQ graph, Comp, Saturate), Harmonies (Mix, voice stage, pairs), FX (Delay, Reverb, Mod, Doubler), Setup (key and scale, reference pitch, levels) | Unchanged (Correction > Tune shown in mockup 5) |
| Darkglass: Utility, Pre FX, Preamp (B7K / VDU), Cab, EQ, Post FX incl. Tap tempo | Unchanged |
| Superior Drummer: kit from above, tap a piece, Whole kit, Follow the kit, pinned small kit when scrolled | Kit tab |
| Piece info, status (Applying / Loading / Not applied), Change / Add drum sheet | Kit tab piece panel |
| Level (minus, fader, plus, double-tap 0 dB, sent on release) | Kit tab piece panel |
| Level of each hit / Hi-hat levels | Kit tab, row that opens |
| Hi-hat Pedal: Follow the pedal, Pedal positions sheet (Set open, Set closed, reset) | Kit tab, Pedal row on the hi-hat |
| Velocity curve (graph, presets, give every pad, resets, apply to every drum) | Kit tab, row that opens |
| Notes, pad notes sheet (Learn, Learn choke, add by number, Move it here, Save) | Kit tab, row that opens |
| Whole kit: All levels, curve, Reset every note, Macros | Kit tab with the whole kit selected |
| Kit setup page (add, move, remove pads, cymbal type, learn) | Kit tab > Kit setup |
| Cyan accent on the Superior Drummer screen | Dropped: there is no accent; selection is the app's selection colour |
| Yellow flash when a pad is hit | Green ring (green = signal) |
| Record screen: Song chooser, New song, Rename this song | Song tab, Song row |
| Record / Stop button, count-in state, clock, "started at the Mac", "The Mac is exporting a mix" | Song tab, Record take; recording strip |
| One-second guard against a double tap | Kept |
| Count-in bars Off 1 2 3 4 | Song tab |
| Takes: choose the heard one, play / stop with position, Rename, Delete with Undo | Song tab, Takes |
| "Songs and takes can't be changed while the band is being recorded." | Kept on the Song tab |
| Recording bar on other screens | Recording strip under the name bar |
| Message box with Dismiss | One-line message above the tab bar, with Dismiss |
| Toasts (refusals, "Deleted ... Undo") | Same line above the tab bar |
| "Lost contact with Live Room..." (two wordings), "Cannot reach Live Room from this phone yet" | Screen 8 |
| "This Live Room is too old to be recorded from a phone." | Song tab empty state |
| Polling, per-control hold after touch, 15 changes a second limit | Kept as behaviour rules |

New on the phone: More me, groups, All channels, Undo, mute-me in the dock, Copy the Main mix, bottom tab bar, connection light, the "another phone has this player" note, reconnecting screen.

### 2.5 Beginner and expert on the phone

**Beginner.** Taps their name once. Sees More me and four faders. Drags More me. That is the whole job for most players. The tab bar shows where sound and recording are.

**Expert.** Opens groups or All channels and sets every source; uses the amp, pedal and EQ sections; the drummer edits curves, notes and pedal positions; anyone records, names and plays back takes.

---

## Part 3. Proposed additions to the shared sheet

Used by the mockups with an `mx-` or `ph-` prefix, built only from existing tokens. If accepted they move into `tokens.css`.

| Addition | Why |
|---|---|
| `--mix-id` (set on the Mixes surface) and the "editing a mix" wash | The direction names the state; the wash percentages (7 / 20 / 24%) are new |
| **own** tag (11 px, identity fill) | Marks a player's own channels, desktop and phone (it was "me" until it was renamed so it is not confused with More me; the Stage inspector uses the same word) |
| Group header (20 px) and collapsed-group strip | Grouping by player |
| Fader length cap (500 px) and slack above Pan | Stops full-height faders |
| Narrow strip sections (short slots, unnamed send bars), short names | Many channels |
| Phone mark with connected / adjusting states | Shows which phones drive which mix |
| Stereo / Mono small switch on output strips | Per-mix routing |
| Phone components: fader row, More me, dock, tab bar, name bar, bars, tiles | Phone only |

---

## Part 4. Open questions for the owner

1. **What "More me" stores.** Proposed: one saved offset per player's mix, applied on top of that player's own channel levels, so the faders stay where they are and "Clear more me" is exact. The alternative is that More me simply moves the player's own faders together. The first is cleaner and needs a small engine addition. Which do you want?
2. **Is the Main mix fader the same thing as the Output master today?** In the code the Mixes tab's "Main / Mix level" fader and the top bar's Master both set the same value. The lead's decision shows two strips (Main mix, then Output master). Either the engine gains a separate Main mix level, or the two pinned strips become one. Also: does the Output master (and limiter) act on player mixes or only on the main outputs?
3. **Two identity colours sit close to state colours.** Bass blue is near mute blue, and drums pink is near record red. In "editing John's mix" the screen is washed blue, and John's **own** tag is a blue block. The shapes differ (a tag is not an M button) but it weakens "blue means mute". Options: shift the default bass and drums colours (for example bass to teal, drums to magenta), or accept it. I recommend shifting the defaults.
4. **Pan, solo and mute inside one player's mix are new.** Today a player's mix has only levels. Are all three wanted in the first version? If the engine work is large, level-only player mixes with More me still deliver the main idea; the M, S and Pan controls would then be absent in player mixes.
5. **Song and Click as channels.** Proposed so that playback level and click level can be set per player. Today click is on or off per player and playback has no level here. Keep as strips, or leave click as a tick box only?
6. **Kit pieces on the desktop.** Showing the kit's pieces as strips is useful for a drummer at the Mac, but those levels are applied when you let go (Superior Drummer's own mix), unlike every other fader. Include, or leave kit levels to the phone's Kit tab?
7. **Phone marks need the Mac to know which phone has picked which player.** Today the choice is kept only on the phone. Is it acceptable for the page to tell the Mac "this phone is Yash" (no account, just a label for this session)?
8. **Two phones on one player.** Proposed: allowed, with a note on the "Who are you?" row. Or should the second phone be asked to confirm?
9. **Set-up on the phone.** Today a player can add players, choose plugins and inputs, and remove people from the phone. I kept all of it but moved it into "..." sheets. Would you rather remove some of it from the phone (it all exists on the Mac)? I have not removed anything without your say.
10. **"Other rooms on this network"** exists today and is kept as one quiet line. Several rooms are parked; say if you want the line hidden for now.
11. **Phone groups are automatic** (by instrument type). Good enough, or should a player be able to make their own groups later?
12. **Mono.** Today a mix is mono when it plays from a single output. The new Stereo / Mono switch also allows mono on a pair (same sound in both ears). Wanted?
13. **Space on the Mixes tab** plays the song (direction, open). The Song strip assumes this.
14. **Disagreement, raised and not acted on:** the direction lists the mix's Output and Click in the toolbar, and the lead's decision puts them on the mix's strip or inspector. I show them in all three places as the same value. If you prefer one home, I would keep the strip and the inspector and drop them from the toolbar.
