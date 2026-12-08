# Mixes tab and phone remote: design spec

Mockups: `Design/mockups/mixer.html` (four desktop states, built by `Design/mockups/src/build_mixer.py`: the Main mix with three players; Yash's mix with four; eight players at 1240 with the Hears through menu open; the empty state) and `Design/mockups/phone.html` (nine phone screens at 390 x 844, built by `build_phone.py`). Run either script to rebuild its page.

This spec follows `02-direction.md`, above all **one home per setting** (its section 2). Where it adds something the direction does not have, it says **New**. Where the engine has to learn something, it says **Engine**. Words are from the glossary: player, instrument, channel, Main mix, *Name*'s mix, Hears through, Output master, click, take.

---

## Part 1. Mixes tab

### Revision (2026-12-07): one home per setting

The owner reviewed stages 2 and 3 in a running copy and found far too much redundancy. He approved one rule: **every setting has exactly one home.** The Mixes tab is the home of *who hears what, one mix at a time*: the mix you choose, each channel's level in it, the mix's own level, where it plays (Hears through / Output), whether that player hears the click, More me, Copy mix from, and the Song's playback level in each player's mix. Who is in the band and what they play is the Stage's.

**Removed from the Mixes tab**

| What | Why | Its one home now |
|---|---|---|
| **Wide / Narrow** switch | Pointless: strips now fill the width and narrow by themselves (1.5) | Automatic |
| **Send overview** (the grid) and key G | A second view of the same levels | The strips, one mix at a time |
| **Inspector** (I) for a channel or a mix, with its output table | Every row repeated a control found elsewhere | Strips, toolbar, pinned strip; the output table's facts are in the Output menu (1.3) |
| **Input** slot on every strip | What a channel listens to is the Stage's | Stage, Player settings > Input |
| **Effects** slot on every strip (plugin, double-click to open) | What a channel plays through is the Stage's | Stage, Player settings > Sound |
| **Sends** section on Main mix strips | Another way to reach the player mixes | Each player's mix, chosen in the toolbar |
| **M** on channel strips and on folded-group strips, and key M | It was the same mute as the Stage marker's M (the engine has one mute per channel, for everyone) | Stage marker M. Mixes gains an M only when a mix can mute a channel on its own (**Engine**, open question 1) |
| The Main mix's pinned strip (Output master fader, limiter light, output menu) | Its fader *is* the shell's Output master (one engine value); the limiter light is in the shell; its output menu moves to the toolbar | Shell strip: Output master, Lim. Toolbar: Output |
| Output, Width and Click rows on a player's pinned strip | Moved to the toolbar so the mix's routing sits in one place for every mix | Toolbar |
| **Back to Main mix** button in the header band | Duplicated the selector's Main mix button | Mix selector, key 0 |
| Double-click a group header to choose that player's mix | A second way to choose a mix | Mix selector, keys 1 to 9 |
| The Song strip in the Main mix (with Sends to each player) | The Main mix carries no playback; its per-player levels are set in each player's mix | Song strip in each player's mix |
| **Add player...** in the empty state | Players are added on the Stage | Empty state: **Go to Stage** |

**Kept and moved**

| What | Now |
|---|---|
| A mix's output | Toolbar: **Hears through** in a player's mix, **Output** in the Main mix (the earlier decision put it on the strip and in the inspector; with both gone the toolbar is the one place that is the same for every mix) |
| Click in a player's mix | Toolbar: **Hears the click** tick (worded so it is not mistaken for the Stage's band Click) |
| A player's mix level | The pinned strip, as before; now only there |

**Fixes after the final passes (2026-12-08).** From the beginner-advocate: "(click is off: K)" no longer follows Hears the click (its dimmed look says so; the help line says how to turn it on), and when the mix buttons still cannot show every name whole they become one menu, **Mix: Yash's mix ▾** (1.3); where a mix plays is shown only in the toolbar's Output / Hears through (and the warning when something is wrong), not in the header sentence or under the Mix strip (1.2, 1.6); the strip's colour runs up to the top of the strip, so the space above the fader reads as headroom (1.4). From the qa-tester: a standby instrument's fader still sets its level, drawn dimmed, and that level is heard when it goes live (1.4, 1.8).

**Owner's review (2026-12-08).** From using stage 3b in a running copy:
- **Strip names say what a fader is at a glance** (1.4). The plate's channel name is a step larger than the rest of the type (14 pt semibold) and is never cut short: a single word too long is drawn up to 15% narrower, and names that do not fit one line take two (every plate then keeps two lines, so the faders stay in line). The player's name under it is brighter. The **own** tag moved off the name line onto the player line, at its right end, so it costs the name no room.
- **Each player's group reads as one unit** (1.2, 1.4): its head is filled with the player's colour (30%) with a solid 3 px line of it on top and the name in the heading type, and a 4 px gutter, as dark as a well, runs the full height between one group and the next (it was a 2 px line hard to tell from the 1 px between strips). The Room group's head is grey. The pinned Mix strip has the same gutter at its left and a head in the mix's colour.
- **Song**, not "Into": Record take's song menu is captioned **Song** (the glossary's word); its help says "Record take records into this song", and New song... opens a field reading "New song's name" when empty. The give-way rule drops "Song" where it dropped "Into" (1.3).
- **Type one point larger everywhere** (`02-direction.md` 3.2), so the toolbar's caption widths, group heads and plate are sized from their words.

**Fixes after the beginner-advocate's and QA's passes on the owner's review (2026-12-08).**
- **The player line is never cut** (1.4). On the chosen player's own channels it reads only **own** (the group head names the player). On a standby channel it reads "*Name* · standby" when both fit, else **standby** alone; on an own standby channel "standby own", else **standby** (the own channel's stronger fader wash still marks it). Another player's plain channel shows their name when it fits whole (drawn up to 15% narrower), else nothing: the head above names them. Neither "standby" nor "own" is ever cut.
- **Group heads follow the strip-name rule** (1.2): one line drawn up to 15% narrower, else two lines (every head then takes two, 38 px, and the pinned strip's head with them, so faders stay in line), else a **short form** that stays distinct: known words shortened ("Guitarist 2" → "Gtr 2", Bassist → Bass, Drummer → Drums, Vocalist or Singer → Vox, Keyboardist → Keys), else initials with any number ("John Smith" → "JS"); two different players whose short forms match get a number after it. The whole name is the head's hover title. Never an ellipsis, never two heads alike.
- **The playback group is headed "Song"**, not "Room" (1.2, 1.4): it holds only the Song strip (the song's playback in this player's headphones), and "Room" read as the room's speakers. Its help: "The song's playback: how loud it is in these headphones."
- **"Song" is the last caption to go** (1.3): the mix buttons become the Mix menu, and Hears the click becomes its tick box and a metronome (its name in the hover help), before Record take's "Song" caption is dropped.
- **Hears through never cuts a word** (1.3): it is never narrower than its short form whole. An output that is not on the device reads "Outputs 5-6 (unavailable)" when it fits, else "Outputs 5-6" alone, in orange; the header band's warning carries "(unavailable)" whole (the facts give way to it).

**Ways in.** The tab button, View > Mixes or Cmd 2 (always the **Main mix**, so "louder in the room" is where a beginner lands; the Stage's selected channel handed over); a player's **Mix** link on their Stage marker (that player's mix); the **No headphones chosen** line on a marker (that player's mix, with the Hears through menu open).

### 1.1 The idea in one paragraph

Choose whose mix in the toolbar: the Main mix (what the room hears) or one player's headphone mix. The same row of channel strips then shows that mix's levels, filling the width. In a player's mix the screen takes that player's colour so it cannot be mistaken for the Main mix, and the toolbar's More me, Copy mix from, Hears through and Hears the click act on that mix. The player's mix level is the strip pinned at the right. That is the whole tab.

### 1.2 Layout regions (1440 x 900 window)

| Region | Size | Holds |
|---|---|---|
| Shell strip | 36 px | Unchanged (tabs, recording state, engine, phones, Output master with Lim, settings) |
| Mixes toolbar | 32 px | Mix selector · More me · Copy mix from · Output or Hears through · Hears the click · Song and Record take (the window's, right end) |
| Mix header band | 26 px | Name of the chosen mix, one line of facts, warnings at the right. Tinted in a player's mix. The facts never name the output: Main mix "What the room hears · 7 channels · 1 on standby · Song playback: players' headphones only"; a player's mix "What Yash hears in their headphones. Nobody else's mix changes" |
| Channel area | The rest; 760 px high at 900 | Groups of strips, one group per player, then the Song group (player mixes; it was "Room"), with a 4 px gutter (`--lr-line` dark, full height) after each group. Scrolls sideways only below the minimum strip width |
| Group header | 22 px, as wide as its strips | Filled with the player's identity colour at 30% over the bar grey, a 3 px solid line of it along the top, fold arrow, player name in the heading type, never cut: up to 15% narrower, two lines (all heads 38 px), or a distinct short form with the whole name on hover (owner's review and the beginner-advocate, 2026-12-08). The Song group's head is grey with a grey line |
| Channel strip | 64 to 160 px wide, automatic (1.5) | Section 1.4 |
| Pinned mix strip | 100 px at the right edge, a 4 px gutter at its left | Player mixes only: that mix's level (1.6); its head "Mix" in the mix's colour |
| Hover-help line | 22 px | As everywhere |

Fader length is capped at 500 px; spare height opens as blank space above the fader.

### 1.3 Toolbar, left to right

| Control | What it does | States |
|---|---|---|
| **Mix selector** | A button for the Main mix, then one per player with a mix, in Stage order, each with the player's identity stripe. Keys 0 to 9. When the buttons cannot all show their whole names (after everything else in the toolbar has given way), they become one menu button after the "Mix" caption: **Mix: Yash's mix ▾** (with the player's stripe), listing Main mix and every player's mix in Stage order, the one shown ticked, each with its key; a player with no mix left is listed disabled | Chosen: lit (neutral); menu: the chosen mix's name |
| **More me** | A short horizontal fader with a centre mark and a typed dB field: raises (or lowers) the player's own channels against everyone else, in this mix only | Disabled in the Main mix ("Choose a player's mix to use More me") |
| **Copy mix from** | Menu: Main mix, each other player's mix, and Undo copy. Replaces this mix's channel levels with the chosen one's | Disabled in the Main mix |
| **Output** (Main mix) / **Hears through** (a player's mix) | Menu of the interface's outputs: Off, single outputs, stereo pairs. Each item says who else plays there ("Outputs 3-4 · Yash's mix"); a single output is marked "same sound in both ears"; missing ones "(unavailable)". This replaces the inspector's output table | Orange text when Off ("No headphones chosen" for a player), shared or unavailable |
| **Hears the click** | Tick box: whether this player hears the click (when the band click is on) | Player mixes only; absent in the Main mix, which has no click. While the band click is off it is drawn dimmed (no words after it: the help line says "The band's click is off; press K to turn it on."); it can still be ticked |

As the window narrows (eight players at 1240 is the tightest case), the toolbar gives way in this order: the More me fader shortens from 110 to 56 px; Copy mix from and the output menu shrink to their shortest text; if the mix buttons still do not fit with every name whole, they become the one **Mix** menu (and the rest takes back what it gave up, as far as the menu leaves room); Hears the click becomes its tick box and a metronome icon (its name and help on hover); and last, Record take's "Song" caption goes and the song menu narrows to 80 px (beginner-advocate, 2026-12-08: "Song" was first to go, leaving a bare "Untitled ▾"). A name is never cut short. Room left over goes to the Output / Hears through menu, up to its whole text ("No headphones chosen", "Outputs 5-6 (unavailable)"); it is never narrower than its short form whole ("Outputs 5-6", in orange, for an unavailable output).

Output and Hears the click are the only controls for those two values on the desktop (the Add player sheet sets a new player's first Hears through, `03-stage.md` section 7).

### 1.4 The channel strip

The shared strip, top to bottom. No letter buttons, no sections: a strip here is one level in one mix.

| Part | Main mix | A player's mix |
|---|---|---|
| (spare height) | Blank, so faders never exceed 500 px. The strip's ground runs through it to the top | In the player's colour wash, which runs from the top of the strip to the plate: the space reads as the fader's headroom, not a gap |
| **Clip light** | On top of the meter; latches until clicked (Option-click clears all) | Same |
| **Fader + meter** | The channel's level in the Main mix (`gainDb`). Fader scale at the left, meter scale at the right, peak-hold line | The channel's level in this player's mix (`sendDb`). Fader well washed in the player's colour (7%; 20% on their own channels). The meter is the channel's signal |
| **Read-outs** | Typed dB value; peak read-out (red after a clip) | Same |
| **Name plate** | Identity stripe; the channel name in the plate type (14 pt semibold, a step above the rest), on one line or two, never cut short; the player's name under it when it fits whole (the group head names them) | On the chosen player's own channels the player line is the **own** tag alone; "standby" and "own" are never cut (the player's name goes first) |

Shown on the plate, not as controls: "standby" (the strip dims to 42%, meter off; it is made live on the Stage or the phone. Its fader still sets and keeps its level in this mix, drawn dimmed, because the Mixes tab is the one home of levels; the level is what is heard when it goes live) and "muted for everyone" (name and meter dim to 45%; it is unmuted with M on the player's Stage marker). "muted for everyone" is a link: a click goes to the Stage with that instrument selected, where its M is. It changes nothing itself.

**Groups.** Channels sit under their player. The arrow in a group header folds the group into one strip of the same width: the loudest meter of its channels and the plate "*n* ch". No fader and no M on it (a folded group is a view, not a control). Click the arrow or double-click the strip to open it again.

**Song group** (headed "Song"; it was "Room"). In a player's mix only: one strip, **Song**, whose fader sets how loud the song's playback is in that player's headphones. It has no meter and no M (the engine has neither for playback). The Main mix has no Song strip: the room hears playback only through the players' headphones, which the band's facts line says ("Song playback: players' headphones only").

### 1.5 Strip width: fill the width, narrow as channels are added

Let *A* be the channel area's width (the window, less the 100 px pinned strip and its 4 px gutter in a player's mix, and the 4 px gutter after each group) and *n* the number of strips shown (channels, folded groups and the Song strip). Every strip has the same width:

  *w* = *A* / *n*, rounded down, but no narrower than 64 and no wider than 160.

- Above 160 per strip the strips stay 160 and the space to their right is plain background (a wider strip adds nothing but eye travel). Owner, 2026-12-07: cap at 160.
- Below 64 the strips stay 64 and the channel area scrolls sideways; the pinned strip never scrolls.
- From 80 px down, the scales lose their numbers (ticks only) and the peak read-out goes. The name is not cut (owner's review, 2026-12-08: "Voc..." did not say what the fader was): a single word may be drawn up to 15% narrower, and a name that still does not fit one line takes two; when any shown name needs two lines at this width, every plate keeps two, so the faders line up. Nothing else changes, so there is no separate narrow form.
- The width is recomputed when a channel is added or removed, a group is folded or opened, the mix changes or the window resizes.

| Window | Mix | Strips (example) | Width |
|---|---|---|---|
| 1440 | Main mix (no pinned strip) | 3 players, 7 channels | 160 (capped) |
| 1440 | Yash's mix | 4 players, 10 channels + Song = 11 | 119 |
| 1440 | Yash's mix | 8 players, 16 channels + Song = 17 | 76 (scales as ticks) |
| 1240 | Yash's mix | 17 strips | 64 (the 4 px gutters take what was 66; names on two lines where needed) |
| 1240 | Yash's mix | 18 strips or more | 64, scrolls |

### 1.6 The pinned mix strip

Only in a player's mix: 100 px, one shade lighter, washed in the player's colour. Its plate reads "Yash's mix" with "Level" under it; where the mix plays is not repeated here (it is the toolbar's Hears through, only). Fader: the mix level (`mixLevelDb`), wide meter with peak hold and clip light, typed value and peak read-out. Nothing else: output and click are in the toolbar.

In the Main mix there is no pinned strip. The Main mix's overall level is the **Output master** in the shell strip (one value in the engine today); the band's help line says so.

### 1.7 "You are editing Yash's mix"

All together, only in a player's mix:
1. Yash's button lit in the mix selector.
2. The header band filled with Yash's identity colour (24%), a 3 px line of it on top, a solid "Editing" tag and "Yash's mix".
3. The fader wells washed (7%; 20% and the **own** tag on Yash's channels).
4. The pinned strip washed, its plate "Yash's mix".

Key 0 or the Main mix button goes back. Identity colour, never a state colour.

### 1.8 States

| State | Looks like |
|---|---|
| Main mix chosen | Plain grey band; More me and Copy mix from disabled; no Hears the click; no pinned strip; no Song strip |
| A player's mix chosen | Section 1.7 |
| Playing | Meters move; peak line holds 3 s |
| Clipped | Clip light red until clicked; peak read-out red; a message in the help line |
| Muted for everyone (on the Stage) | Name and meter at 45%; plate "muted for everyone", a link to the Stage with that instrument selected |
| Standby | Strip at 42%, meter off, plate "standby". The fader still works (drawn dimmed): its level is kept and heard when the instrument goes live. Its help adds "On standby: the level is kept and heard when it goes live." |
| Selected | Plate one step lighter with the selection outline (selection is shared with the Stage) |
| Typing a value | Field outlined; Return accepts, Escape cancels |
| Mix plays from no output | Orange "No headphones chosen: Yash hears nothing" in the band (Main mix: "Off: the room hears nothing"); the toolbar's Hears through text orange |
| Output shared by two mixes | Orange "Shares Outputs 3-4 with John's mix" in the band; the menu item says who |
| Output not connected | "Outputs 5-6 (unavailable)" in orange, in the toolbar and the band |
| All eight player mixes taken | The ninth player has no button; help line: "Live Room can carry eight player mixes, and they are all taken." |
| Recording | Nothing changes here except the shell's red dot and Stop |
| Group folded | One summary strip |
| No players | Empty state: "No players yet", one sentence, **Go to Stage**. The toolbar's Output works, so the room's output can be chosen first |

### 1.9 Keyboard (Mixes tab has focus)

| Key | Action |
|---|---|
| 0 | Main mix |
| 1 to 9 | That player's mix |
| Left / Right | Select the previous / next channel |
| Up / Down | Nudge the selected fader 0.5 dB (Shift: 0.1) |
| Return | Type a value for the selected fader |
| Space, R, K, Cmd 1-3, ?, Cmd . | Global |

Gone: G, I, M (and S, Opt S, Opt M, which were never built). Cmd Z still says that undo is a Studio thing and points to Copy mix from > Undo copy.

Mouse: drag, Shift-drag fine, double-click 0 dB, click the number to type, scroll 0.5 dB, click the clip light to clear (Option-click all).

### 1.10 Hover-help text

| Control | Help line |
|---|---|
| Mix selector, Main mix | **Main mix.** What the room hears through the main outputs. · 0 |
| Mix selector, player | **Yash's mix.** What Yash hears in their headphones. Changes here affect nobody else. · 1 |
| Mix menu (when the buttons do not fit) | **Mix.** Whose mix the faders below set: the Main mix (what the room hears) or one player's headphones. Keys 0 to 9. |
| More me | **More me.** Raises Yash's own channels against everyone else, in this mix only. Their faders move with it. · Drag · Shift-drag fine · Click the number to type |
| Copy mix from | **Copy mix from.** Replace this mix's levels with another mix's. Undo copy, in this menu, puts the old levels back. |
| Output (Main mix) | **Output.** Which outputs on the interface the Main mix plays from: the room's speakers. · Click: choose |
| Hears through | **Hears through.** Which output on the interface Yash's mix plays from. Yash's headphones should be plugged in there. · Click: choose |
| Hears the click | **Hears the click.** Whether Yash hears the click when it is on. K turns the click on and off for the band. (Click off: "The band's click is off; press K to turn it on.") |
| Header band | **Yash's mix.** You are changing what Yash hears. · 0: back to the Main mix |
| Group header | **Yash.** Their channels. · Click the arrow: fold into one strip |
| Fader, Main mix | **Electric.** Level of Yash's electric guitar in the Main mix: the room's speakers, and its recordings when played back. Headphones are set in each player's mix. · Drag · Shift-drag fine · Double-click 0 dB · Scroll 0.5 dB |
| Fader, player mix | **Electric in John's mix.** How loud Yash's electric guitar is in John's headphones. (Own: "John hearing themselves: ...") (same actions) |
| Fader, muted channel | **Electric (muted for everyone).** Nobody hears it. Unmute it with M on Yash's marker on the Stage. |
| "muted for everyone" on a plate | **Muted for everyone.** Set on the Stage. · Click: go to the Stage, where M on Yash's marker unmutes it |
| Meter | **Level.** How loud this channel is right now. The white line holds the last peak. |
| Clip light | **Clip light.** This channel went over 0 dB. The light stays on until you click it. · Click: clear · Opt-click: clear all |
| Peak read-out | **Peak.** The loudest level since you last cleared it. · Click: clear |
| Name plate | **Electric.** Yash's. · Click: select, then Left and Right choose the next channel, Up and Down nudge, Return types a level |
| Standby plate | **Acoustic (standby).** Not sounding. Yash makes it live on the Stage or from their phone. Its level can still be set here. |
| Folded group | **John, 2 channels.** Folded. · Click the arrow or double-click: open |
| Song strip | **Song.** How loud playback is in Yash's headphones. |
| Pinned strip fader | **Yash's mix level.** Overall level of Yash's mix, after all its channels. |

### 1.11 Every removed thing, checked against the engine

| Engine value | Was set on Mixes by | Its one home now |
|---|---|---|
| `Member::gainDb` (Main mix level) | Main mix strip fader; inspector Level; Send overview Main column; also the Stage marker and Stage inspector | **Mixes, Main mix, strip fader** (only) |
| `sendDb` / `setSendDb` (channel in a player's mix) | Player mix fader; Main mix Sends bars; Send overview cells; inspector "In each mix"; Stage inspector Output to mixes | **Mixes, that player's mix, strip fader** (only) |
| `sendDb` of `Engine::studioChannelId` (Song level per mix) | Song strip in a player's mix; its Sends in the Main mix; overview | **Mixes, that player's mix, Song strip** (only; phones cannot set it, as before) |
| `Member::mixLevelDb` (a player's mix level) | Pinned strip; inspector; overview row | **Pinned strip** (only) |
| `Engine::masterDb` (Main mix level = Output master) | Shell Output; Main mix pinned strip; inspector; overview row | **Shell strip, Output** (only) |
| `Engine::mainOutput` | Main mix pinned strip; inspector | **Toolbar, Output** (Main mix) |
| `Member::mixOutput` (Hears through) | Pinned strip; inspector; Stage inspector; Stage marker line | **Toolbar, Hears through**; the Stage line opens it. First value: Add player sheet |
| `Member::mixClick` | Pinned strip tick; inspector; overview row | **Toolbar, Hears the click** |
| More me (a ganged move of the own sends) | Toolbar; overview row; inspector read-out | **Toolbar** |
| `Member::muted` | Main mix strip M; folded M; inspector; key M | **Stage marker M** |
| `Member::inputChannel`, `midiInput`; `Member::plugin` | Input and Effects slots; inspector | **Stage, Player settings** |
| Fold state, strip width, overview / inspector shown | View state of the panel only | Fold: kept. Width: automatic. Overview, inspector: gone |

Nothing the engine holds has lost its home. The panel's view settings (Wide / Narrow, overview, inspector, open sections) are not in the band's session; an old value is ignored.

### 1.12 The phone, for stage 5 (`Assets/remote.html` is not changed now)

The phone is each player's own remote, a separate surface; the one-home rule is for the Mac. No engine or protocol change is needed: the phone calls the same setters. What stage 5 should take from this revision:

1. **"Volume for everyone"** on the phone's My sound card sets `gainDb`, the Main mix level, which on the Mac is now only on the Mixes tab's Main mix. The words are wrong (it does not change anyone's headphones) and it puts the room's level in each player's hand. Owner, 2026-12-07: **remove it from the phone in stage 5**.
2. Two mutes on the phone (M on the card, M "mute me" in the dock) are both the Stage marker's mute. Keep one per instrument on the card; the dock's is a shortcut for all of mine. Same word, same blue.
3. Words to match the Mac: "Plays from" → **Hears through**; the Click toggle → **Hears the click**; "Me" on own channels → **own**.
4. The phone's "Instrument setup" sheet (plugin, input, amp, remove) mirrors the Mac's **Player settings**; open question 9 below (keep set-up on the phone?) still stands.
5. The phone can still not set the Song level in a player's mix; the Mac's Song strip is its only home.

### 1.13 Where the old Mixer tab went

| Before the redesign | Now |
|---|---|
| Left list "MIXES" | Mix selector (0 to 9) |
| Heading and sentence per mix | Header band; help line |
| "This mix is off..." / "Shares its output with..." notices | Orange warning in the band and on the toolbar's output control |
| One fader strip per instrument, grouped by member | Strips under player group headers, width automatic |
| MUTED / STANDBY tags | Dimmed strip, "muted for everyone" / "standby" on the plate |
| Fader law, double-click 0 dB, click to type | Kept |
| Mute button in the Main mix | **Stage marker M** (one mute) |
| The mix's own strip with level | Pinned strip (player mixes); the Output master in the shell (Main mix) |
| OUTPUT menu | Toolbar: Output / Hears through |
| Click tick box | Toolbar: Hears the click |
| Strips squeezing between 72 and 112 px | Automatic width, 64 to 160 |
| Selected mix falls back to the Main mix if its player is removed | Kept |

### 1.14 Beginner and expert paths

**Beginner.** Clicks the Mix link on their marker (or the tab): sees faders with names, filling the screen. Moves one; the help line says what it did. "More me": drags it. "I hear nothing": the orange words in the band and on Hears through say why, and the menu fixes it.

**Expert.** 0 to 9 between mixes, arrows and Up / Down to nudge, Return to type, Copy mix from as a starting point, folds groups to make room.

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
| **own** tag (11 px, identity fill) | Marks a player's own channels, desktop and phone (it was "me" until it was renamed so it is not confused with More me) |
| Group header (20 px) and folded-group strip | Grouping by player |
| Fader length cap (500 px) and blank space above the fader | Stops full-height faders |
| Automatic strip width, 64 to 160 px; scales as ticks below 80 | Replaces Wide / Narrow (revision 2026-12-07) |
| Phone mark with connected / adjusting states | Shows which phones drive which mix (phone; not on the Mac until the server knows who is who) |
| Phone components: fader row, More me, dock, tab bar, name bar, bars, tiles | Phone only |

---

## Part 4. Open questions for the owner

**From the 2026-12-07 revision (one home per setting): answered by the owner the same day.** 1: no M on Mixes strips; mute lives on the Stage marker. 2: strips cap at 160 px. 3: "Volume for everyone" is removed from the phone in stage 5 (`Assets/remote.html` untouched until then). 4: output and click in the Mixes toolbar, confirmed. Beginner-advocate fixes adopted: the tab opens on the Main mix (1.1 Ways in), "muted for everyone" is a link to the Stage (1.4), Hears the click is dimmed with "(click is off: K)" while the band click is off (1.3), and "No headphones chosen" replaces "Nowhere yet" everywhere. The questions as asked:

1. **Mute on the Mixes tab.** The engine has one mute per channel, for everyone; its one home is now the M on the player's Stage marker, so Mixes strips have no M (they show "muted for everyone"). When a mix can mute a channel on its own (**Engine**: mute in one player's mix, or in the Main mix only), Mixes gains M as that, a separate setting with its own home. Agreed? The alternative is to keep the everyone-mute on Main mix strips and take it off the marker, which contradicts the rule you approved for the Stage.
2. **Strip width cap.** Strips fill the width up to 160 px each; with few channels the rest is background. Should they keep growing to fill the whole width however few there are?
3. **The phone's "Volume for everyone"** sets the Main mix level from a player's phone (section 1.12). Rename it "Level in the room", or remove it from the phone in stage 5?
4. **Output and click in the toolbar** reverses the earlier decision (strip and inspector). With the inspector and the Main mix's pinned strip gone, the toolbar is the one place that is the same for every mix. Confirm.

**Earlier questions, revised:**

1. **What "More me" stores.** Proposed: one saved offset per player's mix, applied on top of that player's own channel levels, so the faders stay where they are and "Clear more me" is exact. The alternative is that More me simply moves the player's own faders together. The first is cleaner and needs a small engine addition. Which do you want?
2. **Main mix level and the Output master** are one value in the engine (decided: draw one). Its one home is now the shell's Output; the Main mix has no pinned strip. If the engine later splits them, the Main mix gets a pinned strip for its own level. Still open: does the Output master (and limiter) act on player mixes or only on the main outputs?
3. **Two identity colours sit close to state colours.** Bass blue is near mute blue, and drums pink is near record red. In "editing John's mix" the screen is washed blue, and John's **own** tag is a blue block. The shapes differ (a tag is not an M button) but it weakens "blue means mute". Options: shift the default bass and drums colours (for example bass to teal, drums to magenta), or accept it. I recommend shifting the defaults.
4. **Pan, solo and mute inside one player's mix are new.** Today a player's mix has only levels. Are all three wanted in the first version? If the engine work is large, level-only player mixes with More me still deliver the main idea; the M, S and Pan controls would then be absent in player mixes.
5. **Song and Click as channels.** Proposed so that playback level and click level can be set per player. Today click is on or off per player and playback has no level here. Keep as strips, or leave click as a tick box only?
6. (Not built.) **Kit pieces on the desktop.** Showing the kit's pieces as strips is useful for a drummer at the Mac, but those levels are applied when you let go (Superior Drummer's own mix), unlike every other fader. Include, or leave kit levels to the phone's Kit tab?
7. **Phone marks need the Mac to know which phone has picked which player.** Today the choice is kept only on the phone. Is it acceptable for the page to tell the Mac "this phone is Yash" (no account, just a label for this session)?
8. **Two phones on one player.** Proposed: allowed, with a note on the "Who are you?" row. Or should the second phone be asked to confirm?
9. **Set-up on the phone.** Today a player can add players, choose plugins and inputs, and remove people from the phone. I kept all of it but moved it into "..." sheets. Would you rather remove some of it from the phone (it all exists on the Mac)? I have not removed anything without your say.
10. **"Other rooms on this network"** exists today and is kept as one quiet line. Several rooms are parked; say if you want the line hidden for now.
11. **Phone groups are automatic** (by instrument type). Good enough, or should a player be able to make their own groups later?
12. **Mono.** Today a mix is mono when it plays from a single output. The new Stereo / Mono switch also allows mono on a pair (same sound in both ears). Wanted?
13. **Space on the Mixes tab** plays the song (direction, open). The Song strip assumes this.
14. (Settled by the revision: one home, the toolbar. See question 4 above.)
