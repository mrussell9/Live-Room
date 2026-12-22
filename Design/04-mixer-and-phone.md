# Mixes tab and phone remote: design spec

Mockups: `Design/mockups/mixer.html` (five desktop states, built by `Design/mockups/src/build_mixer.py`: the Main mix with three players; Yash's mix with four, with pan, both mutes and the limiter light; eight players at 1240 with the Hears through menu open; the empty state; a close-up of the strip's top at 64 and 119 px, revision of 2026-12-08) and `Design/mockups/phone.html` (nine phone screens at 390 x 844, built by `build_phone.py`); and `Design/mockups/amp-looks.html` frames H to I2 (the amp's How it looks on the phone, 2.6, 2026-12-14). Run either script to rebuild its page.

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
| **M** on channel strips and on folded-group strips, and key M | It was the same mute as the Stage marker's M (the engine has one mute per channel, for everyone) | Stage marker M. Mixes gains an M only when a mix can mute a channel on its own (**Engine**, open question 1). Done on 2026-12-08: M in a player's mix is **mute in this mix** (1.4.2), a separate setting |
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

### Revision (2026-12-08, owner's request): pan, mute in this mix, the limiter light

The owner: "There is a ton of space above the slider panels in mixer. Maybe we can add a 'pan' knob and something else useful." He approved the architect's plan (`docs/mixes-headroom-plan.md`, commit d1ed94c) with all its recommendations: a pan for every channel in every mix (the Main mix and each player's mix, each its own); a horizontal bar, not a knob; takes play back following the Main mix pan, as they follow its level; **M, mute in this mix**, in players' mixes only; a limiter light on each player's Mix strip; the channel meter in a player's mix becomes pre-fader; no solo. This revision says how it looks and reads. Nothing here is built; the engine parts are the plan's section 1.4 (**Engine**).

What changes, all from the owner's request on 2026-12-08:
- **The strip, top to bottom** (1.4, with heights): headroom, a **state note** (new, 30 px), the **pan** (read-out and bar, 32 px), the **button row** (24 px: M in a player's mix), then the fader and meter (taking all the height left; the 500 px cap is gone, after the advocate's final pass), read-outs and plate. The controls sit directly above the fader, in the order every DAW uses (`02-direction.md` 6.1: pan, buttons, fader); what is left over stays as headroom above them, in the strip's colour. The same rows are kept on every strip and in every mix, so faders never move when you change mix.
- **Pan** on every channel strip in every mix (1.4.1): the Studio's pan bar, read-out "Centre", "L30", "R100", the row named once by a "Pan" caption. Not on the Song strip, a folded group or the pinned Mix strip. Off when the mix plays from one output, the reason said once in the header band.
- **M, mute in this mix** on every channel strip of a player's mix (1.4.2), and key M. Its words, "Muted in this mix", are set beside "Muted for everyone" (the Stage's mute) so the two never look alike: different colour of words, the M lit only for the mix's own mute, the meter moving or empty.
- **Lim and "Too loud: lower Mix level"** on the pinned Mix strip of a player's mix, with an orange ring on that player's mix button while the words show (1.6).
- **The meter in a player's mix is pre-fader** (1.4): the channel's signal as it reaches this mix, before this mix's fader.
- **Copy mix from** copies pans and mutes with the levels; scenes keep them (1.3, 1.8).
- **The phone** (stage 5): pan and mute in my mix on each channel row (1.12, 2.2).

**Where this goes beyond or against the plan** (the reasons are in the sections named):
- The **state note** in the headroom is new: the plan has the M only. It is what makes the two mutes readable at a glance, and it is where the Mix strip's limiter words go (1.4.3).
- **The M shows only its own setting.** A channel muted for everyone does not light this mix's M, not even dimly (the "implied" look of `02-direction.md` section 3.1 is not used here): a beginner who clicks a dim M expecting to unmute would set a second mute instead (1.4.2). After the beginner-advocate's review, a click on that unlit M opens a menu (unmute on the Stage, or also mute here) rather than muting.
- **Centre detent** is the Studio pan bar's own (`MiniSlider`: within 3% of the travel, so L6 to R6), not the 0.04 of the Lanes the plan mentions, because the owner asked that the bar match the Studio's pan bar and that bar is the one being copied.
- **Key M returns** to the Mixes tab as mute in this mix (the plan left it to the designer): the global map already says M mutes the selected channel (`02-direction.md` 10).

**Beginner-advocate's review (2026-12-08), fixes adopted:**
1. An unlit M on a channel muted for everyone opens a menu, "Unmute for everyone (on the Stage)" / "Also mute in Yash's mix", instead of muting (1.4.2).
2. Phone: the dock's button reads "Mute me" and the My sound card's "Mute for everyone"; the only bare M left is mute in my mix; pan and M open under a channel when its name is tapped; row heights with at least 8 px between drag controls (2.2).
3. A player's own instrument muted in their own mix shows "Muted in your mix" on their Stage marker and the phone's My sound card; own rows on the phone read "Muted in my mix: only you don't hear it" (1.4.2, 2.2).
4. The pre-fader meter dims to 45% with its fader at the bottom, with a line at the fader's level across it; new help words (1.4.5).
5. Limiter words "Too loud: / lower Mix level" (they fit the 100 px strip); an orange dot on the player's mix button and Mix menu item while they show; the same words on the phone above My headphones (1.6, 2.2).
6. A pan that cannot act reads "off", the reason said once in the header band (1.4.1).
7. Centre reads "Centre"; one "Pan" caption names the row (1.4.1).
8. "Muted for / everyone ›" in mute blue with a link underline; both mutes read "Muted for all / + this mix" (1.4.2).
9. A one-time line in the header band the first time a Main mix pan is moved (1.4.1).
10. Lim's help leads with what lights it (1.6).
Smaller: standby and muted on a phone row read "standby · muted in my mix"; the stereo pan help is shorter; 2 px and a weight difference between the state note and the pan read-out. The review's point that the Main mix still shows mostly empty space has gone to the owner; the layout is unchanged.

**Beginner-advocate's final pass on the built tab (2026-12-08, commit 8d18911), fixes adopted:**
1. The plate no longer says "muted for everyone": the state note is the one link to the Stage. The plate shows the player's name, or "standby", dimmed as before (1.4.2, 1.4.4, 1.8). It was cut to "muted for e..." at 64 px and repeated the note.
2. No empty band above the notes: the fader takes all the height the rows above it leave; the 500 px cap is gone on the Mixes tab (1.2, 1.4). The note, pan and M rows stay pinned directly above the fader.
3. "Muted for all / + this mix" only on a strip 80 px wide or more with 3 px clear each side; otherwise "Muted: all / + this mix". The state note is never dimmed, standby included (1.4.2, 1.4.3).
4. Too loud is shown as an orange **ring** on the mix button (it ranks below a filled orange: "hears nothing", a missing output); in the Mix menu the item reads "John's mix · too loud" (words, no bare dot); when the selector is the narrow dropdown, one ring on the closed dropdown while any other mix is too loud (1.6).
5. The fader-level line on the pre-fader meter crosses the meter's whole width and 2 px beyond each side, in `text-1`, brighter than the scale ticks (1.4.5).
6. Lim lit without the Too loud words is an orange outline with orange letters; filled orange only while the words show. The shell's Output Lim follows the same rule (outline while limiting; filled while it holds the output down 3 dB or more, and 3 s after), so the two lights mean the same (1.6).
7. "Centre" is drawn in `text-3`, a panned value in `text-2` (`text-1` pointed at or moving), so panned strips stand out (1.4.1).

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

The fader takes all the height left by the strip's state note, pan and button row, which sit directly above it (1.4). The earlier 500 px cap is gone on the Mixes tab (advocate's final pass, 2026-12-08): at 1440 x 900 it left about 100 px of empty band above the notes, the owner's original complaint.

### 1.3 Toolbar, left to right

| Control | What it does | States |
|---|---|---|
| **Mix selector** | A button for the Main mix, then one per player with a mix, in Stage order, each with the player's identity stripe. Keys 0 to 9. When the buttons cannot all show their whole names (after everything else in the toolbar has given way), they become one menu button after the "Mix" caption: **Mix: Yash's mix ▾** (with the player's stripe), listing Main mix and every player's mix in Stage order, the one shown ticked, each with its key; a player with no mix left is listed disabled | Chosen: lit (neutral); menu: the chosen mix's name |
| **More me** | A short horizontal fader with a centre mark and a typed dB field: raises (or lowers) the player's own channels against everyone else, in this mix only | Disabled in the Main mix ("Choose a player's mix to use More me") |
| **Copy mix from** | Menu: Main mix, each other player's mix, and Undo copy. Replaces this mix's channel levels, pans and mutes in this mix with the chosen one's; from the Main mix, its levels and pans with nothing muted. The Song strip's level is kept. Undo copy puts all three back (owner's request, 2026-12-08) | Disabled in the Main mix |
| **Output** (Main mix) / **Hears through** (a player's mix) | Menu of the interface's outputs: Off, single outputs, stereo pairs. Each item says who else plays there ("Outputs 3-4 · Yash's mix"); a single output is marked "same sound in both ears"; missing ones "(unavailable)". This replaces the inspector's output table | Orange text when Off ("No headphones chosen" for a player), shared or unavailable |
| **Hears the click** | Tick box: whether this player hears the click (when the band click is on) | Player mixes only; absent in the Main mix, which has no click. While the band click is off it is drawn dimmed (no words after it: the help line says "The band's click is off; press K to turn it on."); it can still be ticked |

As the window narrows (eight players at 1240 is the tightest case), the toolbar gives way in this order: the More me fader shortens from 110 to 56 px; Copy mix from and the output menu shrink to their shortest text; if the mix buttons still do not fit with every name whole, they become the one **Mix** menu (and the rest takes back what it gave up, as far as the menu leaves room); Hears the click becomes its tick box and a metronome icon (its name and help on hover); and last, Record take's "Song" caption goes and the song menu narrows to 80 px (beginner-advocate, 2026-12-08: "Song" was first to go, leaving a bare "Untitled ▾"). A name is never cut short. Room left over goes to the Output / Hears through menu, up to its whole text ("No headphones chosen", "Outputs 5-6 (unavailable)"); it is never narrower than its short form whole ("Outputs 5-6", in orange, for an unavailable output).

Output and Hears the click are the only controls for those two values on the desktop (the Add player sheet sets a new player's first Hears through, `03-stage.md` section 7).

### 1.4 The channel strip

The shared strip, top to bottom. No sections: a strip here is one level, one pan and (in a player's mix) one mute in one mix. Revised on 2026-12-08 at the owner's request: the space above the fader now holds the strip's state note, its pan and its button row, directly above the fader; what is left over is headroom.

| Part | Height | Main mix | A player's mix |
|---|---|---|---|
| **Headroom** | The rest (0 up) | Blank, the strip's ground to the top | In the player's colour wash, which runs from the top of the strip to the plate: the space reads as the fader's headroom, not a gap |
| **State note** (**New**) | 30 px, two lines of 12 px words | Blank unless the channel is muted for everyone: "Muted for / everyone ›" (1.4.2) | "Muted in / this mix", "Muted for / everyone ›" or "Muted for all / + this mix" (1.4.2); on the pinned Mix strip, "Too loud: / lower Mix level" (1.6) |
| **Pan read-out** (**New**) | 14 px | "Centre", "L30", "R100", centred; "off" when the mix plays from one output; a "Pan" caption at the left of the first strip only (1.4.1) | Same, this mix's own pan |
| **Pan bar** (**New**) | 14 px, then 4 px space | The channel's pan in the Main mix (`Member::pan`): the room's speakers and the playback of its takes | The channel's pan in this player's headphones (`sendPan`) |
| **Button row** | 24 px (was 26 and empty) | Empty: the Main mix has no M (the everyone-mute is the Stage's). Kept so faders do not move when you change mix | **M**, mute in this mix (1.4.2), centred |
| **Clip light** | (in the fader's 10 px top margin) | On top of the meter; latches until clicked (Option-click clears all) | Same |
| **Fader + meter** | All the height left (at least 80 px) | The channel's level in the Main mix (`gainDb`). Fader scale at the left, meter scale at the right, peak-hold line. The meter is after the Main mix level, as today | The channel's level in this player's mix (`sendDb`). Fader well washed in the player's colour (7%; 20% on their own channels). **The meter is pre-fader** (owner's request, 2026-12-08): the channel's signal as it reaches this mix, before this mix's fader, pan and mute. It moves with the fader at the bottom and is dark only when the instrument is silent, on standby or muted for everyone. Clip light and peak read-out follow it. (It was the Main mix's meter, so a kit turned down in the room looked silent in every headphone mix) |
| **Read-outs** | 20 px | Typed dB value; peak read-out (red after a clip) | Same |
| **Name plate** | 43 px (one name line) or 60 (two) | Identity stripe; the channel name in the plate type (14 pt semibold, a step above the rest), on one line or two, never cut short; the player's name under it when it fits whole (the group head names them) | On the chosen player's own channels the player line is the **own** tag alone; "standby" and "own" are never cut (the player's name goes first) |

**Heights at the usual windows** (one-line group heads; a channel area of 760 px at 900 high, 620 at 760, 520 at the smallest, 660):

| Window | Strip | Above the fader (note, pan, buttons) | Fader and meter | Read-outs, plate | Headroom left |
|---|---|---|---|---|---|
| 1440 x 900, one-line plates | 738 | 30 + 32 + 24 = 86 | 589 | 20 + 43 | 0 |
| 1440 x 900, two-line plates and heads | 722 | 86 | 556 | 20 + 60 | 0 |
| 1240 x 760, two-line plates | 598 | 86 | 432 | 20 + 60 | 0 |
| 1240 x 660 (smallest) | 498 | 86 | 332 | 20 + 60 | 0 |

The rule as the window shrinks: the fader shortens (there is no headroom left over: the fader takes it); the state note, pan and button row never shrink or move away from the fader, and they keep the same place on every strip of the row (the Song strip, a folded group and the pinned strip keep the rows, blank where they have nothing), so faders stay in line. The fader keeps at least 80 px, as today.

The wash in a player's mix runs behind the state note, pan and button row too, from the top of the strip to the plate (the 2026-12-08 headroom rule is unchanged).

#### 1.4.1 Pan (owner's request, 2026-12-08; beginner-advocate's fixes the same day)

**Where.** On every channel strip in the Main mix and in every player's mix: the read-out above, the bar under it, 4 px above the button row, so pan, M and fader read as one column of controls. Each mix has its own pan for each channel; centre until someone moves it. **Not** on the Song strip (the song is a finished stereo mix; the plan's 1.1 and the engine's `setSendPan` refuses it), a folded group strip (a view, not a control) or the pinned Mix strip. These keep the rows blank. A standby channel's pan can be set and is kept, like its level (drawn dimmed with the strip).

**Look: the Studio's pan bar** (`MiniSlider` in `Source/Studio/TrackHeader.cpp`, the same drawing, not the strip's older 12 px `Row::Kind::pan` well, which goes): a 4 px track in the well colour with a faint outline; a 1 px centre mark standing 2 px above and below the track; the part between the centre and the thumb filled in dim text grey (brighter under the mouse); a 4 x 12 px thumb in text white with a dark 1 px halo. The bar is the strip's width less 5 px each side, at most 100 px, centred. Its hit area is the whole 14 px row and 4 px beyond each end.

**Read-out.** **Centre** at the centre (beginner-advocate: a bare "C" did not say what it was), then **L1** to **L100** and **R1** to **R100**, no space (the Studio's form for the sides), in the numbers type (11 pt regular; "Centre" in `text-3`, a panned value in `text-2`, so panned strips stand out; `text-1` pointed at or while dragging). Centred over the bar. It is a field: click it to type. "Centre" is about 33 px and "R100" about 26 px in the mockup's type, so both fit whole at 64 px (57 px of room). The Studio keeps its own "C" for now; `look::panText` takes a flag for the long form, so the two stay one function.

**The "Pan" caption.** The row is named once, not on every strip: on the **first strip of the channel area** (the leftmost, which scrolls with the strips) a small **Pan** caption (10.5 pt, `text-3`) sits at the left of the read-out line, 3 px in, and that strip's value is centred in the room to its right. At 64 px: "Pan" about 18 px, 4 px space, "Centre" about 33 px, 55 of 57 px: fits. Its hover help is the pan's.

**Interactions.**

| Do | Result |
|---|---|
| Drag the bar sideways | Moves from where it is (no jump to the mouse), across the bar's width; Shift-drag a quarter as fast (as the Studio's bar). Within L6 and R6 it rests on Centre while dragging (the Studio bar's detent). The help line shows the value as it moves |
| Double-click the bar, or Option-click it | Centre (Option-click as in Pro Tools and Logic) |
| Scroll over the bar | 2 per notch, up or right moves right |
| Click the read-out | A field opens over it with the value selected. Accepts C, Centre, 0; L30, L 30, R30, R 30; a plain number from -100 (left) to 100 (right); L or R alone is L100 or R100. Out of range clamps. Return accepts, Escape cancels, a click elsewhere accepts. Anything else: the field stays and the help line says "Type C, L 30 or R 30." |
| Keyboard, selected channel | Option-Left / Option-Right: pan 5 (with Shift: 1). Option-Return: type a pan (Return still types the level) |

No undo, like the faders (the plan's 1.7): double-click puts a pan back; Undo copy restores pans after Copy mix from.

**The first Main mix pan** (beginner-advocate, 2026-12-08). The first time anyone moves a pan in the Main mix on this Mac, the header band's right end shows, once, in `text-1`: "Pan in the Main mix also sets where Electric's takes play back." It stays 8 s or until the mix changes, and is not shown again (remembered in the app's settings, not in the band's session). It is not orange: nothing is wrong.

**Hover help** (one line; the action hints after the dot are the strip's usual):

| Where | Help line |
|---|---|
| Pan, Main mix | **Pan, Electric in the Main mix.** Where it sits between the room's left and right speakers, and where its takes play back: L30. Headphones have their own pan in each player's mix. · Drag · Shift-drag fine · Double-click: centre · Click the number to type |
| Pan, a player's mix | **Pan, Electric in Yash's mix.** Where Yash hears it, from the left ear to the right: L30. Nobody else's mix changes. (same actions) |
| ... on a stereo sound | Adds: "Stereo sound: turning it fades one side out." (When the channel's plugin gives left and right, as Superior Drummer or an amp with stereo effects; **Engine**: the strip needs to know this, from the plugin's output layout) **Not built (2026-12-08):** the engine can only tell that a channel is wired as two sides, not whether its two outputs differ, so `sends[].stereo` reads true for almost every amp. The line would then show on nearly every strip and say something false for most of them. It is shown nowhere for now. When it is built, show it only for sounds that are really stereo: an audio source wired as a stereo pair, or the drum plugin; never from the wiring alone. |
| Pan read-out | **Pan.** L30. · Click: type C, L 30 or R 30 |
| Pan, off (one output) | **Pan (off).** Yash's mix plays from one output, so it is the same in both ears. Choose a pair in Hears through to use pan; L30 is kept until then. (Main mix: "The Main mix plays from one output ... Choose a pair in Output ...") |
| Pan, doubled (built, 07 A3b) | **Pan (doubled).** Electric is doubled: it plays on both sides, the played take left and the copy right, so it can't be panned. Its pan, L30, is kept. To pan it again, turn off the Doubler on Yash's amp page. (A drag flashes the read-out.) |

**Off when the mix plays from one output** (`mixIsMono` / `mainIsMono`; the Hears through and Output menus already mark such an output "same sound in both ears"). Every pan in that mix is drawn disabled: the track in `bg-3` with no fill, the centre mark kept, no thumb, and the read-out **off** in `text-off` (beginner-advocate: "mono" is a word a beginner may not know; the reason is said once, not on every strip). The reason goes **once in the header band**, after the facts, in `text-2` (not orange: nothing is broken): "One output: pan is off · choose a pair in Hears through" (Main mix: "... in Output"). Dragging, scrolling and typing do nothing; a click puts the reason in the help line. The stored value is kept and shown again when a stereo pair is chosen. The engine uses centre meanwhile (the plan's 1.2).

**At 64 px** (the narrowest strip): the bar is 54 px (travel 48 px, so Shift-drag and typing matter more), the read-outs "Centre" and "R100" fit whole, and nothing else changes: no separate narrow form, as for the rest of the strip (1.5).

#### 1.4.2 M: mute in this mix, and the two mutes (owner's request, 2026-12-08; beginner-advocate's fixes the same day)

**Where.** In a player's mix only, on every channel strip: an 18 px letter button **M** (16 px at 80 px and narrower), centred in the button row directly above the fader. Not on the Song strip (pull its fader down), a folded group or the pinned strip; not in the Main mix (the plan's decision 4: an M there would also silence takes on playback). Key **M** does the same for the selected channel. In the Main mix key M does nothing and the help line says "In the Main mix, M on the player's Stage marker mutes for everyone."

**Look.** The design system's mute letter button (`.lr-lb--mute`): unlit `bg-4` with a `text-2` M; lit, filled mute blue with a white M. It shows **only its own setting**: a channel muted for everyone does not light it, dimly or otherwise.

**The unlit M on a channel muted for everyone opens a menu** (beginner-advocate: someone who clicks it almost always wants the sound back). A click on it, or key M with that channel selected, does not mute; it opens a two-item menu under the button:
- **Unmute for everyone (on the Stage)**: goes to the Stage with that instrument selected, where its M is (it changes nothing itself, like the "muted for everyone" link).
- **Also mute in Yash's mix**: sets this mix's mute, so the channel stays out of Yash's ears when it is unmuted on the Stage.

Escape or a click elsewhere closes it, changing nothing. When M is lit, a click simply releases this mix's mute, menu or not.

**The two mutes side by side.** Both are blue (blue means mute). They differ in what a glance catches: the words, the "›" and underline that mark the Stage's mute as a way to somewhere else, whether the M is lit, and whether the meter moves.

| | **Muted in this mix** (this strip's M) | **Muted for everyone** (the Stage marker's M) |
|---|---|---|
| Set where | Here, M on the strip or key M | The player's Stage marker (or their phone) |
| Who stops hearing it | Only this player | The room and every player |
| M on the strip | Lit, filled blue | Unlit; a click opens the menu above |
| State note | **Muted in / this mix**, mute blue, semibold, no underline | **Muted for / everyone ›**, mute blue, semibold, link underline and "›": the one link to the Stage |
| Plate | Unchanged: the player line | Unchanged: the player line, dimmed (it no longer says "muted for everyone": the note does; advocate's final pass) |
| Name | Bright | Dimmed to 45% (unchanged) |
| Meter | Still moves (the pre-fader meter shows the instrument is playing), drawn at 45% | Dark: nothing reaches any mix |
| Fader | Works; the level is kept and heard again when M is released | Works; the level is kept |
| In the Main mix | Does not exist | Same note |

**Words.** On the strip: "Muted in this mix" (the header band and the plate already say whose mix). In the help line, with the name: "Muted in Yash's mix", "Muted for everyone". On the phone, "Muted in my mix". A player's **own** instrument muted in their own mix also shows **Muted in your mix** on their Stage marker (the instrument's line, mute blue, a link to their mix on the Mixes tab; to add to `03-stage.md` with the marker's other lines) and on the phone's My sound card (2.2), because otherwise the player sees a live, unmuted instrument and hears nothing.

**Both at once.** M stays lit (this mix's setting is kept), the note reads **Muted for all / + this mix** in mute blue with the link underline (a link to the Stage). Releasing M alone will not bring it back, and the M's help line says so: "It is also muted for everyone on the Stage, so releasing M here alone will not bring it back." The meter is dark. **Fit:** the long form "Muted for all" is used only on a strip 80 px wide or more, and only with 3 px clear each side of its lines (drawn up to 15% narrower); anywhere else the note reads **Muted: all / + this mix** (about 56 and 55 px). At 64 px the app's own type squeezed "Muted for all" in against the strip's edges, which read badly (advocate's final pass), hence the 80 px floor.

**Copy mix from** copies each channel's mute in this mix with its level and pan; from the **Main mix**, every mute in this mix is cleared (the Main mix has none). Muted for everyone is never touched (it is the Stage's). **Undo copy** puts the mutes back. **Scenes** keep and recall both kinds. A saved player who leaves and returns comes back with their levels and pans in others' mixes but **not** muted in anyone's (the plan's 1.5: a player who returns silent in someone's ears is a trap). **More me** moves levels only; a muted own channel still moves and stays muted.

**Hover help.**

| Where | Help line |
|---|---|
| M, unlit | **Mute in Yash's mix.** Takes Electric out of Yash's headphones only. Everyone else still hears it; its level here is kept. · Click · M |
| M, unlit, channel muted for everyone | **Muted for everyone.** Nobody hears Electric. · Click: unmute it on the Stage, or also mute it in Yash's mix |
| M, lit | **Muted in Yash's mix.** Yash does not hear Electric; everyone else does. · Click: hear it again · M |
| Note "Muted in this mix" | **Muted in Yash's mix.** Only Yash does not hear Electric. · M on this strip: hear it again |
| Note "Muted for everyone ›" | **Muted for everyone.** Nobody hears Electric, in the room or in any headphones. Set on the Stage. · Click: go to the Stage, where M on Yash's marker unmutes it |
| Note "Muted for all / + this mix" | **Muted for everyone, and in Yash's mix.** Unmute it on the Stage and release M here for Yash to hear it. · Click: go to the Stage |

#### 1.4.3 The state note

A 30 px space above the pan: two lines of 12 px semibold words (28 px), centred, then a 2 px gap before the pan read-out, whose regular 11 pt numbers also differ in weight, so the note never reads as part of the pan (beginner-advocate). Each line is drawn up to 15% narrower before it would be cut (the plate's rule), so "Muted for / everyone ›" fits whole at 64 px ("everyone ›" about 59 px, 50 drawn narrower). Never an ellipsis: where a form does not fit, its short form is used (1.4.2, 1.6). It shows the one state that matters most, in this order: both mutes, muted for everyone, muted in this mix; on the pinned Mix strip, too loud (1.6). Otherwise it is blank headroom. It is not a control except where it is a link (muted for everyone, alone or with this mix). It is **never dimmed**: on a standby strip it is drawn after the strip's fade, at full strength (advocate's final pass).

#### 1.4.5 The pre-fader meter in a player's mix (beginner-advocate's fixes, 2026-12-08)

The meter shows the channel as it arrives at this mix, before the fader (1.4 table). So that a moving meter beside a fader at the bottom does not read as "I should hear this":
- A 1 px line in `text-1` crosses the meter at the fader cap's height, across the meter's whole width and 2 px beyond each side (so it is wider than the peak hold and brighter than the scale ticks), so the meter and the fader can be compared.
- When the fader is at the bottom (off), the meter dims to 45%.
- Help line: **Electric is playing.** How loud it arrives at Yash's mix, before this fader. Turned down here, Yash does not hear it. (The last sentence only while the fader is at the bottom; otherwise "The white line holds the last peak.")

#### 1.4.4 Plate states, groups, the Song strip

Shown on the plate, not as controls: "standby" (the strip dims to 42%, meter off; it is made live on the Stage or the phone. Its fader still sets and keeps its level in this mix, drawn dimmed, because the Mixes tab is the one home of levels; the level is what is heard when it goes live). Muted for everyone: name and meter dim to 45% and the plate keeps the player line; the state note above the pan, "Muted for / everyone ›", says it and is the link to the Stage (a click goes to the Stage with that instrument selected, where its M is; it changes nothing itself). Until the advocate's final pass the plate said "muted for everyone" too, as a second link; it was cut at 64 px and repeated the note.

**Groups.** Channels sit under their player. The arrow in a group header folds the group into one strip of the same width: the loudest meter of its channels and the plate "*n* ch". No fader, pan or M on it (a folded group is a view, not a control); its state note, pan and button rows are blank. In a player's mix its meter is the loudest of its channels' pre-fader meters. Click the arrow or double-click the strip to open it again.

**Song group** (headed "Song"; it was "Room"). In a player's mix only: one strip, **Song**, whose fader sets how loud the song's playback is in that player's headphones. It has no meter, no pan and no M (the engine has none of them for playback; the song is a finished stereo mix, so a pan would only be a balance; owner's request, 2026-12-08, following the plan); those rows stay blank. The Main mix has no Song strip: the room hears playback only through the players' headphones, which the band's facts line says ("Song playback: players' headphones only").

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

Only in a player's mix: 100 px, one shade lighter, washed in the player's colour. Its plate reads "Yash's mix" with "Level" under it; where the mix plays is not repeated here (it is the toolbar's Hears through, only). Fader: the mix level (`mixLevelDb`), wide meter with peak hold and clip light, typed value and peak read-out. Output and click are in the toolbar.

**The limiter light** (owner's request, 2026-12-08). Every player's mix has its own limiter before its output (it keeps a mix from hurting ears or overloading the output); until now nothing showed it working. The pinned strip keeps the same rows as the channel strips, so its fader stays in line with theirs:

| Row | On the pinned strip |
|---|---|
| State note (30 px) | **Too loud: / lower Mix level**, in `--lr-warn` orange, semibold, while the limiter holds this mix down by 3 dB or more, and for 3 s after (as the peak line holds 3 s), so a glance catches it. Blank otherwise. It names what to do and which control (the strip's head reads "Mix"). **Fit:** "lower Mix level" is about 85 px in the mockup's type against 89 px of room on the 100 px strip, so it fits without squeezing ("Too loud:" about 52 px); the pinned strip is always 100 px, so there is no narrow case. The app must check the same with its own type (a test hook, as for plates) |
| Pan (32 px) | Blank (a mix has no pan of its own) |
| Button row (24 px) | **Lim**, centred: the shell's Output master light, the same drawing and size (`MasterControls::paint`: a rounded 1 px box, 10 pt bold "Lim"; `text-off` on `bg-0` when idle; an orange outline with orange letters while limiting; filled orange with dark letters only while the Too loud words show). It lights while this mix's limiter reduces it by more than 0.3 dB and falls as the shell's does (same rule, so the two lights mean the same; the shell's Lim is filled likewise only while the Output is held down 3 dB or more, and 3 s after: advocate's final pass, so a filled light always comes with a reason to act). It is a light, not a button: a click selects nothing and does nothing |

**On the mix's button** (beginner-advocate, 2026-12-08; final pass the same day). While the words show, a 6 px `--lr-warn` **ring** (1.5 px, not filled, so it ranks below the filled orange of "hears nothing" and a missing output) sits at the right end of that player's button in the mix selector, so the limiting is seen from the Main mix or another player's mix too. It goes with the words. Its help: "Yash's mix is too loud: lower its Mix level." In the **Mix** menu the item says it in words: "John's mix · too loud". When the selector is the narrow dropdown (1240), the closed dropdown shows one ring before its arrow while any mix other than the one shown is too loud.

Two thresholds on purpose: a drum hit that touches the limiter for a moment lights Lim (honest) without words; the words come only when the mix is clearly being squashed. **Engine**: one read-out per mix, like the shell's `limiterDb` (the plan's step 5).

Hover help:
- Lim, idle or lit: **Lim.** Lights when Yash's mix is too loud for its output and Live Room holds it down. Pull the Mix level down (or the loudest channels) until it stays dark.
- The note: **Too loud.** Yash's mix is too loud for its output, so Live Room is holding it down and it may sound squashed. Lower the Mix level until the words go.

It is not a warning in the header band: brief limiting is normal and the band's orange is kept for "Yash hears nothing" and shared or missing outputs.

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
| Muted for everyone (on the Stage) | Name and meter at 45% (in a player's mix the pre-fader meter is dark); plate keeps the player line; state note "Muted for / everyone ›" in mute blue with a link underline, the one link to the Stage with that instrument selected; this mix's M unlit, a click opens its menu (1.4.2) |
| Muted in this mix (2026-12-08) | M lit blue; state note "Muted in / this mix" in blue; meter still moving at 45%; name, plate and fader unchanged (1.4.2) |
| Both mutes | M lit; note "Muted for all / + this mix" ("Muted: all / + this mix" below 80 px or where it would not have 3 px clear); meter dark (1.4.2) |
| Fader at the bottom, a player's mix | Pre-fader meter at 45%, a bright line at the fader's level across it (1.4.5) |
| Panned (2026-12-08) | Bar filled from the centre to the thumb; read-out "L30" |
| Mix plays from one output (2026-12-08) | Every pan in the mix disabled: no thumb, no fill, read-out "off" in `text-off`; the header band says "One output: pan is off · choose a pair in Hears through"; the stored values kept (1.4.1) |
| A channel is doubled (built at D7, 07 A3b; `Engine::isDoubled`) | That strip's pan only, in every mix: disabled as for one output, read-out **doubled** in `text-off`; no header band line of its own. One output wins ("off"), and then the one-output line names the Doubler: "One output: pan is off and Yash can't hear the Doubler · choose Outputs 1-2 in Hears through", naming the first free pair ("a pair" when none is free; Main mix: "... and the room can't hear the Doubler · choose ... in Output"). Phone: the same, with "Doubled: plays on both sides. Turn off Yash's Doubler to pan it." under the bar (short: "Doubled: turn off Yash's Doubler to pan."; `sends[].doubled`). A drag on it flashes the read-out |
| A player's mix limiting (2026-12-08) | Lim an orange outline on the pinned strip; filled, with "Too loud: / lower Mix level", while it holds the mix down 3 dB or more, and 3 s after, with an orange ring on that player's mix button and "· too loud" after its Mix menu item (1.6) |
| First Main mix pan (once) | "Pan in the Main mix also sets where Electric's takes play back." in the header band for 8 s (1.4.1) |
| Standby | Strip at 42% (its state note, if any, at full strength), meter off, plate "standby". The fader still works (drawn dimmed): its level is kept and heard when the instrument goes live. Its help adds "On standby: the level is kept and heard when it goes live." |
| Selected | Plate one step lighter with the selection outline (selection is shared with the Stage) |
| Typing a value | Field outlined; Return accepts, Escape cancels |
| Mix plays from no output | Orange "No headphones chosen: Yash hears nothing" in the band (Main mix: "Off: the room hears nothing"); the toolbar's Hears through text orange |
| Output shared by two mixes | Orange "Shares Outputs 3-4 with John's mix" in the band; the menu item says who |
| Output not connected | "Outputs 5-6 (unavailable)" in orange, in the toolbar and the band |
| All eight player mixes taken | The ninth player has no button; help line: "Live Room can carry eight player mixes, and they are all taken." |
| Recording | Nothing changes here except the shell's red dot and Stop (levels, pans and mutes in a mix can still be changed: they are not recorded) |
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
| Option-Left / Option-Right | Pan the selected channel 5 left / right (with Shift: 1) (2026-12-08) |
| Option-Return | Type a pan for the selected channel (2026-12-08) |
| M | Mute the selected channel in this mix, or unmute it (a player's mix; in the Main mix the help line points to the Stage marker's M) (2026-12-08) |
| Space, R, K, Cmd 1-3, ?, Cmd . | Global |

Gone: G, I (and S, Opt S, Opt M, which were never built). M is back (2026-12-08), now as mute in this mix; there is no solo. Cmd Z still says that undo is a Studio thing and points to Copy mix from > Undo copy.

Mouse: drag, Shift-drag fine, double-click 0 dB, click the number to type, scroll 0.5 dB, click the clip light to clear (Option-click all). Pan: drag, Shift-drag fine, double-click or Option-click centre, scroll, click the read-out to type (1.4.1). M: click.

### 1.10 Hover-help text

| Control | Help line |
|---|---|
| Mix selector, Main mix | **Main mix.** What the room hears through the main outputs. · 0 |
| Mix selector, player | **Yash's mix.** What Yash hears in their headphones. Changes here affect nobody else. · 1 |
| Mix menu (when the buttons do not fit) | **Mix.** Whose mix the faders below set: the Main mix (what the room hears) or one player's headphones. Keys 0 to 9. |
| More me | **More me.** Raises Yash's own channels against everyone else, in this mix only. Their faders move with it. · Drag · Shift-drag fine · Click the number to type |
| Copy mix from | **Copy mix from.** Replace this mix's levels, pans and mutes with another mix's. Undo copy, in this menu, puts the old ones back. |
| Output (Main mix) | **Output.** Which outputs on the interface the Main mix plays from: the room's speakers. · Click: choose |
| Hears through | **Hears through.** Which output on the interface Yash's mix plays from. Yash's headphones should be plugged in there. · Click: choose |
| Hears the click | **Hears the click.** Whether Yash hears the click when it is on. K turns the click on and off for the band. (Click off: "The band's click is off; press K to turn it on.") |
| Header band | **Yash's mix.** You are changing what Yash hears. · 0: back to the Main mix |
| Group header | **Yash.** Their channels. · Click the arrow: fold into one strip |
| Fader, Main mix | **Electric.** Level of Yash's electric guitar in the Main mix: the room's speakers, and its recordings when played back. Headphones are set in each player's mix. · Drag · Shift-drag fine · Double-click 0 dB · Scroll 0.5 dB |
| Fader, player mix | **Electric in John's mix.** How loud Yash's electric guitar is in John's headphones. (Own: "John hearing themselves: ...") (same actions) |
| Fader, muted channel | **Electric (muted for everyone).** Nobody hears it. Unmute it with M on Yash's marker on the Stage. |
| Meter, Main mix | **Level.** How loud this channel is right now in the Main mix. The white line holds the last peak. |
| Meter, a player's mix (2026-12-08) | **Electric is playing.** How loud it arrives at Yash's mix, before this fader. Turned down here, Yash does not hear it. (1.4.5) |
| Pan, M, state note, Lim | Sections 1.4.1, 1.4.2, 1.6 |
| Clip light | **Clip light.** This channel went over 0 dB. The light stays on until you click it. · Click: clear · Opt-click: clear all |
| Peak read-out | **Peak.** The loudest level since you last cleared it. · Click: clear |
| Name plate | **Electric.** Yash's. · Click: select, then Left and Right choose the next channel, Up and Down nudge, Return types a level |
| Standby plate | **Acoustic (standby).** Not sounding. Yash makes it live on the Stage or from their phone. Its level can still be set here. |
| Folded group | **John, 2 channels.** Folded. · Click the arrow or double-click: open |
| Song strip | **Song.** How loud playback is in Yash's headphones. (No pan: the song is already a stereo mix.) |
| Pinned strip fader | **Yash's mix level.** Overall level of Yash's mix, after all its channels. |

### 1.11 Every removed thing, checked against the engine

| Engine value | Was set on Mixes by | Its one home now |
|---|---|---|
| `Member::gainDb` (Main mix level) | Main mix strip fader; inspector Level; Send overview Main column; also the Stage marker and Stage inspector | **Mixes, Main mix, strip fader** (only) |
| `sendDb` / `setSendDb` (channel in a player's mix) | Player mix fader; Main mix Sends bars; Send overview cells; inspector "In each mix"; Stage inspector Output to mixes | **Mixes, that player's mix, strip fader** (only) |
| `sendDb` of `Engine::studioChannelId` (Song level per mix) | Song strip in a player's mix; its Sends in the Main mix; overview | **Mixes, that player's mix, Song strip** (only; phones cannot set it, as before) |
| `Member::pan` (Main mix pan; **Engine**, 2026-12-08) | New | **Mixes, Main mix, pan bar** (only; phones cannot set it) |
| send `pan` / `setSendPan` (a channel's pan in a player's mix; **Engine**) | New | **Mixes, that player's mix, pan bar**; the player's phone (stage 5) |
| send `muted` / `setSendMuted` (mute in this mix; **Engine**) | New | **Mixes, that player's mix, M**; the player's phone (stage 5) |
| A player's mix limiter reduction (**Engine**, a read-out) | New | Shown only: **pinned strip, Lim** |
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
2. Two mutes on the phone (M on the card, M "mute me" in the dock) are both the Stage marker's mute. Keep one per instrument on the card; the dock's is a shortcut for all of mine. Revised 2026-12-08 (beginner-advocate): they are buttons with words, **Mute for everyone** on the card and **Mute me** in the dock, so the only bare M on the phone is mute in my mix.
3. Words to match the Mac: "Plays from" → **Hears through**; the Click toggle → **Hears the click**; "Me" on own channels → **own**.
4. The phone's "Instrument setup" sheet (plugin, input, amp, remove) mirrors the Mac's **Player settings**; open question 9 below (keep set-up on the phone?) still stands.
5. The phone can still not set the Song level in a player's mix; the Mac's Song strip is its only home.
6. **Pan and mute in my mix** (owner's request, 2026-12-08; protocol `sendPan`, `sendMute`, and in `/state` `mix.mono`, `sends[].pan`, `sends[].mutedHere`, from the plan's 1.6). On each channel row of My mix (screen 3), opened by tapping the channel's name: a pan bar and an **M** for "mute in my mix". Words: "Muted in my mix" on the row's second line when on; a channel muted for everyone keeps "Muted for everyone" and an unlit M, as on the Mac. No pan on group rows, on the Song or for the Main mix (the Main mix is leaving the phone). When `mix.mono`, every pan reads "off" and one line under More me says "One output: pan is off." When the mix is limiting, "Too loud: lower Mix level" shows above the dock's My headphones fader, in orange (2.2). The meters under the faders become pre-fader with the Mac's (`sends[].level`). **Protocol, beyond the plan:** `/state` needs `mix.limiting` (true while the Mac shows the Too loud words) for the line above My headphones, and the My sound card's "Muted in your mix" reads `sends[].mutedHere` of the player's own channels in their own mix (no new field). Drag rules as for faders: one command per 70 ms, the server's value ignored for 1.2 s after a touch.

### 1.13 Where the old Mixer tab went

| Before the redesign | Now |
|---|---|
| Left list "MIXES" | Mix selector (0 to 9) |
| Heading and sentence per mix | Header band; help line |
| "This mix is off..." / "Shares its output with..." notices | Orange warning in the band and on the toolbar's output control |
| One fader strip per instrument, grouped by member | Strips under player group headers, width automatic |
| MUTED / STANDBY tags | Dimmed strip; "Muted for / everyone ›" as the state note, "standby" on the plate |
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
- **Dock**, always above the tab bar: **Mute me** (a button with words, 44 px high: silences my instruments for everyone; blue when on; it was an M, changed 2026-12-08 so the only bare M on the phone is mute in my mix) and **My headphones** (overall level of my mix, with its meter). While my mix is limiting (the Mac's "Too loud" words show), one orange line above the My headphones fader reads **Too loud: lower Mix level** (2026-12-08).
- "..." in the name bar: Headphone output ("Plays from", with the same warnings as today), Copy the Main mix, Reset More me, Not Yash?, Rename me.

**3. My mix, a group open**
- The group's channels appear under it, indented, each with its own fader: "Electric **own** Yash", "Acoustic **own** Yash · standby" (dimmed, still adjustable), "Electric John · standby".
- When the page is scrolled, More me shrinks to a 70 px bar that stays at the top.
- A group fader moves all its channels together and keeps their differences.
- **Pan and mute in my mix** (owner's request and the beginner-advocate's review, 2026-12-08). The always-visible channel row stays as it was: name, second line, value, fader with its meter. **Tapping the channel's name** opens the row (a small arrow after the name turns down); tapping it again, or opening another, closes it. One open at a time. Heights:

  | Part | Height | Holds |
  |---|---|---|
  | Channel row | 62 px | The fader's touch band is the middle 44 px (9 px above and below it stay dead) |
  | Space | 8 px | Nothing to touch |
  | Pan row (opened) | 44 px | "Pan" caption at the left (12 px, grey), the pan bar (6 px track, the whole 44 px is its touch band; read-out "Centre", "L30" at its right), then 8 px, then **M** 44 x 44 at the right end |
  | Space | 8 px | Then the next row |

  So the fader's touch band and the pan's are 17 px apart (9 + 8), and the pan's and the next row's fader 17 px (8 + 9): at least 8 px between any two drag controls, as asked. Opened, a channel takes 122 px.
- The **M** is unlit grey or filled blue: "mute in my mix". It is the only bare M on the phone. When on, the row's second line reads **Muted in my mix** in blue (on my own instruments, **Muted in my mix: only you don't hear it**), and its meter keeps moving, dimmed; this second line shows with the row closed too. A channel muted for everyone reads "Muted for everyone" with the M unlit and its meter dark. On standby and muted in my mix: **standby · muted in my mix**. Pan: drag (relative, like the faders), double-tap for Centre. A group row shows neither, only "1 muted in my mix" in its count line when it applies.

**4. My sound, guitarist**
- **Instrument switch**: one segment per instrument (Vocals, Electric, Acoustic); a green dot marks the ones that are live.
- **Card**: **Live** (green when sounding; tap to go to standby; only one instrument is live at a time, microphones always are), **Mute for everyone** (a button with words; it was M, 2026-12-08), **Volume for everyone** with meter. When this instrument is muted in my own mix, the card shows **Muted in your mix** in blue under the instrument's name, with a link to My mix, because otherwise I see a live, unmuted instrument and hear nothing (beginner-advocate, 2026-12-08).
- **Preset bar**: previous, name (tap for the preset folders), "edited" mark, next, **Bypass**.
- **Section tabs**: Utility, Amp, Pedals, Cab, EQ, Post FX, exactly today's sections and contents.
- **The amp**, drawn as hardware as today: Imperial MK II badge, Amp on, Rhythm channel (Volume, Treble, Bass), Lead channel (Volume, Tone, Mid bite), Reverb, Tremolo (Speed, Depth), Rhythm / Lead switch. Knobs: drag up or right, double-tap resets, the big read-out appears while dragging. The amp picture keeps its own colours (it is a picture of a thing, like the Stage's room); the chrome round it is neutral.
- "..." in the name bar: **Instrument setup** sheet with today's set-up items: rename this instrument, Sound (which plugin), How it looks (the amp's picture, 2.6), Input, **Plugin window on the Mac** (today's Window view with zoom), Add an instrument or mic, Remove this instrument.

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
- **Proposal (2026-12-12, ux-designer, after the beginner-advocate's S5): the amp's phone group "Levels" is shown as "Before and after the amp".** It holds Input level, Gate, Output level, Transpose and the Doubler: "Levels" hides the two that are not levels, so a player looking for Transpose or the Doubler would not open it. The group's id `levels` stays; only its shown name changes (plugin-host, at D3). Chosen over "visible without scrolling" because that depends on the phone's size and on what is above the list, which the design cannot promise. For the owner with the Doubler's other questions (`docs/nam-plan.md` 5e section 12).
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
| "Amp" chooser (Turquoise, Red, Brown, Cream, Show the amp, No amp in the room) | **How it looks** (2.6, 2026-12-14): today a row **Amp picture** in the card opening a sheet; after stage 5 the same sheet from Instrument setup. It covers every guitar or bass with a plugin, not only the three |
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

### 2.6 How it looks on the phone (2026-12-14, amp looks Phase 1)

**Proposed by the ux-designer, step 1a of `docs/amp-looks-plan.md` (section 9); the Mac's half is `Design/03-stage.md` revision V. Second version the same day, after the beginner-advocate's review (`03-stage.md` V21). Not yet reviewed by the mobile-app agent; nothing built.** Mockup: `Design/mockups/amp-looks.html`, frames H to I2. It is drawn in `Assets/remote.html` as the page is today (stage 5 has not started): its cards, `.field` rows, `.seg` buttons and full-screen `.sheet`. When stage 5 comes, the same sheet opens from **Instrument setup** (2.2 screen 4) instead of from the card; nothing in it changes.

**It replaces today's Amp chooser** (Tone King: four colours and "No amp in the room"; Nolly: "Show the amp" / "No amp in the room"; nothing for any other plugin). Every guitar, bass or acoustic whose `rig` row has `ampCan` gets it; nothing is shown where `ampCan` is false (Direct, keys, drums, microphones).

**In the card: one row.** Where the Amp chooser stood, between the plugin's button and Input, a `.field` row whose label **Amp picture** stands above a full-width button (beside it, the words were cut: 118 points left for 156 in the mockup) styled as the page's `select` (the same well, 42 high) holding the stack's picture at 40 x 30 (`/art/look/<ampItem>.png`; none for a look-alike or No amp), the words the Mac's folded row says (**Dark · 4 x 12 · 3 pedals**, **Matches the plugin (Tone King)**, **No amp**: `03-stage.md` V3) and **Change** at its right end. A tap opens the sheet. One row because the card already holds Live, Mute, Volume, Sound, Edit, Input and Remove, and the picker is a set-up choice, not something played with (2.3, "No set-up on the main screens").

**The sheet** (`.sheet`, as Presets): head **‹ Electric** · **How it looks** · **Done**. Under the head, grey: "Picture only: the sound is the same." Then, top to bottom:

| Part | What | Sends |
|---|---|---|
| **The picture** | The stack as the rooms draw it now, `/art/look/<ampItem>.png`, about 240 x 180 on the card's ground. A look-alike: no picture, the words "Now: Tone King Imperial's own amp, Cream combo. Choose a head or cab to use one of ours." in its place. Hidden: the words "No amp in the room" | |
| **Following** (only when `ampFollows` is not empty) | A wide button **Matches the amp sound** (`sound`) or **Matches the plugin** (`plugin`), lit (`.on`) when `ampHead` and `ampCab` are both empty | `ampLook` with head `""`, cab `""`, board as read |
| **Amp colour** (only `ampKind` `toneking`, while following) | `.seg` of four: Turquoise, Red, Brown, Cream | Today's `amp` with choice 0 to 3 |
| **Head** | Caption, then `.seg` of four from `ampLooks.heads` (Plain, Bright, Dark, Bass) | `ampLook` with the head tapped and the cab drawn now |
| **Cab** | Caption, then `.seg` of four from `ampLooks.cabs` (1 x 12, 2 x 12, 4 x 12, 4 x 10) | `ampLook` with the cab tapped and the head drawn now |
| **Pedals** | `ampBoardKind` `picture`: `.seg` **None 1 2 3 4** and the grey line "Just a picture. Your pedals are inside AmpliTube 5." · `real`: **Shown · None** and "The pedals on your board, as on the amp's Pedals page." · `own`: **Shown · None** · `""`: the row grey | `ampLook`, the board tapped (`none`, `1` to `4`; **Shown** sends `""`), head and cab as read |
| **Hide amp** | A wide toggle at the foot, lit while there is no amp (`amp` is -1) | Today's `amp`: choice -1 to hide; to show, see below |

- **Lit is what the room draws, the Mac's rule** (`03-stage.md` V5). The page lights the head and cab of `ampItem` (`nam_<head>_<cab>`) and the pedal count of `ampBoardItem` (or None when it is empty and `ampBoardKind` is `picture`), whether chosen or followed. **Matches** lit is the only sign of following. No half-lit state, no extra class.
- **Choosing a head or cab while following turns Matches off**: the tap sends the part tapped and the other part as drawn now (`id`, `head`, `cab`, `board`, all three every time), so nothing keeps following silently. A tap on a part already lit sends nothing.
- The page holds the control for about a second after a tap, as every control does (2.3), so the answer does not fight the finger, then shows what the Mac says.
- **The sheet stays open** after a tap, so several looks can be tried; the picture changes when the answer comes. **Done**, **‹ Electric** or the phone's back gesture close it.
- **During a take** (`recording` or `countingIn`): the card's row and the whole sheet are grey, and the sheet's first line reads "Not while recording: press Stop first." in place of the picture-only line. A tap does nothing. The take rule is kept, and is a change for the owner's band: **for the release notes**, "A phone can no longer hide or show an amp during a take, as on the Mac. Press Stop first."
- **A refusal or no answer** shows on the page's one message line (2.3): "Live Room did not answer, so nothing was changed."
- **Hide amp on**: the picture reads "No amp in the room"; Head, Cab and Pedals stay, grey, showing what was drawn.
- **Showing the amp again on Tone King**: today `amp` 0 to 3 is also Tone King's colour, so turning Hide amp off must not send 0 (turquoise) by accident. The page sends the colour it last saw shown (Cream when it never saw one); companion-sync to say whether the server keeps the colour apart from the hidden state, in which case any number shows and keeps it. **To settle at 1e.**
- **Two phones, or the Mac and a phone**, change the same value: the last to arrive stays and everyone reads it on their next look (plan section 9).

**Words.** The Mac's, with the phone's two differences: the sheet's title is **How it looks** (the "picture only" is in the line under it, where a phone's title has no room), and the built-in amp's pedals line names no player ("your board"), because the phone is the player's own. **Hide amp** replaces today's "No amp in the room" as the button; "No amp in the room" stays as what the empty picture says, and the card's row says **No amp**. No "impulse response" anywhere in the sheet.

**The plugin list on the phone** (`03-stage.md` V16): the Sound chooser lists the other plugins by the same rule as the Mac (offered when the band shows them, or when nothing but the built-in amp is made for the instrument), under an `optgroup` **More amps and effects on this Mac**. Today's "(other)" after their names goes.

**For mobile-app and companion-sync** (plan step 1e): the `rig` fields `ampCan`, `ampHead`, `ampCab`, `ampBoard`, `ampBoardKind`, `ampBoardItem`, `ampFollows`, `ampItem` and `/state`'s `ampLooks` as the plan's section 9 has them; the `ampLook` command; `amp` kept for Hide amp and Tone King's colours; `/art/look/<item>.png`; a mark on the other plugins in `band.plugins` so the page can group them (in place of the tab ending a name). The page draws no list of heads or cabs of its own: it reads `ampLooks`, so a head added later appears by itself. For a look-alike the "Now: ..." line needs the plugin's short name and, for Tone King, the colour's name: from `rig.plugin` and `amp`, or a field companion-sync adds.

**Not checked:** the sheet at 320 wide (an iPhone SE): five pedal buttons at `.seg`'s 40 high and 6 gap fit in 288; the four cab words ("4 x 12") at 14 px were not measured. The picture's weight over Wi-Fi (`/art/look/` serves the 480 x 360 cut-out; plan section 18 also lists it).

### 2.7 Neural Amp Modeler's screen (2026-12-14)

**Proposed by the ux-designer, not yet reviewed; nothing built.** The built-in amp gets a screen of its own, as Tone King, Nolly and Darkglass have: `Design/08-phone-amp.md`, mockup `Design/mockups/phone-amp.html`. Presets first, then **Tuning, Gate, Doubler and levels** (one folded row that always shows Transpose, Gate and Doubler; it replaces 2.3's proposed "Before and after the amp", the owner to choose), the chain **Pedals · Amp · Cab** as the page turner, and the page. Part N is built from today's commands (`param`, `preset`, `board`, `states`); Part L needs engine and protocol steps first (08 P6: the amp sound's and cab's names and states, choosing them from the phone, the meters, saving presets). It replaces the built-in amp's rows in 2.4 ("Generic plugin controls" for this plugin) and `07-built-in-amp.md` A11. In stage 5 its preset bar, folded row, chain and page sit under the My sound card unchanged (08 P8).

---

## Part 3. Proposed additions to the shared sheet

Used by the mockups with an `mx-` or `ph-` prefix, built only from existing tokens. If accepted they move into `tokens.css`.

| Addition | Why |
|---|---|
| `--mix-id` (set on the Mixes surface) and the "editing a mix" wash | The direction names the state; the wash percentages (7 / 20 / 24%) are new |
| **own** tag (11 px, identity fill) | Marks a player's own channels, desktop and phone (it was "me" until it was renamed so it is not confused with More me) |
| Group header (20 px) and folded-group strip | Grouping by player |
| Fader length cap (500 px) and blank space above the fader | Stops full-height faders (the Mixes tab no longer caps: advocate's final pass, 2026-12-08) |
| Automatic strip width, 64 to 160 px; scales as ticks below 80 | Replaces Wide / Narrow (revision 2026-12-07) |
| Phone mark with connected / adjusting states | Shows which phones drive which mix (phone; not on the Mac until the server knows who is who) |
| Phone components: fader row, More me, dock, tab bar, name bar, bars, tiles | Phone only |

---

## Revision (2026-12-21): the parts of an imported song in a player's mix and on their phone

Phase 1 of `docs/stem-split-plan.md` (step D1). The Studio's side is `05-studio.md` Revision U; the mock-up is `Design/mockups/studio-stem-split.html`, screens "7 Mason's mix" and "8 Phone". The Mixes tab of Part 1 now lives on each player's tab as their **Mix** page (`10-player-tabs.md` B7); the rules of 1.4 apply there unchanged, and this revision adds to its **Song** group (1.4.4). Nothing here is built.

**The engine behind it** (the architect's design, binding): six **part channels**, Drums, Bass, Guitar, Keys, Vocals and Other, beside the Song channel, each with a level and a mute in every player's mix (no pan: a part is a finished stereo sound). Automatic: a part is off in a player's mix while one of their instruments in use is of that kind (kit: Drums, bass: Bass, guitar: Guitar, keys: Keys); **Vocals and Other never automatically**. A player's change lasts for this song. After **Mix them like other tracks** (Studio) there are no part channels: the song is one Song channel again, as today.

### R1. A player's Mix page: the Song group (screen "7")

When the open song has parts, the Song group holds seven strips: **Our takes**, then a thin divider, then one strip per part the song has (a part the song lacks is not drawn), in the order Drums, Bass, Guitar, Keys, Vocals, Other, under their own sub-head "⚗ Everlong" (the flask and the imported song's name). The group head stays **SONG**. Without parts the group is as today (one strip, Song, "playback").

| Strip | What changes |
|---|---|
| **Our takes** | Today's Song strip (fader, no meter, no pan, no M), renamed while the song has parts: plate **Our takes**, second line **and tracks**. It carries everything the song plays except the parts. Tip: "**Our takes and tracks**: everything the song plays except Everlong's parts." |
| **A part** (Drums ...) | A strip in the part's identity colour: no pan (the row is blank), **M** = muted in this mix, fader, meter (one per part: the engine's part meters), dB value, plate with the part's name and a second line: **auto** while nothing was changed, or **Reset** (a link) once it was |
| **Off by the rule** | M lit blue, the state note **Off: Mason / plays drums** in mute blue (in place of "Muted in this mix"), meter dimmed as for any muted channel. Tip: "**Drums of Everlong**. Off in Mason's mix: Mason plays drums (automatic). Click M to hear Everlong's drums. Lasts for this song." |
| **Changed** | Any fader move or M click on a part makes it "changed": the plate's second line becomes **Reset**. Tip on Reset: "Changed for this song. Reset: back to automatic (off while Mason plays drums)." |

- The side column gains one grey line while parts exist: "Parts of Everlong: Mason's changes last for this song. A new song starts with Mason's drums off again."
- **Copy mix from** copies part levels and mutes with the rest (from the Main mix: the parts go back to automatic). **Scenes** do not store them: they belong to the song.
- During a take a player's mix stays live, parts included (a player's mix is not part of the take).

### R2. The phone: My mix (screen "8", left)

**The switch first.** While the song has parts, **one switch per part that is off for this player by the rule** sits right under More me, worded with the song's name: **Hear Everlong's drums** (off). On puts the part back in this player's headphones, for this song. 56 px rows. A player with no such part has no switch.

Under the player's channel groups, a **Song** group when the song has parts (head "SONG"):
1. **Our takes** row: second line "and tracks", fader (the Song channel, which a phone could not reach before).
2. A thin divider and the sub-head "⚗ Everlong".
3. **One row per part** the song has, as a channel row (62 px: name, second line, value, fader with its meter). Second line: **Off: you play drums · auto** in mute blue (value reads "off"), **auto**, or **set by you · Reset** (Reset a 44 px tap target). Tapping the name opens the row's **M** (mute in my mix), as channel rows do (2.2 screen 3); there is no pan row.

Hear Everlong's drums and the Drums row's M are one value: either changes the other. Reset puts the part back to automatic.

### R3. The phone: Song tab (screen "8", right)

While a separation runs, waits or has failed, one read-only line above Record take, with the flask: "**Paused while you play** · Separating Everlong · 42 %", "Separating Everlong · 62 %", "Starts when the take ends", "Paused: Lee's mic is picking up sound." (after 2 minutes paused), "Separating stopped at 60 % · finish it on the Mac". Cancel, Carry on and the rest are on the Mac only (the plan's 6.4: import and separate are the Mac's). Under Record take: "Everyone is recorded at once. The backing song is not."

### R4. Status

| Control | Status |
|---|---|
| Part strips in a player's Mix page; auto / Reset; the Off note | Needs building: audio-engine (E1: part channels, the automatic rule, per-song storage of changes, part meters; architect's review R1), then studio-features / ux-designer (`MixerPanel` draws the strips from the channel list) |
| Our takes · and tracks (the Song strip renamed while parts exist), the divider and "⚗ Everlong" | Needs building: with E1 (today the Song strip carries all playback) |
| Phone Song group: switches, Song row, part rows, Reset | Needs building: companion-sync (C1: `mix.song`, `mix.backing`, `send` / `sendMute` for ids -2 and -10 to -15, a reset command), mobile-app (P1) |
| Phone Song tab job line | Needs building: companion-sync (C1: `band.job`), mobile-app (P1) |
| Mute in this mix, faders, meters, Copy mix from, the phone's channel rows | Built |

**Correction pending (found in D2):** the Studio's playback is in the Main mix (`Source/Engine.cpp` about line 909), so "The song plays only in headphones, not the speakers" (`Source/MixerPanel.cpp:30`, `10-player-tabs.md` 185 and 379) is wrong; it is corrected with E1 / U1, not now.

**Words**: in `docs/glossary.md`, "Import and separate" (proposed).

**For the beginner-advocate**: is "Off: Mason / plays drums" on a lit M read as "automatic, and I can change it"? (D2 answered: "Our takes · and tracks", a divider, the parts under "⚗ Everlong"; applied above.)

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
4. **Pan, solo and mute inside one player's mix are new.** *Answered by the owner, 2026-12-08* (approving `docs/mixes-headroom-plan.md`): pan per channel in every mix (players' and the Main mix), as a bar; mute in this mix (M) in players' mixes only; no solo. Specified in 1.4.1 and 1.4.2.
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
