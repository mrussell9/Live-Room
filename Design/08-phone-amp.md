# Neural Amp Modeler on the phone: design spec

**Status:** proposed by the ux-designer on 2026-12-14, at the owner's request ("a designed phone screen for the built-in amp, as good as the hand-built screens for Nolly, Tone King and Darkglass"). Reviewed by the beginner-advocate the same day (spec and mockup read as source); what changed is in P9a. Not yet reviewed by mobile-app or companion-sync. **Nothing built.** Mockup: `Design/mockups/phone-amp.html` (frames A to J; frames G to J are marked **needs engine work first** and must not be built before their step in P6).

It replaces `07-built-in-amp.md` A11 ("The phone, briefly") and the built-in amp's rows in `04-mixer-and-phone.md` 2.4. Rules it follows: `02-direction.md` (colour meanings, sentence case, phone sizes), `04-mixer-and-phone.md` part 2 (the phone's frame and behaviour rules), `07-built-in-amp.md` (the Mac's amp page: its words, its order, what a preset holds), `docs/protocol.md` sections 4, 6 and 7 (what the phone can read and send), the glossary.

**Why this screen matters.** For anyone without paid plugins, Neural Amp Modeler is the only amp, and the phone is how each player sets their own tone without walking to the computer. Today the phone shows it through the generic list (`Assets/remote.html` `arrange` and `showPlugin`, about lines 1776 and 5311): tabs named after the parameter groups (Levels, Pedals, Amp, Cab), full-width sliders, one card per pedal. Every control works, but nothing looks like an amp, the order is the parameters' order and not the sound's, and Transpose and the Doubler hide under "Levels".

---

## P1. The idea in one paragraph

**Presets first, then the same amp as on the Mac, read top to bottom in the order the sound goes.** At the top, the preset bar, larger than today (the research: "every amp-modeller phone app leads with presets", `docs/competitive-research.md` B.1 point 5; the owner favours presets). Under it one folded row, **Tuning, Gate, Doubler and levels**, that always shows the three things that change what a player hears without touching the amp (Transpose, Gate, Doubler) and opens to their controls. Then the chain the Mac's strip has, **Pedals · Amp · Cab**, as three line-art tiles that turn the page, each saying when its part is off. Then the page: the amp's face with its six knobs, the board with its footswitches, or the cab. A player who knows the Mac's amp page knows this one, and the reverse.

## P2. What the phone can do now, and what needs engine work first

"Now" means with the commands and fields in `docs/protocol.md` today: `param` (with `shape`), `preset`, `/params` (`presets`, `board`, `shape`), `/values` (`v`, `t`, `preset`, `presetEdited`, `states`), `/state` (`mix.hears`, `mix.freePair`, `sends[].doubled`). The Nx steps are in P6.

| Part of the screen | Now | Needs first |
|---|---|---|
| Preset bar: ‹ name ›, **edited**, the list of the band's presets with their folders | Yes: `preset`, `presets`, `presetEdited` (built-in amp presets are listed by `presets::listFor`, `Source/Presets.cpp`) | |
| Loading a preset changes the amp sound, cab and board | Yes, through the preset (a preset holds them, 07 A8) | |
| **Save as a new preset...**, **Save changes to** *name*, **Put my edited ... back** | No: no phone command | N5 |
| Every knob and switch: Input level, Transpose, Gate and Gate on, Doubler and Doubler spread, Output level, the six amp knobs, every pedal's switch and knobs, Cab on | Yes: `param` | |
| The board's pedals in order, their names, which are not playing and why | Yes: `board`, `states` | |
| A pedal's paint on its card | The paint's id only (`board[].colour`) | N7 (its colour and ink) |
| The Doubler's one-output line | Yes: `mix.hears`, `mix.freePair` (the words are today's, `doublerNote`) | |
| Tiles: **Pedals** (dimmed when none is on), **No pedals**, **Cab** (dimmed when off) | Yes: from `board` and the switches' values | |
| The amp sound's and the cab's **names**; **No amp sound yet**, **No impulse response yet**; a sound **not on this computer**; **No cab** on the tile | **No.** The phone is told none of it (`describePlugin` sends no names; `Remote.cpp` has no `ampName`) | **N1** |
| The real head and cab picture (the look chosen for the sound) | No | N1 and N2 (amp-looks plan step 1e) |
| **Choosing** the amp sound or the cab from the phone | No: Mac only (protocol 9). `Processor::setAmpSound` and `setCab` exist but are reached only by test commands | N3 |
| The Input level meter with its green marks, and the coaching ("Play something: the bar should move.") | No: the amp's meters are not in `/values` | N4 |
| Mic position | Not in the engine at all (every cab is one file, 07 A4 "As built") | Not drawn |
| Adding amp sounds or impulse responses, making pedals, putting pedals on the board or moving them | Mac only by decision (07 A11, A17.10), not for lack of a command | Not on the phone |
| How it looks (the head and cab in the rooms) | Its own sheet, `04` 2.6, from the card (later Instrument setup) | amp-looks plan |

**So the screen comes in two parts.** **Part N** (frames A to F) is built now from what exists. **Part L** (frames G to J) adds what N1 to N3 unlock, each piece only when its step is built and its tests pass (CLAUDE.md: "Do not draw a control the engine cannot back").

**Recommendation for the owner: build N1 before this screen reaches public users.** It is read-only and small (P6), and without it the phone cannot tell a player that they have no amp sound yet, which is the first thing every new player meets (07 A6). Part N is still worth building first for the band, whose players have sounds.

## P3. The screen, top to bottom (Part N)

Phone 390 x 844 (an iPhone 14), drawn in `Assets/remote.html` as the page is today; stage 5 changes only the frame (P8).

```
 ‹ Back                                   Window      today's top bar
 Neural Amp Modeler                                   h1
 Yash · Electric                                      sub
 [‹] [ Crunch rhythm              EDITED  ⌄ ] [›]     preset bar, 52 high
 ┌ Tuning, Gate, Doubler and levels                 › ┐   folded row, 56 high,
 │ [−2] Whole step down · Gate on · Doubler           │   two lines
 └────────────────────────────────────────────────────┘
 [  pedal  ] [  head   ] [   cab   ]                  the chain, 72 high
    Pedals      Amp         Cab
 ───────────────────────────────────────────
 the page: Amp (default), Pedals or Cab
```

### P3.1 The preset bar (presets first)

- Today's `pickpreset` bar, made the most prominent thing on the screen: **52 px high**, the name **18 px semibold**, ‹ and › 52 x 52. **EDITED** under the name as today. No Bypass (this amp has no bypass parameter).
- A tap on the name opens today's presets sheet (`openPresets`): the band's presets, in their folders, the current one ticked; "Built in" first when Live Room comes with any (07 A8). **One tap loads and the sheet stays open**, so a player can try several (as the Mac's amp-sound list does, 07 A5); Done or Back closes it. That is a change to `openPresets` for this plugin only; Superior Drummer's sheet keeps closing, its kits take seconds.
- At the foot of the sheet, grey: "Saving presets is on the computer: Yash's gear › Preset › Save as a new preset..." (until N5).
- No presets yet: the bar reads **No preset** with its arrows grey; the sheet holds only that grey line.
- **During a take** presets load as always (an amp's preset is allowed during a take, protocol 6, `preset`).
- **The sheet's head lines**, grey: "Tap one to hear it. Done when you like it." and under it "Presets don't change your tuning, Doubler or levels." (Advocate 8: the first version's one dense sentence did not say the preset is already loaded.) **Done** is the sheet's lit button. A preset holds the amp sound, the cab, the pedals, the Gate and the amp's knobs; Input level, Output level, Transpose and the Doubler stay with the player (07 A3a, A3b, A8: they stay with the player; `playersOwn` in `Source/Amp.cpp`, about line 4184.)

### P3.2 Tuning, Gate, Doubler and levels (one folded row)

The Mac's strip holds five things around the chain: Input level, Transpose and Gate before it, Doubler and Output level after it (07 A3). On a phone they cannot all stand above the amp without pushing it off the screen, and three of them (Input level, Output level, the Gate's amount) are set once. So:

- **Folded (the default):** one 56 px row of two lines, the card colour: its title **Tuning, Gate, Doubler and levels** (15 px semibold), named by what is inside (advocate 3: "Before and after the amp", proposed in `04` 2.3, describes the signal path, which beginners do not think in; nobody looks "after the amp" for a doubler. The owner to confirm, with 2.3), under it a short summary in signal order (13 px, grey), and › at the right. (Title and summary on one line were drawn first and do not fit 358 px: about 190 + 150 + padding.) The summary:
  - **Transpose, always, in words**: **As tuned** at 0; otherwise its number on the filled off-white plate with dark figures, as on the Mac ("Never a mystery", 07 A3a), then its words: **[−2] Whole step down** (advocate 1: the summary must say where tuning lives, and a bare "−2" means nothing to a guitarist).
  - **Gate on** / **Gate off**.
  - **Doubler** when it is on, in full text colour; **Doubler (not heard)** when it is on and the player hears one output (`mix.hears`, the same rule as the line under it); nothing when off.
  - So a player at rest reads "As tuned · Gate on ›"; tuned down and doubled, "[−2] Whole step down · Gate on · Doubler ›".
- **Opened** (a tap anywhere on the row; › turns down; the choice is remembered on the phone, as section and scroll are): two cards under the row, in signal order.
  - **Before the amp:** **Input level** (knob, "0.0 dB"; its 0 dB tick at the parameter's 0 dB, which is two thirds of the knob's travel, and its arc lit from there, up or down), **Transpose** (today's `stepper`: −, the number on the plate when not 0, +; under it the Mac's words, **as tuned**, **whole step down**...; a tap on the number opens the list of 25 with their words), **Gate** (knob "−70.0 dB", its switch under its value, the knob dimmed while off).
  - **After the amp:** **Doubler** (a column titled **Doubler** with its switch beside the title, and the knob under it labelled **Spread**, never "Doubler", which would read as "how much doubling" (advocate, must fix); reading "6 ms · tight", dimmed while off), then today's one line under it (`doublerNote`: "Sounds like two guitarists playing your part, one left, one right." while off; "Not heard in your headphones: one output. Choose Outputs 1-2 in Hears through." when it applies), **Output level** (knob, 0 dB at two thirds as Input level).
  - Inside the opened row the two cards keep the small headings **Before the amp** and **After the amp**: there the order is useful, and the title above already says what is inside.
  - Each knob's label in sentence case (`02` 3.2: the capitals are the Mac page's alone; "the phones say the same names in sentence case").
- Why folded and not a tab: Transpose and the Doubler change what the band hears; they must show on every page, which a tab would not do. Why one row and not two (before above the chain, after below the page): the summary keeps the Doubler in sight on a long Pedals page.

### P3.2a Is my guitar coming in?

A thin meter (4 px, today's `.meter`) runs under "Yash · Electric", from `rig[].level` in `/state`, which the phone already reads for its other screens: the instrument's level as the band gets it, after the amp. It answers "is anything coming in?" without the Mac (advocate: nothing on the screen did). It is not Input level's meter (that needs N4, which the advocate asks to bring ahead of N5 and N6; P6's order is changed accordingly).

### P3.3 The chain: Pedals · Amp · Cab

- Three tiles in one row, in signal order, as today's `tiles` (Nolly's amp row) but 72 px high: our own **line art**, single weight, in off-white, the same drawings as the Mac's chain (07 A3: a pedal, a head, a cab), with the word under each. **One pedal however many the board has** (the owner, 2026-12-14, for the Mac's tile).
- The page in view is the lit tile (off-white fill, dark drawing), as `.tile.on`. A tap turns the page; turning a page changes no sound.
- A part that is off dims its tile and says so, the Mac's words: **Pedals** dimmed (no pedal on), **No pedals** (empty board), **Cab** dimmed (cab off). With N1: **No cab**, and the Amp tile **No amp sound**.
- The screen opens on the page the phone last showed for this instrument; the first time, **Amp** (07 A2's default).
- It replaces the chips row for this plugin, and is sticky at the top while scrolling, as the chips are today.

### P3.4 The Amp page

- **The face**: one panel in our own warm dark ground (`#241d16`, the tone of the Mac page's surface; no maker colour), with the six knobs in two rows of three, in the order printed on the head: **Gain · Bass · Middle / Treble · Presence · Volume**. (07 A11 put Volume first; the Mac's head order is kept instead, so the two screens read the same.)
- **The knobs** are the Mac strip's line work, drawn by today's `knob()` with a new look `line`: a flat disc a shade darker than the ground, a 1.5 px off-white outline, one off-white pointer, a thin off-white arc from the start to the value, eleven tick dots outside. 64 px dials, label under, value under that ("6.5"). Bass, Middle, Treble and Presence have a larger tick at 5.
- Gestures as every phone knob: drag up or right, the large read-out while dragging ("Treble 6.5"), double-tap to the parameter's start value (5; Gain 5; Volume 5).
- Under the face, one grey line: "At 5, Bass, Middle, Treble and Presence sound as recorded." (07 A4's help, the one sentence a beginner needs, because the phone has no help line. Advocate 6: "flat" reads as out of tune to a guitarist; these are the pedals' own words.)
- **No picture of a head in Part N.** The phone does not know which head the sound wears (N1, N2), and a stand-in head must not be drawn (the owner, 2026-12-12: "that amp looks terrible"). The chain's line art is the only drawing.

### P3.5 The Pedals page

- **The board's footswitches first**, one row across the top of the page, in the board's order, left to right as on the Mac (07 A17.1), a small chevron between two: one button per pedal, up to four, sharing the width (about 84 px each with four) and 76 px high, holding a strip of the pedal's paint (N7; until then the card colour), its name on up to two lines (one line cut "Green Dr..." at three pedals in the first drawing) and its light: **green when on and heard**, dark when off; a pedal **not playing** for any reason (missing, unreadable, or the computer at its limit) has a dark light and reads **not playing**, never a green "on" while nothing is heard (advocate, must fix) (green is "on, signal" on every surface, `02` 3.1; the Mac's own Boost light is green too). A tap switches that pedal. This is the one control for each pedal's on and off on this screen; it puts every footswitch under the thumb without scrolling, which is what a player needs between a verse and a solo.
- **Then one card per pedal**, top to bottom in the same order, as today's `stomp` cards: the paint, the name printed in our ink, the knobs in the board's order for that pedal (**Drive, Tone, Blend, Level**; the Boost's **Drive, Tight**), laid out as the Mac's (one knob centred, two or three in a row, four as two rows of two), and at the card's foot its name and **on** / **off** in words. A card has **no light** (advocate 2: a light without a switch looks like a dead switch); a pedal that is off has its card dimmed, as today's `stomp`. The one switch is in the row above.
- **A pedal not playing** keeps its button (reading **not playing** when its file is missing or unreadable) and its card, which says why at its top, grey, the words built today (`pedalWhy`): "Not playing: not on this computer. Fix it on the computer: Yash's gear › Neural Amp Modeler › Pedals." (no knobs, no switch); "Not playing: computer at its limit. Try again on the computer." (its footswitch reads **not playing** and still switches, its knobs dimmed and still working, as on the Mac).
- **Empty board:** no row, no cards, one grey line: "No pedals on the board. Add them on the computer: Yash's gear › Neural Amp Modeler › Pedals › Edit pedals."
- Under the last card, as built: "Adding and moving pedals is on the computer: Yash's gear › Neural Amp Modeler › Pedals › Edit pedals."
- The board changes when a preset, a scene or the Mac changes it: `shape` changes, the page reads `/params` again and redraws (protocol 7, built). A footswitch or knob touched across that moment is not done (`param`'s `shape`), as today.

### P3.6 The Cab page

- One panel: **Cab** with its switch at the right (Cab on), and the line under it, the Mac's words: on, nothing; off, "Cab off: you hear the amp without its speaker cabinet. Most amp sounds sound thin and fizzy like this."
- That is all Part N can say. With N1 the panel names the cab and gives the empty and missing states; with N3, its chooser (P5).

### P3.7 Behaviour (all pages)

- **During a take** today's recording bar (stage 5: the recording strip, `04` 2.1) stands above the preset bar, with one grey line under it on this screen: "Changes are recorded in your take." (advocate: the first version did not say what shows). Everything here works during a take: presets, knobs, switches, Transpose and the Doubler (07 A4; protocol 7: Transpose and the Doubler may be changed during a take).
- The page's rules are today's: one command per 70 ms per control, the server's value ignored for 1.2 s after a touch, `shape` sent with every `param` for this plugin.
- **Another phone or the Mac changes something:** the last change stays and this phone shows it at its next read (a quarter of a second). A board changed under the player redraws the Pedals page; the page in view and the folded row's state stay.
- **Loading** (the plugin just chosen): today's "Reading the controls..." in place of everything under the preset bar.
- **Window** stays in the top bar (the Mac's own view of the amp page, `/shot`), unchanged.
- **Anything this screen does not draw** goes to a **More** card at the foot of the page its group belongs to (`leftovers`, as every hand-built screen does), so a parameter added later is never out of reach.

## P4. Sizes

- Width 390 less 2 x 16 margin: 358 px. Tiles 3 x 114 with 8 gaps. Knobs 3 a row in 358: about 119 px a column for a 64 px dial. Footswitch row: the buttons share 358 less the chevrons (3 x 10): about 82 px each with four; a name longer than about 11 letters wraps to its second line. Drawn with three pedals (frames C, F); four and 320 px wide were not drawn.
- Heights before the page: top bar 46, h1 and sub 60, preset bar 52 + 10, folded row 56 + 8, chain 72 + 12: **316 px**, so the Amp face's first row of knobs is in view on a 667 px phone (iPhone SE) and both rows on 844.
- Touch targets at least 44 x 44 (`04` 2.1).
- The folded row's summary, measured in the mockup at 13 px: "[−2] Whole step down · Gate on · Doubler" 314 px, with "Doubler (not heard)" 334 px, which leaves the › about 10 px inside 358 (it touches the row's edge). Where it does not fit, the summary drops "Whole step down" before anything else and keeps the plate.

## P5. Part L: what N1 to N3 add (frames G to J)

**Needs engine work first. Not to be built before its step.**

- **The Amp page with N1 and N2 (frame G):** above the face, the stack the sound wears, the photoreal cut-out the rooms draw (`/art/look/nam_<head>_<cab>.png`, amp-looks plan section 9), 240 x 180 on the page's ground, and under it the amp sound's name, 17 px semibold. The face stays as in P3.4: the knobs are not drawn on the picture, because on a phone the head's six knobs would be 30 px apart, too close to touch.
- **With N3, the chooser (frame G):** the name becomes ‹ **Crunch** ⌄ ›, as on the Mac (07 A5): the arrows step through the band's amp sounds and wrap; a tap on the name opens **the list (frame H)**, a sheet headed **‹ Electric · Amp sounds · Done**, grey line "Every player can use these.", one 56 px row per sound with its small head (`head_<look>_112x80.jpg`, N2), its name and a tick on the one playing. **One tap chooses and the sheet stays open.** At its foot, grey: "Add amp sounds on the computer: Yash's gear › Neural Amp Modeler › Amp › Add amp sounds..." The Cab page gets the same: ‹ **2 x 12** ⌄ ›, the list headed **Cabs**, its foot "Add impulse responses on the computer: ... › Cab › Add impulse responses...".
- **Choosing during a take** follows the Mac (07 A4): allowed, unless plugin-host's measurement refuses it, in which case the chooser and its list are grey with "Not while recording: press Stop first."
- **A sound chosen marks the preset edited**, as on the Mac.
- **The empty state with N1 (frame I):** the Amp page shows, between the chain and the face, a card: **No amp sound yet** / "An amp sound is a small file (.nam) made by recording a real amp. Add yours on the computer: Yash's gear › Neural Amp Modeler › Amp › Add amp sounds..." / "Until then you hear your guitar as it comes in, through the tone knobs." Never orange (glossary). The face stays, working. The Amp tile reads **No amp sound**. The Cab page's card: **No impulse response yet** / "Most amp sounds need one: without it they sound thin and fizzy. Add one on the computer: ... › Cab › Add impulse responses..."; the Cab tile **No cab**.
- **A sound not on this computer with N1 (frame J):** one orange line under the preset bar, the Mac's words (07 A9): "Your electric is silent: the amp sound Crunch is not on this computer. Fix it on the computer: Yash's gear › Neural Amp Modeler." (A missing cab: grey, "Playing without its cab until it is found."). Orange because the instrument is silent, as the Mac's Sound card is. **One orange thing per problem** (advocate): the Amp page's card under it is grey and says what to press: "Find the file... on the computer, or choose another sound." with **Choose another sound** (N3 only).
- **With N4:** a slim meter at the left of Input level in the opened row, off-white, its good zone as two green marks, and the coaching line under it, the Mac's words ("Play something: the bar should move.", "Play loud: the bar should reach the green."). Red only at the top.
- **With N5:** the presets sheet ends with **Save as a new preset...** and, when edited, **Save changes to** *name* (with the Mac's question when another player uses it, naming them) and **Put my edited** *name* **back**.

## P6. The engine and protocol steps (for the architect to plan; owners proposed)

| Step | What | Who | Unlocks | Size |
|---|---|---|---|---|
| **N1** | Read-only, in `/values` for this plugin (it changes without `shape`): `sound: {amp: {name, look, state: "playing"\|"none"\|"missing"}, cab: {name, look, state}, includesSpeaker}`. From `Processor`'s chosen amp and cab (`Chosen {id, name, missing}`, `Source/Amp.h` about line 362) and `Sound::look` | plugin-host (an accessor on the message thread), companion-sync (`Remote.cpp`, protocol 7) | Names on the Amp and Cab pages, the empty and missing states, **No cab** / **No amp sound** tiles | Small |
| **N2** | The stack picture by its look (`ampItem`, `/art/look/<item>.png`: amp-looks plan step 1e, already planned) and the small heads and cabs for list rows (`Assets/amp/head_<look>_112x80.jpg`, `cab_<cab>_112x80.jpg`; they are in Resources, not BinaryData, so `/art/` cannot serve them today) | companion-sync | Frame G's picture, frame H's rows | Small |
| **N3** | The band's amp sounds and cabs listed (`Library::sounds`: id, name, look) with a stamp that changes when the Mac adds one; commands `ampSound {id, sound}` and `cabSound {id, sound}` by fingerprint, `""` for none (`Processor::setAmpSound`, `setCab`, reached today only by the test commands of the same name, `Remote.cpp` about line 2143). The take rule as the Mac's | companion-sync, plugin-host; architect to review (a choice loads a model off the audio thread, as on the Mac) | Choosing from the phone, frames G and H | Medium |
| **N4** | The amp's input peak (before Input level) and output peak in `/values` | plugin-host, companion-sync | The Input level meter and coaching | Small |
| **N5** | `ampPresetSave {id, name}`, save changes (with who else uses it), put back (`amp::savePreset`, `amp::putBack` exist) | companion-sync, plugin-host | Saving presets from the phone | Medium (the "uses it too" question) |
| **N6** | For each preset in `presets`: the amp sound's name and look it holds | plugin-host | A small head beside each preset in the sheet | Small, optional |
| **N7** | `board[].paint: {hex, ink}` from the art's table (`Assets/amp/page.json` `board.paints`, already tuned away from 07 A17.6's starting values), so the phone keeps no copy that could drift | companion-sync | Painted footswitches and cards | Small |

Order proposed: **N1, N7** (small, read-only), then **N4** (the advocate: nothing else answers "is my guitar coming in?"), then **N3** with **N2**, then N5, N6.

## P7. Words

Every sentence above is either the Mac's (07) or today's phone page's, except these, which are new:

| Where | Words |
|---|---|
| Folded row | **Tuning, Gate, Doubler and levels**; summary **As tuned** or the Transpose plate and words, **Gate on** / **Gate off**, **Doubler**, **Doubler (not heard)** |
| Opened row, the two cards | **Before the amp**, **After the amp** |
| Presets sheet, head lines | "Tap one to hear it. Done when you like it." / "Presets don't change your tuning, Doubler or levels." |
| During a take | "Changes are recorded in your take." |
| Footswitch | **on**, **off**, **not playing** |
| Presets sheet, foot (until N5) | "Saving presets is on the computer: Yash's gear › Preset › Save as a new preset..." |
| Amp page, under the face | "At 5, Bass, Middle, Treble and Presence sound as recorded." |
| Amp sounds sheet (N3) | **Amp sounds**, **Cabs**, "Every player can use these.", "Add amp sounds on the computer: ... › Amp › Add amp sounds...", "Add impulse responses on the computer: ... › Cab › Add impulse responses..." |
| Empty Amp page (N1) | "Add yours on the computer: Yash's gear › Neural Amp Modeler › Amp › Add amp sounds..." (07 A6's card, its button replaced by the route) |

Routes are written as the page already writes them (`pedalRoute`): *Name*'s gear › Neural Amp Modeler › *page* › *button*. "your" on the player's own phone, the name on another player's.

Glossary: one row added, **Tuning, Gate, Doubler and levels** (phone). Everything else is in the glossary already (Amp sound, Cab, impulse response, Pedals, Footswitch, Not playing, Transpose, Doubler, Input level, Output level, Gate, Gain, Volume, Presence, Boost, Drive, Tone, Blend, Level, Tight, Save as a new preset..., Find the file...).

## P8. For mobile-app

- One more entry in `SCREENS`: `{ test: /^neural amp modeler$/i, tabs: ['Pedals', 'Amp', 'Cab'], home: 'Amp', draw: drawNam, chips: 'chain' }` (the name is `amp::pluginName`). The chips row for it draws the three line-art tiles of P3.3 with their state words; the folded row of P3.2 is drawn by `drawNam` above the page.
- Parameters are found by **name** as the other screens do (`P('Gain')`), except the pedals, which go by `board[].on` and `board[].knobs[].i` (never by name: protocol 7), as `arrange` does today. Keep `pedalState`, `pedalWhy`, `doublerNote` and the Doubler spread's text (`textOf`); they are built and tested (`Tests/phone_pedals.py`, `phone_pan.py`).
- New parts: knob look `line` (P3.4), the folded row, the footswitch row. Everything else is today's: `knob`, `knobRow`, `stepper`, `flip`, `stomp`, `tiles`, `leftovers`, `openPresets`.
- The amber accent is not used on this screen: a switch that is on is off-white (as `.plate` and `.nolly` do), a pedal's light is green.
- **Stage 5:** the top bar, h1 and sub give way to the name bar and the **My sound** tab's instrument switch and card (`04` 2.2 screen 4); the preset bar, the folded row, the chain and the page follow the card unchanged. The chain is this plugin's "section tabs".
- Tests to write (qa-tester): every control sends the right `i` with `shape`; the folded row's summary for Transpose 0 and −2, Gate on and off, Doubler on, off and not heard; a `noRoom` pedal's footswitch reads not playing; the footswitch row and cards follow a board changed by a preset; a pedal `missing` and `noRoom`; the tiles' words; nothing drawn from N1 to N7 while the fields are absent.

## P9. Open questions

**For the beginner-advocate** (please review the spec and `Design/mockups/phone-amp.html`):
1. **The folded row closed by default.** Will a player who wants Transpose for a song in a lower tuning open "Before and after the amp"? Or should it open by default and fold once the player has seen it?
2. **The footswitches in one row above the cards**, rather than on each card as on the Tone King screen. One control per switch on the screen, and all of them in reach while playing; but a card with a light and no switch might look broken.
3. **"Before and after the amp"**: is it understood, and is "after the amp" clear for the Doubler and Output level? (The name was proposed in `04` 2.3 and is still the owner's to confirm.)
4. **Part N without the amp sound's name**: a player sees knobs but not which amp. Acceptable for the band until N1, or must N1 come first?
5. **The routes** ("Yash's gear › Neural Amp Modeler › Amp › Add amp sounds..."): readable on a phone, or too long?
6. **"5 is flat on Bass, Middle, Treble and Presence."** as a permanent grey line: helpful, or noise?
7. **Sentence-case knob labels** here against the capitals on the other hand-built phone screens: does the difference matter to anyone?
8. **The presets sheet staying open after a tap**: clear that the preset is already loaded, or does the player look for an OK?

### P9a. The beginner-advocate's review (2026-12-14), and what changed

Read as source; the frames were not rendered for the review. Answers: 1 keep folded but always show tuning in words (done, P3.2); 2 keep the footswitch row, take the light off the cards (done); 3 name the row by what is inside (done, owner to confirm); 4 fine for the band, N1 must come before public users, the missing sound being the worst unclear state (agreed, P2); 5 routes too long, see below; 6 "flat" reads as out of tune (changed); 7 sentence case: no player will notice; 8 say the preset is already loaded (changed, Done lit).

Must fix, both done: a pedal at the computer's limit showed a green "on" footswitch (now **not playing**, light dark); the Doubler's knob was labelled "Doubler" in the mockup (now **Spread**, with Doubler as its column's title and switch).

Should fix, done: Doubler (not heard) in the summary; what shows during a take; one orange thing per problem in frame J; the channel meter the phone already has (P3.2a), and N4 moved up.

**Not done, for others to decide:**
- **Routes** (advocate 5): "On the computer: open Yash's gear, then Pedals, then Edit pedals.", without "Neural Amp Modeler". The page's pedal routes are built and tested in the "›" form (`pedalRoute`, `Tests/phone_pedals.py`); changing them is a page-wide wording change for mobile-app and the owner, best done for every route at once, not for this screen alone.
- **"Hears through" in the Doubler's line** (advocate): a Mac word; the phone's own control is "Plays from" today and **My mix › ... › Headphone output** in stage 5 (`04` 2.4). Built text (`doublerNote`); to change with stage 5, and better as a link that opens it. "One output" could read "your headphones get the same sound in both ears".
- **Gate words** ("−70 dB · light / medium / strong", advocate): the thresholds are the plugin-host's and the Mac's strip would need the same words; for the owner.
- **"Window"** renamed **See on computer** (advocate, nice to have): it is on every plugin screen, so a page-wide change.
- **"edited"** explained on a tap ("Your changes are kept until you load another.", nice to have): the same for every plugin's preset bar.

**For the owner:**
1. Build N1 before this screen goes to public users (recommended), or ship Part N first?
2. How soon choosing the amp sound and cab from the phone (N3) is wanted. It is what makes the phone a full tone remote for players without plugins.
3. Saving presets from the phone (N5): wanted, or is the computer enough?
4. The name of the folded row: **Tuning, Gate, Doubler and levels** (the advocate's) or **Before and after the amp** (`04` 2.3's open proposal).
5. The page-wide wording changes the advocate asks for (routes, Window, Hears through on the phone): now, or with stage 5?

## P10. What was checked and what was not

- Reviewed by the beginner-advocate (P9a); its findings applied as listed there.
- Read: `CLAUDE.md`, `docs/product-direction.md`, `Design/02-direction.md`, `04` part 2, `07` (A1 to A13, A17.1, A17.2, A17.6, A17.10), `docs/protocol.md` sections 4 to 9, the glossary, `docs/competitive-research.md` B.1, `docs/phone-plugin-controls-plan.md` section 1; in the code, the amp's parameters (`Source/Amp.cpp` about line 1890), its test commands and accessors (`Source/Amp.h`), `presets::listFor` for this amp (`Source/Presets.cpp`), what `Remote.cpp` sends (no amp sound or cab name; the test-only `ampSound` / `cabSound`), and `Assets/remote.html` (`arrange`, `showPlugin`, `knob`, `stepper`, `tiles`, `stomp`, `drawToneKing`, `pedalState`, `doublerNote`); the paints in `Assets/amp/page.json`.
- **Not checked:** nothing was run; no test copy was started; the mockup was opened only as a file and its frames are drawn by hand, not from a real `/params`. The P4 sizes are arithmetic, not measured on a phone; 320 px (iPhone SE first generation) was not drawn. The paints in the mockup are page.json's, not seen under the stage-artist's light. Not reviewed by mobile-app or companion-sync; the beginner-advocate has not seen the revised version.
