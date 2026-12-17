# Stage tab: design spec

> **Superseded (2026-12-17).** The Stage is now the player tabs: read `Design/10-player-tabs.md`. The rooms, their pictures, Gear's equipment room, the amp looks and Stands at described here were removed (`docs/stage-tabs-plan.md` steps c1 and c2). Kept as a record.

Mockups: `Design/mockups/rig-screen.html` (revision S: the still room and a player's real plugin; built by `Design/mockups/src/build_rig_screen.py`), `Design/mockups/stage-views.html` (revision R, stopped: the live room, a player's place, the pedal close-up, the move, the safe area; built by `Design/mockups/src/build_stage_views.py`) and `Design/mockups/stage.html` (revision P, the 14-place room; built by `Design/mockups/src/build_stage.py`). Revision P's frames: a, a four-piece at 1440 with a free place offered; b, eight players at 1240; c, twelve players with two not in the room and Stands at open; d, dragging; e, the empty band; f, details. The stage 3b screens (lanes, leaders) are in git history (commit 69df6a3 and later). Rules this follows: `Design/02-direction.md`, above all **one home per setting** (section 2 there). Words are the glossary's: player, instrument, channel, scene, setlist, song, take, live / standby, Player settings, place, Stands at, not in the room, Live room.

**Read revision V first for the amp in the rooms, the pedals and the plugin list** (2026-12-14, proposed: amp looks for any plugin, `docs/amp-looks-plan.md` Phase 1; mockup `Design/mockups/amp-looks.html`; V22, 2026-12-15: the loose pedals on the floor pointed at and clicked as one). **Then revision U** (2026-12-11: the owner's changes after trying the test copy; where they and T or S disagree, U wins), then revision T (2026-12-10, proposed: the equipment room, where a player's gear is chosen; mockup `Design/mockups/equipment-room.html`), then revision S, which it builds on.

**Revision S** (2026-12-10: the room is a still picture, and a player's real plugin slides in over it; mockup `Design/mockups/rig-screen.html`). It replaces revision R and the views of revision Q; S11 says what still holds. Before it: **revision R** (2026-12-10: the live 3D room, the entire rig in a player's view, and turning a pedal's real knobs), then revision Q (2026-12-09: a small room, the live room and a view for each player). Where R and Q disagree, R wins (R15). Where Q and revision P disagree, Q wins; Q15 and Q16 say what P loses and keeps. Revision P was approved by the owner on 2026-12-08 (P15); where it and an older section disagree, P wins over the older section.

---

## Revision V (2026-12-14): amp looks for any plugin, and the plugin list for friends

**Proposed by the ux-designer on 2026-12-14, step 1a and the design half of step 1f of `docs/amp-looks-plan.md` (Phase 1, approved by the owner the same day: "Yes, build Phase 1"). Second version the same day, after the beginner-advocate's review (V21 lists what changed). The owner's answers to V19 are pending; nothing built.** Mockup: `Design/mockups/amp-looks.html` (frames A to J). The phone's half is `Design/04-mixer-and-phone.md` 2.6. Where V and U or T disagree about the amp row, the pedals or the plugin list, V wins; everything else in U and T stands.

Words used here as in the plan: the **rig** is what `looks::rigFor` answers for one instrument (the amp items, the board, whether the board is a picture only, what "not chosen" follows). A **part** is the head, the cab or the pedals. A **look-alike** is one of the pictures made to resemble Archetype Nolly, Tone King Imperial or Darkglass Ultimate; they are unchanged in Phase 1.

### V1. What it is for

A friend plays through a plugin Live Room has no picture of. Today the rooms give them the plain amp, no pedals, and nothing to change. After V every guitar or bass with any plugin stands in the rooms with one of our own heads and cabs and a board of our own pedals, and the player picks which, on the Mac and on their phone. It is a picture: nothing they pick here changes the sound, and the words say so wherever a choice is made.

Only what the engine of plan step 1b backs is drawn: `Engine::setAmpLook (head, cab, board)`, `Engine::setAmpShown`, the three words `ampHead`, `ampCab`, `ampBoard`, and `Rig`. Tone King's colours are today's menu, unchanged. Nothing else is set from here.

### V2. Where

In Gear's sidebar, inside the chosen instrument's row, under **How it looks (picture only)** and under the instrument's own pictures (T5). It takes the place of the row **Amp shown** / **Amp colour**. The row is called **Amp picture**, the same words as its undo item ("Undo amp picture of Electric").

| Instrument | What the row shows |
|---|---|
| A guitar, bass or acoustic with a plugin (any plugin, loading or failed included) | **Amp picture** and the picker (V3, V4) |
| A guitar, bass or acoustic on **Direct** | **Amp picture: none (no amp in this sound)**, plain grey text, not a control. Help: "This sound has no amp, so no amp stands at this place." |
| Keys, drums, a microphone, an audio source | Nothing, as today |

An acoustic has no pictures of its own (it is one instrument, not a picture of an electric), so for an acoustic the heading stands over the amp row alone.

### V3. Folded: one row

The picker is folded by default into one row, where today's Amp shown row is:

```
Amp picture
[ ▣  Dark · 4 x 12 · 3 pedals                       Change ]
```

- **Why folded.** The open picker is about 170 points tall (V4). U2 moved Input and Headphones above Sound so that the smallest window shows both for a player with three instruments; an always-open picker in the chosen row would push them below the fold again. Folded, it is the caption (18) and one field (26) at the full width of the row: 14 points more than today's Amp shown row.
- **Why the caption stands above the field**, not at its left as Input's does: with a 76 point label, the thumbnail and **Change**, about 110 points are left for the words, and every summary was cut in the mockup ("Dark · 4 x 12 · 2 pedals" needs 134, "Matches the plugin (Tone King)" 179, measured in the browser at 12 point Inter). At full width there are about 200.
- The field holds the stack's cut-out at 40 x 30 (the sidebar's own `nam_<head>_<cab>` cut-out, or the look-alike's), then what the room draws, in words, then the word **Change** at its right end (`text-1`, underlined as a link), so that it is plainly something to click and not a read-out. A click anywhere on the field opens the picker beneath it; open, the word reads **Done**, and a click folds it.
- **What the field says** (always what is drawn, never what is stored):

| The rig | Field |
|---|---|
| A generic amp with a board | **Dark · 4 x 12 · 3 pedals** (**1 pedal**; the built-in amp: as many as its board has) |
| A generic amp without a board | **Dark · 4 x 12 · no pedals** |
| A look-alike, followed | **Matches the plugin (Nolly)**, **(Tone King)**, **(Darkglass)** |
| No amp | **No amp** (no picture) |

- **It stays open** while the same instrument is chosen, so that several looks can be tried, as the plugin list stays open (T5). It folds on **Done**, when another instrument is chosen, or when Gear is left. Nothing is remembered from one visit to the next.
- Escape keeps U8's meaning (one level back). It does not fold the picker.

### V4. Open: the picker

320 wide sidebar, about 296 points inside the row. Two columns: 72 on the left, the rest on the right.

```
How it looks (picture only)
[ guitar ][ guitar ][ guitar ]                       ← the instrument's own pictures, unchanged (T5)
Amp picture
[ ▣  Dark · 4 x 12 · 3 pedals                         Done ]
Picture only: the sound is the same.
┌────────┐  Head  [ Plain ][ Bright ][ Dark ][ Bass ]
│ stack  │  Cab   [ 1 x 12 ][ 2 x 12 ][ 4 x 12 ][ 4 x 10 ]
└────────┘        [ Matches the amp sound              ]   ← only where something is followed (V6)
[Hide amp]        Amp colour [ Cream combo ▾ ]              ← Tone King only, while it follows (V6)
Pedals      [ None ][ 1 ][ 2 ][ 3 ][ 4 ]                   ← or [ Shown ][ None ] (V7)
            Just a picture. Your pedals are inside AmpliTube 5.
Only the picture changed. The sound is the same.            ← after a change, as today
```

- **The first line** inside the open picker, grey (`text-3`), always: "Picture only: the sound is the same."
- **The stack** is the same cut-out as the folded row's, at 64 x 48, on the sidebar's `bg-3` ground. It changes the moment a part is clicked, and the room's amp fades to the new one with T4's outline at the same time, so the player sees both.
- **Head** and **Cab**: four buttons each, `.lr-btngroup` of `.lr-btn` at 22 points, words from `amp::lookWords`: Plain, Bright, Dark, Bass; 1 x 12, 2 x 12, 4 x 12, 4 x 10. Words, not 16 small pictures: a grid of sixteen stacks at this width is 74 points a tile and four rows (about 240 points) for pictures that differ mostly in the cab's speakers; the one stack beside the words shows the result at once. The labels **Head** and **Cab** are 34 points, `text-2`.
- **Hide amp** is a toggle under the stack: unlit while an amp is shown, lit (`--lr-lit`) while there is none. Under the picture because it is the picture's own switch: lit, the stack well is empty and reads "No amp in the room" in `text-3`.
- **Pedals**: V7.
- At the smallest window the open picker scrolls with the sidebar, as everything in it does.

### V5. Lit is what the room draws

One rule, the same on the Mac and the phone: **a lit button is what the room draws now**, whether the player chose it or it follows. There is no third state.

- **Matches the amp sound** / **Matches the plugin** (V6), lit or not, is the only sign that the picture keeps following. With it lit, on the built-in amp playing a Dark sound through a 4 x 12 cab, **Dark** and **4 x 12** are lit too.
- **Choosing another head or cab turns Matches off.** The click stores the part clicked *and* the other part as it is drawn now (`setAmpLook (h, the cab drawn now, board)`), so nothing keeps following silently once Matches is off. The stored values keep the plan's meaning ("" = not chosen, a word = chosen); only the picker writes both.
- A click on a part that is already lit does nothing (as a radio button), so it never turns Matches off without changing the picture.
- On any other plugin, with nothing chosen, **Plain** and **2 x 12** (a bass: **Bass** and **4 x 10**) are lit, and **3** among the pedals.
- **While a look-alike is shown** no head or cab is drawn, so none is lit, and the right column says what is drawn instead, in grey above the Head row: "Now: Tone King Imperial's own amp, Cream combo. Choose a head or cab to use one of ours." (Nolly, Darkglass: "Now: Archetype Nolly's own amp." ...)

### V6. The following choice

One toggle, under the Cab row, worded by `Rig::follows`:

| Plays through | Toggle | While it is lit |
|---|---|---|
| Neural Amp Modeler | **Matches the amp sound** | Head and cab follow the amp sound and the cab the player has loaded (the looks the band gave them on the Amp page) |
| Tone King, Nolly or Darkglass | **Matches the plugin** | The look-alike stands. For Tone King, **Amp colour** with today's menu (Turquoise combo, Red combo, Brown combo, Cream combo) stands under it, unchanged |
| Any other plugin | **Not shown** | |

- **Lit** when head and cab are both not chosen. A click on it when it is unlit empties both (`setAmpLook ("", "", board)`); lit, a click does nothing.
- **Why none for any other plugin.** There is nothing to match; a lit "Matches the plugin" over a plain amp would claim the plugin chose it. The toggle appears by itself if the player later changes to the built-in amp or one of the three, which is exactly when going back to following means something (a choice is kept when the plugin changes, plan section 4).
- Choosing a head or a cab over a look-alike replaces the look-alike with a generic stack and its board with the picture-only board (plan section 6's table); **Matches the plugin** brings both back.

### V7. The pedals' row

What the row offers depends on which board the room draws (`Rig`, plan section 6), not only on the plugin:

| The room draws | Buttons | Grey line under them |
|---|---|---|
| **A picture-only board** (any other plugin; or a generic amp picked over a look-alike) | **None 1 2 3 4**; with nothing chosen, **3** lit | "Just a picture. Your pedals are inside *AmpliTube 5*." |
| **The built-in amp's board** | **Shown · None** | "The *2* pedals on *Yash*'s board, as on the **Pedals page**." The link opens the amp on its Pedals page (`Engine::showPluginPage`). With an empty board: "*Yash*'s board is empty, so no pedals stand here. Add them on the **Pedals page**." |
| **A look-alike's board** | **Shown · None** | None |
| **No amp** | The row stays, grey (V8) | |

- **None** writes `"none"`; **1** to **4** write the number; **Shown** writes `""`. On the built-in amp a number chosen earlier for another plugin is kept, unused, and **Shown** only clears a `"none"` (plan section 4).
- **Why the built-in amp has no number.** Its board is the player's real one; the room shows what is on the Pedals page and nothing else. The line says so and links there, which is where pedals are changed.
- **The two lines are the whole difference** between a board that is real and one that is a picture (the same pictures are used for both: the owner, 2026-12-14). They are always on screen while the picker is open, never only in a help line.

### V8. Hide amp

- **Hide amp** lit: `setAmpShown (false)`. The stack well is empty and reads "No amp in the room"; Head, Cab, the following toggle and Pedals stay on screen, grey, showing what was drawn, so that turning it off again brings back exactly that. A click on a grey part says in the help line "The amp is hidden. Click Hide amp to show it again."
- In both rooms the amp, its board and its leads go together (the standing rule). The folded row reads **No amp**.

### V9. What each click sets

Every click calls one setter with the whole value.

| Click | Call |
|---|---|
| A head *h* (not lit) | `setAmpLook (h, the cab drawn now, ampBoard)` |
| A cab *c* (not lit) | `setAmpLook (the head drawn now, c, ampBoard)` |
| Matches the amp sound / Matches the plugin | `setAmpLook ("", "", ampBoard)` |
| None / 1 / 2 / 3 / 4 (picture-only board) | `setAmpLook (ampHead, ampCab, "none" / "1" ... "4")` |
| Shown / None (built-in or look-alike board) | `setAmpLook (ampHead, ampCab, "" / "none")` |
| Hide amp | `setAmpShown (! shown)` |
| Amp colour (Tone King) | Today's menu and its call, unchanged |
| **Pedals page** (link) | `Engine::showPluginPage (Pedals)` and the plugin opens beside the sidebar, as a click on the board does today |

"The cab drawn now" over a look-alike is the default of plan section 5 step 5 (2 x 12; a bass 4 x 10), as `Rig` gives it.

### V10. States

| State | The picker |
|---|---|
| **Recording or counting in** | Grey, folded or open (T8 already lists How it looks). The sidebar's first line says why; a click on a grey part: "Not while recording: press Stop first." The **Pedals page** link stays usable (it opens a page; it changes nothing) |
| **Standby instrument** | Usable. Its rig is drawn faded in the equipment room and not at all in the live room (U6), so the outline after a change shows in the equipment room only |
| **Plugin loading or failed** | Usable; the amp stays in the picture (T8) |
| **Direct** | V2: "Amp picture: none (no amp in this sound)", no picker |
| **Changed on a phone, or by undo** | The field, the stack and the lit parts follow on the next refresh, with T4's outline on the amp in the room |
| **After a change** | "Only the picture changed. The sound is the same." under the picker, as today, gone at the next plugin, preset or amp change (glossary) |
| **Undo** | Cmd Z takes back one change: one step in the Stage's list beside a picture step. Edit menu: **Undo amp picture of Electric** |
| **A scene is recalled** | The picture stays (plan section 4). On the built-in amp following its sound, a scene that changes the amp sound changes the picture, because the sound's own look follows the sound |
| **The room's pictures are missing** | The sidebar does not depend on them. The stack well shows the head and cab in words only |

**For the release notes (the take rule is kept):** "A phone can no longer hide or show an amp during a take, as on the Mac. Press Stop first." Today the phone's `amp` works during a take; after Phase 1 it is refused like every other How it looks change.

### V11. The board and the amp in the rooms

**A picture-only board is never a control** (plan section 6).

| Where | Pointing at it | A click on it |
|---|---|---|
| **The equipment room, the picture-only board** | No outline of its own. The **amp** of the same rig takes the 1 point outline (where seen, U1), because a click here does what a click on the amp does. Help line: **Yash's pedals (just a picture).** "Your real pedals are inside AmpliTube 5. · Click: open AmpliTube 5" | What a click on the amp does: the plugin opens as it shows, never asked for a pedals page |
| **The equipment room, the amp** (every amp) | Its outline, as today. Help line: **Yash's amp.** "Click: open AmpliTube 5 · Change its picture: Amp picture, on the right" | The plugin, as today |
| **The live room, the picture-only board** | As any of the player's gear (the whole player is pointed at). Help line: **Yash's pedals (just a picture).** "Stands at Front left. · Click: their gear · Double-click: their sound · Drag: move to another place" | Selects the player, as any of their gear |

- **Why the amp lights.** A click with no visible target is a surprise; a board that lights itself says "I am something you can work". Lighting the amp shows what the click will open, and the board stays plainly a picture.
- **The built-in amp's board and a look-alike's** keep today's behaviour: their own outline, a click opens the plugin on its pedals page. Help line for the built-in board: **Yash's pedals.** "The pedals on their board. · Click: open the Pedals page".
- Never lit, any of them (the standing rule).
- **Until the boards are rendered** (`nam_board_1` to `_4`, plan step 1d) no board stands with a generic amp; the code may land first, but friends get no build until they are in (the plan's gate). The mockup draws the board as a dashed outline marked "to come", never as a stand-in picture.

### V12. Every new word

| Where | Words |
|---|---|
| Folded row | **Amp picture** · *Dark · 4 x 12 · 3 pedals* · *no pedals* · *1 pedal* · **Matches the plugin (Nolly)** · **No amp** · **Change** / **Done** · Direct: **Amp picture: none (no amp in this sound)** |
| Picker | "Picture only: the sound is the same." · **Head** · **Cab** · **Plain**, **Bright**, **Dark**, **Bass** · **1 x 12**, **2 x 12**, **4 x 12**, **4 x 10** · **Matches the amp sound** · **Matches the plugin** · **Amp colour** · **Hide amp** · "No amp in the room" · **Pedals** · **None**, **1**, **2**, **3**, **4** · **Shown** · "Now: Tone King Imperial's own amp, Cream combo. Choose a head or cab to use one of ours." |
| Pedals' lines | "Just a picture. Your pedals are inside *plugin*." · "The *n* pedals on *Yash*'s board, as on the **Pedals page**." · "*Yash*'s board is empty, so no pedals stand here. Add them on the **Pedals page**." |
| Help, folded row | **Amp picture.** "Which amp and pedals stand in the room for Yash's electric. Picture only: the sound is the same. · Click: change" |
| Help, a head or cab | **Dark.** "Picture only: the sound is the same. · Click: choose it" · while Matches is lit: "· Click: choose it. Matches the amp sound turns off." |
| Help, following toggle | **Matches the amp sound.** "The head and cab follow the amp sound and the cab Yash has loaded. · Click: follow again" · **Matches the plugin.** "The amp looks like the one in Tone King Imperial MKII X. · Click: follow again" |
| Help, pedals | **3 pedals.** "Just a picture. Your pedals are inside AmpliTube 5. · Click: show 3" · **Shown.** "The pedals on Yash's board, as on the Pedals page." |
| Help, Hide amp | **Hide amp.** "No amp or pedals stand in the room for Yash's electric. The sound is the same. · Click: hide" / lit: "· Click: show the amp" |
| Grey part while hidden | "The amp is hidden. Click Hide amp to show it again." |
| VoiceOver | The group: "How it looks, picture only. Amp picture." Each button: "Head, Dark, shown" · "Head, Plain" · "Matches the amp sound, on" · "Pedals, 3, shown. Just a picture." · "Hide amp, off". The field: "Amp picture, Dark, 4 by 12, 3 pedals. Change" |

The words "impulse response" are not used anywhere in the picker or its help: it is a picture of a cab, and the sound's files are the Amp page's business.

### V13. Keys

The folded row is one control: Space or Return opens and folds it. Open, Tab moves through Head, Cab, the toggle, Amp colour, Pedals and Hide amp in that order; Left and Right move within a row; Space chooses. Nothing new in the menu bar: these are values, and their one home is here (02 section 2).

### V14. An acoustic's start

**A newly added acoustic starts on No amp** (`Member::amp = noAmp` when it is made: Add player's Acoustic, **+ Add instrument**'s Acoustic, and the phone's add list). An acoustic saved before keeps what it has; nothing else changes the rule of plan section 3. (The beginner-advocate agrees, 2026-12-14.)

- **Why.** Our generic amps are electric stacks with a pedalboard. Behind an acoustic, which is usually played through a reverb, an EQ or an acoustic preamp, a 4 x 12 stack is the surprising picture; an acoustic plays into a microphone or a small combo, which we do not have. A new acoustic is also added without a plugin (T7: it is not asked), so the start only matters when a plugin comes later.
- One click on **Hide amp** (lit) in Amp picture shows an amp, as for any guitar. Nothing is asked when the plugin is chosen.
- The plan's trade-off (section 3) is unchanged for electrics and basses: they show an amp with any plugin, and a guitar through a reverb alone is corrected with one click.

### V15. The Amp page: its heading and one line

The Amp page's own look (Neural Amp Modeler: the look a *sound* has for the whole band) keeps working as it does, with three changes of words, for the builder (step 1c; `Source/AmpPage.cpp` is not edited by this design):

- **Its heading and submenu become "How this sound looks (picture only)"**, so that it is never read as Gear's How it looks: the submenu in the sound list (near line 2683), the caption in Add amp sounds (near line 2843).
- **The look buttons' help** (near line 2770): "How this sound looks here and in the room. A player's own amp picture in Gear comes first. It changes no sound." (It was "How this sound looks on the page and in the room. It changes no sound.")
- **A visible grey line by the look buttons when the selected player has their own choice in Gear** (`ampHead` or `ampCab` not empty): "*Yash*'s amp picture is chosen in Gear, so the room shows that." Nothing is drawn when they follow the sound.

### V16. The plugin list for a band without the owner's plugins (step 1f)

Today (T5) the list shows **Made for electric** (for a guitar: Neural Amp Modeler, Archetype Nolly, Tone King Imperial) and lists everything else only when **Show every amp and effect plugin** is ticked at the list's foot (`Engine::anyPlugin`, off unless the band switched it on). A friend with none of the owner's plugins sees one row and a tick to find.

**The design:**

1. **The tick goes; a heading takes its place, directly under Made for.** **More amps and effects on this Mac (37)**, with a chevron, is the second section's heading, right under the last made-for row, not at the foot. A click opens or folds it. Its open state is the same value as the tick was (`Engine::setAnyPlugin`), for every guitar, bass and voice of the band, as before; the help line says so: **More amps and effects on this Mac.** "Not made for electric, but they work the same, and stand in the room with an amp picture you choose. Shown for every guitar, bass and voice. · Click: show / hide".
2. **Open, with no fold, when nothing but the built-in amp is made for the instrument.** That is a friend's Mac. The heading then has no chevron, the list is simply Neural Amp Modeler and then their plugins. A friend sees AmpliTube in the first screen of the list without being told anything. On the owner's Mac (Nolly and Tone King made for electric) the fold keeps the band's choice, so the owner's list looks as today.
3. **The search finds every plugin, folded or not.** Typing "ampli" with the section folded lists AmpliTube 5 under its heading, opened for the search; clearing the search folds it back.
4. Order inside the section by name, with the maker on the second line and the plain rack unit for a picture (T5, unchanged); **Direct** last, as today. Plugins with a saved state say "settings kept", as today.
5. **Drums and keys are unchanged** (Superior Drummer only); "any instrument plugin" is on the plan's later list. Audio Units on a player's instrument stay out (plan section 17).
6. Nothing found: "No plugin by that name." No other plugins on this Mac: no heading, and under the made-for rows "No other amp or effect plugins on this Mac. Install one, then press **Look for new plugins**." (T5's wording, kept).
7. **The phone** uses the same heading as an `optgroup`, **More amps and effects on this Mac**, and drops today's "(other)" after the names (04 2.6).

**What the engine must back (plugin-host):** one rule written once, used by the Mac's list and the phone's `band.plugins`: *the other plugins are offered when `anyPlugin` is on, or when nothing but the built-in amp is made for that kind of instrument*. `pluginChoices` hands the others to the Mac's list always (so that the search finds them folded), with the made-for count; the phone's list carries them by the same rule, marked so the page can group them. No new stored value.

**Rejected:** guessing which plugins are amps from their VST3 categories (the makers' words are unreliable, plan section 3); turning `anyPlugin` on by default for every new band (the owner's band would see the whole Mac in every list); a question "Is this an amp?" when a plugin is chosen (plan section 3).

### V17. What others must provide

| Who | What |
|---|---|
| **plugin-host** (1b) | As the plan: `setAmpLook`, `setAmpShown`, the fields, the undo step named "amp picture of *instrument*". Also: a new acoustic starts on `noAmp` (V14), in every place an acoustic is made; the rule of V16 for `pluginChoices` and the phone's list |
| **ux-designer** (1c) | The picker in `GearSidebar` (the folded row with **Change**, the open block, V5's rule), the board's and the amp's pointing and click in `GearRoom` (V11), the Sound card's picture from the rig, V15's words and grey line in `AmpPage.cpp` (lines near 2683, 2770, 2843), V16's list |
| **stage-artist** (1d) | Nothing beyond the plan's 1d. V uses the 16 stack cut-outs that exist (`Assets/stage/equipment/cutouts/nam_<head>_<cab>.png`) for both the folded row and the open stack; **no** head-only or cab-only cut-outs are asked for. The boards `nam_board_1` to `_4` as the plan says |
| **companion-sync, mobile-app** (1e) | `Design/04-mixer-and-phone.md` 2.6 |
| **qa-tester** (1g) | Beside the plan's list: the folded row's words for each row of V3's table; lit parts equal to what the room draws on each kind of plugin; a head chosen while following turns Matches off and stores both head and cab; the pedals' row and its line for each kind of board; the picture-only board lights the amp and opens the plugin, never a pedals page; Input and Headphones still in view at the smallest window for a player with three instruments, picker folded; a new acoustic on No amp; the plugin list open on a copy with none of the three, folded on the owner's settings, the search finding a folded plugin; the Amp page's grey line when a player has chosen in Gear |
| **architect** (1i) | `docs/stage-photoreal-plan.md` 10.4's "an unknown plugin gets no board" replaced by V11 |
| **Whoever writes the release notes** | V10's line about the phone and takes |

### V18. For the beginner-advocate

Reviewed 2026-12-14; their points are in V21. Still to look at in the built picker (step 1h): whether **Change** is found folded, whether the grey "Now: ... own amp" line over unlit buttons reads clearly, and whether "Just a picture" stops people clicking a pedal.

### V19. Open for the owner

1. **An acoustic starts on No amp** (V14). Or follows the rule as an electric does. (The advocate agrees with No amp.)
2. **Folded by default** (V3), so the smallest window still shows Input and Headphones. Or always open, with Input and Headphones lower. (The advocate agrees with folded, given the visible **Change**.)
3. **The plugin list** (V16): the more amps and effects listed open on a Mac with none of the three, and a fold right under Made for on yours, in place of the tick at the foot. (The advocate agrees, with the heading's new words.)
4. **The heads' names.** Plain, Bright, Dark and Bass are the Amp page's existing words (`amp::lookWords`). The advocate asked whether Bright and Dark should be named for their finish (what a player sees, for example the colour of the front) rather than a sound word, which a beginner may take as a promise about the tone. Renaming changes the Amp page's looks too. The owner's call; nothing is changed until then.

### V20. What was not checked

- Nothing was built or run; no test copy was started. The widths in V4 are estimated from 12 point Inter, not measured in the app.
- The sixteen stack cut-outs were looked at closely for one stack only (`nam_dark_4x12`); they are another session's uncommitted files. The Amp page's own head and cab pictures (`Assets/amp/head_*_88x60.jpg`, `cab_*`) were looked at and not used: they are lit on the Amp page's warm floor and would not match the room's cut-outs.
- That `GearRoom` can outline the amp while the pointer is over the board (V11) was not tried; the plan says the board's click can be passed to the amp, also untried.
- Whether the live room today says anything of its own for a board under the pointer was read only in `StageRoom.cpp`'s help (it gives the instrument's line).
- Today's `GearRoom::pieces` (the room without pictures) shows no amp for an acoustic through an unknown plugin (`m->amp != noAmp && (amp.isNotEmpty() || ! m->isAcoustic())`); the plan's section 3 says it shows the plain amp. V14 makes the difference matter only for acoustics saved before.
- Where on the Amp page the "chosen in Gear" line fits beside the look buttons was not measured.

### V21. What the beginner-advocate's review changed (2026-12-14)

1. The row is **Amp picture** (was Amp shown), matching its undo item, and the folded field ends in a visible **Change** (was a bare chevron). The amp's help in the equipment room adds "Change its picture: Amp picture, on the right".
2. **Half-lit is gone.** Lit is what the room draws; **Matches** is the only sign of following; choosing another head or cab turns it off (V5). The proposed `.lr-btn.is-implied` is withdrawn.
3. The Amp page's heading and submenu read **How this sound looks (picture only)**, and a grey line says when a player's Gear choice wins (V15).
4. The open picker begins "Picture only: the sound is the same."; no "impulse response" in its help. The heads' names are an open question (V19.4).
5. The board's words: "Just a picture. Your pedals are inside *plugin*." and "*Name*'s pedals (just a picture)." (V7, V11).
6. The plugin list's heading is **More amps and effects on this Mac (n)**, on the phone too, without "(other)" (V16).
7. **Hide amp** (was No amp) as the button; "No amp in the room" in the empty well; the folded row keeps **No amp** (V8).
8. The take rule stays; a release-notes line says the phone can no longer hide the amp during a take (V10).
9. A followed look-alike reads **Matches the plugin (Nolly)** folded; Direct reads **Amp picture: none (no amp in this sound)**; with a look-alike shown, the picker says what is drawn (V5).

### V22. Loose pedals: pointed at and clicked as one (2026-12-15, `docs/room-pedals-plan.md` sections 3 and 8)

**Revision note by the ux-designer, for the beginner-advocate.** With the catalogues' pedals block the built-in amp's board is no longer one picture: each of the player's pedals lies loose on the floor, in the Pedals page's order, in its own paint, with the short leads between them drawn as one picture (the chain). No new control and no new words: V11's table stands, with "the board" now meaning **the pedals of one rig together**.

| Where | Pointing at any one of the pedals | A click on any one of them |
|---|---|---|
| **The equipment room, the built-in amp's pedals** | Every pedal of that rig takes its own 1 point outline, all lit together (each from its own shape, where seen, U1). The leads between them take none. Help line as V11's board: **Yash's pedals.** "The pedals on their board. · Click: open the Pedals page" | The plugin on its Pedals page, as a click on the board today |
| **The equipment room, picture-only pedals** (any other plugin) | No outline of their own: the amp lights, as V11 | What a click on the amp does, as V11 |
| **The live room** | As any of the player's gear: the whole player is outlined (each pedal its own outline, the leads none). Help line as V11's board, **Yash's pedals (just a picture).** for the picture-only ones | Selects the player, as any of their gear |

- **Why all of them light.** The pedals are one thing to the player (their board, as on the Pedals page) and a click on any of them does the same. One pedal lit alone would say "this pedal", and the click would not open that pedal but the page with all of them.
- **Why the leads take no outline.** They are nothing to point at (as the instrument's and amp's leads already are), and a lit line between the pedals would read as a control.
- On standby, in the equipment room, the pedals and their leads are drawn faded with their instrument, as the board was. Never lit, any of them (the standing rule).
- In code: `stage::Piece::group` (the board's spot, the same for the chain and every pedal) is what the rooms ask instead of a spot ending in `.board`; `GearRoom::ringed` gives every spot of the group.

---

## Revision U (2026-12-11): the owner's changes after trying the test copy

The owner's decisions, relayed by the coordinator on 2026-12-11. Where they conflict with revision T or S, these win.

**U1. Outlines only where the piece is seen.** A piece's outline (pointed at, changed, chosen) is drawn only where the piece itself is visible. Wherever something nearer the camera overlaps it, the outline is taken away, using that nearer piece's own shape. This holds in both rooms. (`stage::Art`, step 3: the outline's key names the nearer pieces it was cut by.)

**U2. A drag only moves.** Dragging a player in the live room moves them and never opens Gear. Only a click without movement opens Gear. Undo still undoes a move.

**U3. "Live room", not "Whole room".** The back button and every help text say "Live room". The equipment room is a different room, not part of this one.

**U4. The equipment room: every instrument in a place of its own.** Clicking a piece no longer moves it to the middle.
- The room has three places, eq1 (left), eq2 (centre) and eq3 (right).
- The player's first instrument stands in the centre, the second on the right, the third on the left. The microphone takes the next free place. A kit always stands at the back (eq.kit), with the others in front. **A kit takes the centre** (the coordinator, 2026-12-12): a player with a kit has nothing at eq2, in front of the bass drum, so a drummer's microphone stands on the left (eq1), and anything else of theirs fills eq1, then eq3. A guitarist's places are unchanged.
- Each instrument has its own amp, board and leads.
- What is live is drawn at full strength. What is on standby is drawn faded, with its amp, board and leads. The instrument chosen in Gear is outlined, where it is seen.
- Clicking a standby instrument makes it live and chooses it; this is refused during a take. Clicking a live one only chooses it. Its rows in the sidebar work the same way.
- A fourth instrument (or a microphone, when three instruments fill the places) is not drawn. The room says so in one line at its foot: "Not shown in the equipment room: Acoustic. Choose it on the right." It can still be chosen in the sidebar.

**U5. One rule for which instrument is live.** `Engine::chooseLive` holds the rule, written once. Gear's rows, the room's pieces, the live room's card rows and the phone's `live` command all call it.
- Choosing an instrument makes it the player's live one, and the player's others go to standby.
- A microphone is always live: choosing it changes nothing.
- During a take the choice is refused with "Not while recording: press Stop first."
- Standby only mutes, so nobody's mix levels change.

**U6. The live room shows everything a player has live.** At their place a player shows their live instrument with its amp, board and leads, and their microphone beside it. A standby instrument is not drawn there; Gear says so: "Not shown in the live room: it is on standby. Only what is live is shown there."
- Every floor place has a microphone, a stand with its amp and board, and a keyboard spot. The stage-artist checked every microphone with every stand and with every keyboard: nothing collides.
- The drum riser has a kit and a microphone, so a singing drummer shows both.
- What cannot be drawn: a drummer's live guitar, bass or keyboard on the riser ("the drum riser shows only a kit and a microphone"), and a keyboard and a guitar together at one floor place.

**U7. The plugin beside the sidebar.** When a plugin opens from Gear, the player's sidebar stays on screen beside it, on the right.

**U8. Escape and the back button step back one level.** From a plugin to Gear, then from Gear to the live room. The back button names where it goes:
- "‹ Yash's gear" while a plugin opened from Gear is shown;
- "‹ Live room" in Gear, or when the plugin was opened straight from the live room (a double-click);
- "‹ Studio" when the player was opened from the Studio.

**U9. The top bar is slimmer.** The Gear / Sound switch, the instrument tabs and the plugin and Preset menus are gone from it. What is left: the back button, the player's name, Own window (while a plugin shows), their mix and their Main mix level. Instruments are chosen in the room or the sidebar. The plugin and its preset are chosen in the sidebar beside the plugin.

**U10. No "Stands at" in the sidebar.** Dragging a player in the live room is the way to move them, and undo still undoes a move. The sidebar still says in words why a player is not in the room.

**U11. "Keep a copy for later", not "Save player".** It is a link below Remove: "Keep a copy of Yash for later". Its help: "Puts Yash, with all their gear and sounds, in Add player's list, to add back later. Your changes are kept by themselves: you never need this to keep them." Remove's confirmation says "Keep a copy first to add them back later."

**U12. Direct.** An instrument with an input and no plugin has a name for its sound: **Direct**. It shows where the plugin's name would be: on the Sound card, the player card and the sidebar. Help: "Direct: the instrument as it comes in, with no amp or effects." In the plugin list the "no plugin" row is called Direct, except for drums and keys, which need a plugin to make a sound.

**U13. The pedals open the plugin as now.** Opening the plugin on its pedals page waits for plugin-host's confirmation that a host can do it. Until then, clicking the pedals opens the plugin as it does today.

**Revision U3 (2026-12-11): the gear folds where a plugin does not fit beside it; standby faded in the older room too.** (The coordinator's request, the beginner-advocate's conditions.)
- *Folded.* At 1440 x 900, the owner's MacBook Air, the place beside the sidebar is 1120 wide and Superior Drummer is 1190 and cannot be resized. Beside a plugin like that (one that cannot be resized and is wider than the place beside the sidebar) the sidebar folds to a strip 40 wide at the right, and the plugin has the width. Every plugin that can be resized, every Neural DSP plugin among them, keeps the sidebar beside it, and nothing folds on a larger screen. This is a narrow exception to U's "the sidebar beside the plugin".
- *The strip.* A chevron at the top, then **Yash's gear** written sideways, reading upwards as the Studio's folded effects do; the whole strip is the button, with no bare gear icon. The orange dot stands under the chevron whenever something of the player's needs fixing.
- *Out.* A click on the strip brings the sidebar out over the plugin's right side; the plugin does not move or shrink. While it is out the plugin is shown by its picture, under a shade with a shadow and an edge at the sidebar, so nobody takes it for a cut plugin. The strip again, a click on the plugin, or Escape folds it, so Escape is not the only way (Superior Drummer keeps some keys). The preset stays in the sidebar: a kit change is two clicks here, accepted.
- *Said once.* The first time it folds on a visit, the help line says "Mason's gear is folded at the right so Superior Drummer 3 fits. Click Mason's gear to open it." for 8 seconds; then Superior Drummer's own line about its record button.
- *The way out.* The back button "‹ Mason's gear" is unchanged and always in sight; there is no second close in the header. Nothing is remembered from one visit to the next.
- *Help-line links.* Choose an input, Choose headphones and a plugin to choose already go to Gear with the sidebar beside the equipment room, opened at that field, so a folded strip is never where they lead. Load it again loads it where it stands.
- *The equipment room, standby and chosen.* An instrument on standby is drawn at about 40 % of its brightness, with its amp, board and leads, and the chosen instrument is outlined. This holds in the room as it is rendered now, with the chosen instrument at the centre, as well as in the three places of the new set (build-art/eq2-bright, whose stations eq1 to eq3 the app now reads as places within the one equipment room).

- *Two faults from QA's six players (2026-12-11).* (1) A name tag never stands on empty floor below its player's gear. The front middle places' anchors are set for a singer's microphone, far forward. A guitarist's stand, amp and board there stand further back, so the tag goes up to the bottom of what is drawn there, as at every other place. (2) The amp's hover line is two sentences, as every other: "Guitarist 4's amp." then "For their electric, the live one." ("..., on standby." for one on standby).

**Revision U2 (2026-12-11): the beginner-advocate's review of U, built.**
- *The standby row.* It says "standby" in grey under the name, and an underlined **Make live** stands at the right where "● Live" stands on a live row. A click anywhere on the row does the same. On the live room card, the standby light's help is titled "standby · Make live".
- *A switch is said.* After one, the sidebar says, under the instruments: "Yash now plays the acoustic. The electric is on standby." It is followed by the link **Back to the electric**. The notice stays until the next action in the sidebar, or until another player is shown. Switching is still refused during a take.
- *Close.* While the plugin shows, the Sound card's button reads **Close Tone King Imperial MKII X** ("Close plugin" where the name does not fit) and does what the back button does.
- *Back always goes to the gear while the plugin shows.* The sidebar is always beside the plugin, so the back button reads "‹ Yash's gear" however the plugin was opened (U8 is changed by this). Escape does the same as the back button, one level at a time: from the plugin to the gear, then from the gear to the live room (or to the Studio, when the player was opened from there).
- *The help line follows the back button.* "Click Yash's gear, top left, to go back to the equipment room, or press Escape"; "Click Live room, top left, to go back to the band, or press Escape"; "Click Studio, top left, to go back to the song, or press Escape". While Superior Drummer is shown, the line keeps its own words about its record button.
- *Direct* always has the grey line "As it comes in, no amp or effects" under it: on the Sound card and in the plugin list.
- *"Keep a copy of Yash for later"* stands above "Remove Yash...".
- *The live room's help* with nobody selected: "Click a player: their gear. Double-click: their sound. Drag a player to move them."

---

## Revision T (2026-12-10): the equipment room

**Agreed with the coordinator on 2026-12-10, reviewed by the beginner-advocate the same day (their points are worked in; the mockup is older than them), and being built.** Mockup: `Design/mockups/equipment-room.html`. Its room is a stand-in made of old pictures; nothing of it is to be shown to the owner as the result. Where T and S differ, T wins (T11).

The owner asked for an equipment room "that happens when you click player", "the same room for everyone", where "you can change gear and the sidebar comes up"; then: "the gear in the background shouldn't be clickable, just there to add atmosphere. The sidebar should be used to pic and choose gear". Plugins always open inside Live Room. Decided by the coordinator from that: the player's own gear can be clicked; a double-click goes straight to the plugin; one small button pops a plugin out; Add player happens here; the Stage first, the Studio second.

### T1. Three views, one row

```
Live room   →   Gear (the equipment room)   →   Sound (the plugin)
```

| View | Shows | How one gets there |
|---|---|---|
| **Live room** | S8, unchanged | The app opens here. **‹ Live room**, Escape |
| **Gear** | The equipment room with this player's gear at the front, the sidebar beside it, the thin strip | Click a player: gear, tag or strip card |
| **Sound** | Their plugin, the full width, the thin strip (S2) | Double-click a player · **Sound** on their strip card · their amp, kit, keyboard or microphone in the equipment room · **Open plugin** in the sidebar · **Sound** in the header |

- The Stage's toolbar (scenes, click, tempo, song, Record take) stays above, as in S2. The mockup leaves most of it out.
- The header (32) is the same bar in both views: **‹ Live room**, the player's name, the switch **Gear | Sound**; at the right their mix, **In the Main mix** with its level (S14, the owner's). In both views it has the instruments' tabs with **M** inside the shown one (S3). In Sound it also has the plugin's name, **Preset** (S14) and **Own window**, which reads **Open full size** when the plugin is drawn smaller than it is.
- **Changing player in the strip keeps the view:** Gear stays Gear, Sound stays Sound. A player with no plugin shows Gear, and the next player with one shows Sound again.
- **A double-click does not make the single click wait.** The first click starts the slide to Gear; a second within the system's double-click time, on the same player, goes on to Sound.
- The slides are S2's (a picture slides, never the live plugin; a fade with Reduce Motion).

### T2. Clicks

| I want to | Revision S, as built | T |
|---|---|---|
| Change my sound (open my plugin) | 1 | **1 double-click**, or 1 click on **Sound** on my card |
| Go to another player's plugin, a plugin being open | 1 | **1** |
| Choose another preset, the plugin being open | 2 | **2** |
| Choose another plugin, from the live room | 3 | **3** (player, Change..., the plugin) |
| The same, the plugin being open | 2 | **2** (its name in the header opens Gear with the list open; the plugin) |
| Choose another guitar | not possible | **2** (player, the guitar) |
| Add a player, the rest later | 3 | **2** (Add player, what they play). A saved player: 2 |
| Add a player ready to play | 9 | **9** (the same, then plugin 2, input 2, headphones 2, Done) |

The price: opening a plugin from the room is a double-click instead of a click. That is why the card has a **Sound** button: a double-click alone is something a beginner never finds.

### T3. The room

One still picture, the same for everyone: racks of guitars and basses, amps, cases, microphones, darker than the front. **Scenery only:** no click, no highlight, no other cursor, and it need not match what can be chosen. Pointing at it changes only the help line: "Just scenery. Choose Yash's gear on the right."

**At the front, the player's own gear,** lit best:

| Spot | Holds |
|---|---|
| Centre | The instrument chosen in the sidebar: a guitar or bass with its amp and pedalboard, a kit, a keyboard, or a singer's microphone |
| Right | Up to two other guitars or basses of theirs |
| Left | Their own microphone, when they are not a singer |

Anything more is only in the sidebar's list. The pictures follow the live room's rules: `itemFor`, `ampItemFor`, and the plain amp for a plugin we have no picture of.

**Three rules, the same in both rooms** (from the architect, 2026-12-10; `docs/stage-photoreal-plan.md` 10.4):

1. **Amp, pedalboard and leads are one rig.** The board and the leads show only together, and only with the plugin's own amp and an instrument on the stand. Hiding the amp hides them too. A plugin we have no picture of gets the plain amp and no board.
2. **In the live room a place shows a keyboard or a guitar's rig, never both.** The live instrument decides; with nothing live, the player's first of the two. The one stand shows the live guitar or bass, else the one the amp belongs to, else the first.
3. **An acoustic's amp follows its plugin.** Without a plugin it has none. Played through a plugin with an amp, it shows that rig.

| Action on the player's gear | Result |
|---|---|
| Point at it | The 1 pt outline, as in the live room |
| Click the amp, kit, keyboard or singer's microphone | Their plugin. With none: the sidebar's plugin list (help line: "Click the amp to choose a plugin.") |
| Click the guitar or bass shown in the centre | Nothing. It is chosen already |
| Click another instrument | It comes to the centre and the sidebar shows it. It does not go live |

Nothing is dragged here.

### T4. A change is seen

- **Here:** the new piece fades in over the old (250 ms), and a 2 pt outline goes round it and fades (1.5 s). The help line says what happened: "**Yash's electric** now plays through Archetype Nolly X. Tone King Imperial MKII X's settings are kept. Put it back."
- **Back in the live room:** what changed while one was away gets the same outline once, when the slide has ended.
- **As built (2026-12-11):** the outline starts when the new picture is there, not when it is asked for, and follows the piece's own shape. A click on the pedals opens the plugin, as the amp does.
- No light, camera or other piece moves. With Reduce Motion the piece changes at once and the outline stays 1.5 s.
- **While a plugin loads,** the old amp stays until the new one plays. The sidebar's plugin card says "Loading. Yash's electric is silent until it is ready."

### T5. The sidebar

320 wide, beside the picture, not over it. It scrolls when it does not fit. It **is** Player settings: the old panel, its button and its close button go.

| Section | Holds | From |
|---|---|---|
| **Instruments** | A row for each instrument and microphone: picture, name, plugin, **Live** or **Make live**. **+ Add instrument** | Player settings' list |
| | Inside the chosen one's row, for a guitar, bass or kit, headed **How it looks (picture only):** the pictures it can have, and Amp colour or Amp shown. After a click: "Only the picture changed. The sound is the same.", gone as soon as the plugin, the preset or the amp changes | New (T9); Player settings |
| **Input** | One row: the menu, and a meter under it | Player settings |
| **Headphones** | One row: the menu. Directly under Input, and both above Sound since 2026-12-11, so that the smallest window shows both for a player with three instruments | Was only in Mixes |
| **Sound** | Picture (the amp as the room draws it: its colour, head and cabinet), name, maker. **Open *plugin*** · **Change...** · "The sound changed: ..." after a change · **Put Tone King Imperial MKII X back** "with the settings it had" · Preset · **Put my edited Yikes back** · Drum pads..., Hi-hat pedal... (drums) | Player settings, the header's Sound menu |
| *The player's name* | Name · Stands at · Save player · **Remove *Name*...** While adding, Name stands first of all | Player settings |

- **Instrument name and Standby:** double-click a row to rename it; right-click for Rename, Put on standby and Remove. Standby is also the menu behind the word **Live**, so nothing is only under a right-click.
- **One home.** A setting is never on screen twice. Preset is in the sidebar in Gear and in the header in Sound, where there is no sidebar. Choosing a plugin is only ever the sidebar's list.
- **One exception, agreed: Headphones.** The Mixes tab keeps Hears through, because a mixer is where a professional looks for an output. Both are the same menu.
- **What is missing is orange** here as in S3.1, and the same links lead here: Choose an input, Choose headphones, Choose a plugin.

**The plugin list** takes the sidebar's place: **‹ Electric**, a search field with the cursor in it, then rows of 52 with a picture, the name and the maker.

- **Made for electric** first; below it **Other plugins**, when **Show every amp and effect plugin** is ticked at the foot. (Today's "Allow any plugin on guitars, basses and vocals", which leaves the Settings menu.) Then **No plugin**: "No amp or effects: the plain sound."
- A plugin we have no picture of gets a plain rack unit and its name. Our pictures carry no makers' names; our text does.
- One click chooses. **The list stays open,** so that several can be tried; **‹ Electric** or Escape goes back. Up, Down and Return do the same from the search field.
- Nothing found: "No plugin by that name." No plugin of the kind on this Mac: "No plugins for drums on this Mac. Install one, then press Look for new plugins." [**Look for new plugins**] (today's rescan).

### T6. Changing a plugin never loses a sound

Built (`Engine::choosePlugin`, 0763eb7): when a person's choice replaces a plugin, its settings are kept with the instrument, one set per plugin, the latest eight, saved with the band. Choosing that plugin again, or **Put it back**, restores them. Its row says "settings kept", and the help line after a change "Tone King Imperial MKII X's settings are kept." **Put ... back** on the Sound card names the plugin replaced last. So nothing is asked before a change.

**Two players with the same guitar** is fine: it is only a picture, and the engine allows it. Nothing is ever "taken".

### T7. Adding a player

**+ Add player,** or a free place in the live room, opens the equipment room with an empty front. This **replaces the Add player sheet.**

1. The sidebar asks "**What do they play?**": Electric, Acoustic, Bass, Drums, Keys, Vocals. Below: **Saved players**. [**Cancel**]
2. A click adds them, at once and for real, and their gear appears. The sidebar is now the ordinary one, with Name first and ready to type in, and an orange bar at the top: "Choose **a plugin**, **an input** and **headphones**." Each of those words goes to its field. [**Finish later**]
   A guitar or bass without a plugin has no amp sound, and keys and drums have none at all, so for them the plugin is asked for too. Live Room never chooses it for them. A singer or an acoustic is not asked.
3. When nothing is missing: "**Play something: the bar should move.**" Only when sound has come in: "**Sam is ready to play.**" [**Done**]. Done goes to the live room. So does leaving early: the player stays, with S3.1's warning.

- The defaults, the place they get and the full room are S8's. A drummer gets the drum riser.
- To take it back: **Remove Sam...**, which does not ask again while the bar is showing.
- The empty band's first screen leads here too.

### T8. States

| State | Here |
|---|---|
| **Recording, or counting in** | Gear and Sound can be looked at, and plugins played with. The sidebar begins "Recording. Press Stop to change gear." Grey: + Add instrument, Make live, How it looks, Change..., Put back, a drum kit's Preset (its samples load), Input, Stands at, Remove. Not grey: an amp's or effect's Preset and "Put my edited ... back" (a sound changed between verse and chorus; the phones follow the same rule), Open plugin, names, and Headphones where the Mixes tab allows it. + Add player is grey in the toolbar |
| **Plugin failed or missing** | Its card is orange with S7's sentence and [**Load it again**] or [**Choose another...**]. The amp stays in the picture |
| **No plugin** | **Sound** in the header is grey. The card: "No plugin. No amp or effects: the plain sound." [**Choose a plugin...**]. Keys and drums: "No sound yet." S6's screen is no longer needed |
| **In its own window** | S5. The sidebar's button reads **Bring it to the front** |
| **Superior Drummer does not fit** | It takes no size from Live Room. It shows at full size, cut off, under one line: "Superior Drummer is taller than this space. In its own menu, choose View, then Scale, then 90 %." The number is the largest of its own steps (50, 70, 80, 90, 100...) that fits the space without the line. When its Scale cannot be told: "then a smaller number". When no step fits: "Click Own window, above, to see all of it." The line goes as soon as it fits. The plugin remembers the Scale itself, and uses it in Ableton Live on the same Mac too |
| **Changed from a phone or scene** | The picture and the sidebar follow, with the outline (T4) |
| **The player is removed** | The live room |
| **The room's pictures are missing** | The same front on a plain dark ground. The sidebar does not depend on the picture |

### T9. What others must provide

| Who | What |
|---|---|
| **stage-artist** | A second catalogue in `stage.json`'s format: the plate, and `eq.stand`, `stand2`, `stand3`, `amp`, `board`, `lead`, `kit`, `keys`, `mic`, `mic2`. 58 layers. Then 19 cut-outs for the sidebar. Agreed 2026-12-10. Models, materials and scripts are reused; no live-room layer can be, because the view differs |
| **architect** | `stage::Catalogue::read` must take a catalogue that is not the eight places. Say where a second `stage::Art` sits in the memory budget: the two rooms are never both needed at full size. *Answered 2026-12-11:* only one room's pictures are decoded at a time, and the two together may cost at most **170 MB at a 1440 x 900 Retina window** and 250 MB on a 5K screen, over the app with neither room, and must be level after twenty more visits to each. The first figure was 150 MB; it changed because the two rooms on the real pictures peak at 159 MB (the pieces pass 53 MB through malloc at each visit to the live room), settle at 137 to 146 and stay level. Putting the pieces in mapped memory is the way back under 150 if it is ever needed (`docs/stage-photoreal-plan.md` 10.3) |
| **plugin-host** | `setPicture (Member&, int model)`, refused during a take. T6's kept settings. Plugin menus and places as in S |
| **ux-designer** | The view, the sidebar (from `StagePanel::Inspector`'s rows), the plugin list, Add player, the strip card's button |

Until the pictures come, a test copy draws the front from plain blocks with names on them. Not the old room.

### T10. Second: the Studio's effects

Today each effect opens its own window (`EffectWindow`). Instead it opens in a panel at the **bottom of the Studio, below the tracks,** so that the track being worked on stays in sight.

- **The track scrolls into view above the panel** and stays selected. The timeline never gets smaller than the ruler and that track.
- The panel: a 32 header (the track, **Bigger**, **Own window**, **Close**), and the track's effects in the order the sound passes. **One is open and shows its plugin;** the others are folded to a 30 column with their light and name. Click one to open it instead. **How one gets there:** a click on an effect's name, in the track's effects menu or its mixer strip, opens the panel with that effect. Add effect opens the new one there. This is `06-studio-lower.md` 4's chain with the real plugin in the device's body, in place of our own list of its settings.
- It starts as high as the plugin needs, up to 56 % of the window. Drag its top edge, or **Bigger**, for the most there is. A plugin that resizes is fitted. One that does not and is still too high is scrolled inside the panel: **to be tried by plugin-host.**
- Another track selected: its open effect shows, or its first. A track without effects: "No effects on Lead vocals." [**Add effect**]
- A MIDI track's plugin is its player's. It opens here as any other; Superior Drummer (always 1190 x 805) is too high, so there the panel says "Superior Drummer 3 needs more room." [**Open it on the Stage**], and the Stage's header then has **‹ Studio**.
- The plugin shows in one place only: S5's rule, for effects too.
- **As built (2026-12-11, `Source/Studio/EffectsPanel`):** the Studio has no selected track, so the panel follows the track whose header or clip was clicked last, and that header is marked. The open effect's light, name and menu stand in the header, beside the track's name. **Effects** beside **Mixer** at the foot, and **D**, open and close it; it, the mixer and the piano roll share one place. A track with only a message to show keeps the panel's height. Any MIDI track sends you to the Stage for now, not only Superior Drummer's. A plugin larger than its place that cannot be made smaller gets a bar beside it, never over it.

### T11. What T changes in S

| S | Now |
|---|---|
| S1, S8: a click on a player opens their plugin; a double-click is the same | T1 |
| S3: the header's Sound menu and Player settings' button | The sidebar. The tabs and Own window stay in the header |
| S4: Player settings beside the plugin | Only in Gear. The plugin always has the full width |
| S6: a screen for a player without a plugin | Gear |
| S8: the Add player sheet | T7 |

Kept: S2's height and strip, S3.1's warnings, S5, S7's plugin states, S9 to S13.

---

## Revision S (2026-12-10): a still room, and each player's real plugin

The owner tried the real plugin windows inside the Stage in a test copy and chose them over everything drawn: "is any of this really better then just opening a full screen version of the plugin itself?" So the room is a **still picture** and the home screen, and clicking a player slides in **their actual plugin**, under a Live Room header, with the band strip below. The live 3D room, its camera moves, the pedal close-up and our drawn pedals are stopped (S12).

**Approved by the owner on 2026-12-10,** including both points of S14: the Main mix level in the header and choosing a preset there. **Being built;** `docs/redesign-status.md` says what is in. Where S and R, Q or P differ, S wins. S11 says what still holds. Mockup: `Design/mockups/rig-screen.html`. It shows the plugins' own pictures only on a Mac that has `build-art/handoff/plugin-embed/`; they carry makers' names and are not in git. Without them a plain box stands in.

**Reviewed by the beginner-advocate on 2026-12-10;** their points are worked in, the largest in S3.1.

**Measured by plugin-host** (commit 216844a, `Tests/plugin_embed.py`, a test copy) and used below:

| Fact | Number |
|---|---|
| Neural DSP plugins keep their shape | 1024 x 782 (1.31 : 1), from 512 x 391 to 2048 x 1564 |
| Mantra keeps its shape | 1280 x 770 (1.66 : 1), from 640 x 385 to 2560 x 1540 |
| Superior Drummer 3 ignores the size it is asked for | Always 1190 x 805 in the trial. It has a Scale and Size of its own in its View menu, remembered per host; fitting it that way is **not tested yet**. Live Room can draw it smaller; a click still landed on the right tab at 82 % |
| Sliding the live plugin | Stalls for 140 to 240 ms. Sliding a picture of it: worst gap 24 ms |
| From the click to the plugin, picture slide, plugin made each time | 400 to 630 ms |
| The same with the plugin's view kept from last time, no slide | 150 to 280 ms. Four kept views: no measurable memory |
| Late audio blocks, six plugins, one shown or switching every 2 s | None in 10 minutes, **with the display locked** (nothing was being drawn) |

**Reported by plugin-host after that:** the plugins' own menus open as windows of their own over the Stage, and Escape closes the menu while the plugin stays. Typing in a plugin's field works, and Space and R then belong to the field.

**Not known, and not to be relied on:** the plugins' file windows; fitting Superior Drummer by its own Scale; the sound while the display is drawing (S13).

### S1. Two levels

| Level | Shows | How one gets there |
|---|---|---|
| **The live room** | The still room, a name tag on every player, the band strip | The app opens here |
| **A player's screen** | The header, their plugin (or S6's screen), the thin strip | Click their gear, tag or strip entry |

Q2's rule becomes: *a player is selected: their screen shows. Nobody is selected: the live room.* A player who is not in the room has a screen like anyone else. While Add player is open, or a player is dragged, the live room shows.

### S2. The player's screen

It covers the whole Stage below the toolbar, the full width of the window.

```
┌ toolbar: Add player · scenes · click, tempo · Song · Record take ──────────────── 32 ┐
├ header (S3) ───────────────────────────────────────────────────────────────────── 32 ┤
│ plain ground   │   the plugin, centred, as large as fits   │  Player settings (S4)   │
├ thin strip (S2) ──────────────────────────────────────────────────────────────── 40 ┤
└ help line ────────────────────────────────────────────────────────────────────────── ┘
```

**Height is what is scarce.** Every one of these plugins is limited by height, not width. What each way of winning height gives Superior Drummer:

| Window | Full strip (about 111), 36 header, as tried | **Thin strip 40, header 32 (recommended)** | No strip, header 32 |
|---|---|---|---|
| 1240 x 660 | 423 high, 53 % | **498, 62 %** | 538, 67 % |
| 1240 x 760 | 523, 65 % | **598, 74 %** | 638, 79 % |
| 1440 x 900 (the owner's) | 663, 82 % | **738, 92 %** | 778, 97 % |
| 1920 x 1080 | 843, 100 % | **918, 100 %** | 100 % |

- **Thin strip, recommended.** While a player's screen is open the strip is one 40 pt row: per player the identity stripe, name, warning dot, **M** (at least 9 pt from the name, so that a click on one does not hit the other) and the live instrument's meter. Short of room the meter narrows; the name is never cut. A click goes to that player. It keeps what a band needs (who is playing, who is muted, who has a problem, one click to the next player) and gives the plugin 88 pt. It is thin for **every** player's screen, so it never changes height between players.
- **Not hidden.** Another 5 % for Superior Drummer is not worth losing the way to the next player and everybody's meters.
- **Header not merged into the toolbar.** The toolbar is full at 1240, and scenes, Next and Record take are needed while a sound is being set.
- A four-pixel gain: the header is 32, the height of every toolbar, not the trial's 36.

**What each plugin gets** (window less 90 for the bars and help line, 32, 40):

| Window | Neural DSP | Mantra | Superior Drummer |
|---|---|---|---|
| 1240 x 660 | 652 x 498 | 828 x 498 | 736 x 498, 62 % |
| 1440 x 900 | 966 x 738 | 1227 x 738 | 1091 x 738, 92 % |
| 1920 x 1080 | 1202 x 918 | 1526 x 918 | 1190 x 805, 100 % |

**Superior Drummer is fitted by its own Scale first** (View menu), if the test shows that Live Room can use it: its words are then drawn sharp, not shrunk. The sizes above are the space it has either way. Where its Scale does not reach, Live Room draws it smaller, as in the trial and the mockup. The strip stays for the drummer too (settled 2026-12-10): without it there would be only 5 points more.

Superior Drummer is never drawn larger than its own size; from a window 967 high it is whole. When Live Room draws it smaller, the button reads **Open full size** at every width, and its help line says by how much (S10). At 62 % its small words are hard to read, and its own window is the cure.

**The bare sides** are plain `--lr-bg-1` ground, the plugin centred between them. Not the room behind, not a blur, no controls: the plugin's own ground is near black and anything livelier beside it competes with it. A click there does nothing (a near miss of a knob must not throw anyone out). When Player settings opens, it takes the right side first.

**Moving in.** A click: the header, the thin strip's selected entry and the help line change at once; the screen slides in from the right over 250 ms carrying the plugin's **last picture from this session**; when it has arrived and the plugin has drawn, the plugin takes the picture's place in one frame. The room does not move. The first time there is no picture: the plain ground with the plugin's name, and after one second "Opening Tone King Imperial MKII X...". Clicks before the plugin is there do nothing. The strip keeps its full height until the screen has arrived, and the screen slides over its upper part, so nothing jumps.
- **To another player:** no slide. The header changes at once and the body goes to their picture, then their plugin.
- **Back:** the plugin is swapped for its picture, the screen slides out, the keyboard goes to that player's name tag.
- **Reduce Motion:** a 200 ms fade, no slide.
- **Kept views.** A plugin's view is kept, hidden, once it has been opened, so the second visit is quick. plugin-host decides when one is let go.

### S3. The header

Left to right, one row, 32 pt, `--lr-bg-3`:

| Part | What it is | Backed by |
|---|---|---|
| **‹ Live room** | A default button with a chevron. Always first, always visible: with a plugin holding the keyboard, Escape cannot be counted on | Selection |
| **Name** | Stripe, name | |
| **Instruments** | One tab per instrument. The shown one is **underlined, not lit**, because showing an instrument does not switch it on. A green dot is live, a hollow one is standby with the word "standby", an orange one needs fixing. One instrument: its name and dot, no underline. **M stands inside the shown tab,** so it can only be that instrument's; a tab that is not shown has its M only while it is muted | Selection |
| **M** | Mute for everyone, in the instrument's own tab and **not** beside the Main mix. Checked in the engine: it silences the instrument in the Main mix **and in every headphone mix**; its own track is still recorded, because that is taken before the mute. Help: "**Mute for everyone.** Nobody hears Yash's electric, in the room or in any headphones. A take still records it." | `setMuted` |
| **Sound** (caption) | A menu: every plugin for this kind of instrument, No plugin. Grey while a take is recorded | Player settings' Plugin row, moved here |
| **Preset** (caption) | A menu of the plugin's presets (Superior Drummer: its kits), the one in use ticked, "edited" in grey when it was changed. Left out when the plugin has none we can read | The phones' preset list and command (`presets::load`, Superior Drummer's kit presets). The desktop only reads it today |
| **Own window** | Opens the plugin in its own window (S5). While Live Room draws it smaller it reads **Open full size** | `openEditor`, Cmd Return |
| *(space)* | | |
| Headphones icon, **Yash's mix** | Opens the Mixes tab on their mix. **An orange dot here when no headphones are chosen,** since that is where they are chosen | The marker's Mix link |
| **In the Main mix**: a short fader, dB | How loud this instrument is in the Main mix. Help: "The level in the Main mix. Headphones have their own mixes." | `setGainDb` |
| **Player settings** | Opens and closes the panel; lit whenever the panel is open. In a narrow window a person icon, never a second gear. An orange dot only for what is fixed in it (the input) | |

**What gives way, in this order:** Sound and Preset, down to 84 wide (names cut with "…", whole in the help line); the words of Player settings and, unless it reads Open full size, of Own window; with three instruments or more, the word "standby" on the tabs that are not shown. **Never: Live room, the name, M, the words "In the Main mix", the level.** Checked in the mockup: three instruments fit at 1240.

**One home per setting.** Plugin, Preset and Own window **leave** Player settings. The Main mix level is the exception: its home is the Mixes tab, and here it is a second control of the same value, because "turn me down a bit" is what people reach for right after changing a sound. **The owner allowed this one exception on 2026-12-10** (`Design/02-direction.md` section 2).

### S3.1. What needs fixing is always said

A take must not lose a player unnoticed, and with a plugin open a dot is not enough. So it is said in two places: in words in the **help line**, at its left end on a dark orange ground, and as a small **sign** where the finger goes, beside Record take:

> ● Priya's keys will not be recorded: no plugin chosen. <u>Choose a plugin</u>   <u>1 more</u>

- **The sign:** "● **1 left out**", orange, left of Song and Record take (Stage and Mixes). During a take it stands left of the clock in the top strip instead, on every tab. It counts the instruments a take **leaves out** (`wouldRecordInBandTake`) and those whose plugin failed or is missing. Only the first are "left out": as soon as one of the second is among them the sign reads "**2 to fix**" instead. A click opens the list "What needs fixing", the same one as **1 more**, each row with its link. Help: "**1 left out.** A take would not record everyone. You can record anyway." It is a reading with a list, never a question: Record take does not wait for it.
- **On the Studio tab** neither shows before a take: there is no Record take there, and its own Record (and R) records the armed tracks, so "left out" would not be true. During a band take both show there too.
- **Room for the sign, at 1240** (widths read from `layoutToolbar`, `MixerPanel::resized` and `MainComponent::resized`; drawn in the mockup, not built). Stage: the beat lights give way, as they already do first; nothing else. Mixes: the steps there are give way a little earlier. The top strip: the audio interface's reading is cut first, as today, never the clock or the sign.
- **The line costs no height.** The help line is already there. Over the bare sides it would not fit (Mantra at 1440 leaves 106 each); as a line of its own under the header it would take 24 from every plugin (Superior Drummer 62 to 59 % at 1240 x 660). It does not cover the help either: that goes on to its right. It comes back while there is something to say even if the person has hidden it, as a Studio message does today.
- **Which problems.** Everything of the player whose screen is open (no input, no headphones, no sound, a plugin that failed or is missing, a device not connected); and, on every screen, **any** player a take would leave out or record without their sound. Another player's missing headphones stay a dot and a line in the strip.
- **One at a time:** this player's first, then the others in strip order. **1 more** opens the list of them all.
- **A click goes to the fix:** Player settings at Input; the Sound menu; the Mixes tab with Hears through open.
- **Before a take:** "... **will not be recorded:** no input chosen. Choose an input". **During one:** "... **is not being recorded:** no input chosen. **Press Stop, then choose an input.**" without a link, as the choice is grey then. Live too late: "... it went live after the take began. The next take records it."
- **A failed or missing plugin is not "left out".** Before: "Yash's electric **will be silent in the take:** the plugin failed to load. Load it again". During: "Yash's electric **is silent in this take:** the plugin failed to load. Press Stop, then load it again." (Missing: "the plugin is not on this Mac", Choose another.) **"What they play is still kept" is said only of an instrument played over MIDI** (drums, keys). Tested in a band take with both plugins failed (4888a2c, `Tests/plugin_failed.py`): the drummer's notes were in the take. A guitarist, bassist or singer got a dry track of the right length, but what is in it could not be shown without the interface, so **for them the sentence is left out** until that is tested: "Yash's electric will be silent in the take: the plugin failed to load. Load it again".
- **It never stops anybody.** Record take works as always and asks nothing. Who is left out is the engine's rule (`wouldRecordInBandTake`), which can be asked before a take as well as during one.
- **In the live room** the reason also stands under the instrument's name in the strip, as built: "No input chosen". The sentence at the top of the room during a take goes: the help line says it.
- **Grey, not orange,** in the same place and beside an orange one: a shown instrument on standby, "Yash's acoustic is on standby: nobody hears it. Make live"; a kit set to its module's own sound while Superior Drummer is shown, "You hear the drum module, not Superior Drummer."
- **Orange, not red,** for a failed plugin: red is for recording and clipping.

### S4. Player settings

**It may be open beside a plugin, and it almost never costs anything:** at the three sizes in S2 the Neural DSP plugins and Superior Drummer fit beside the 300 pt panel at full height. Only Mantra gets smaller, and only at 1440 x 900 (1140 x 686 instead of 1227 x 738).

- **Closed at first,** since the header has what one changes often. Its state is kept while the app runs.
- **Opens by itself** when the line in S3.1 is clicked ("No input chosen" opens it at Input), and for a player without a plugin (S6).
- **Holds:** the player's name; Stands at; the instruments with live / standby and Add instrument or microphone; the instrument's name; Input (and MIDI monitor...); Kit setup (Drum pads..., Hi-hat pedal...); Amp shown; Save player; Remove....
- **Gone from it:** Plugin, Preset, Window (S3).
- It is a panel of the player's screen, under the header; closing it no longer leaves the player.
- **Stands at** is a menu of the places with who stands there. The room no longer comes into view behind it: that would take the plugin away and bring it back for one choice. After a choice the help line says "Yash now stands at Back right. · Edit > Undo move".

### S5. The plugin is above everything we draw

A plugin's window is a native view: whatever Live Room paints is **under** it. In the trial the Add player sheet opened behind the plugin. The rule:

> **Nothing of ours is ever drawn over a live plugin. Before anything must, the plugin is hidden and its picture stands in its place, in the same frame; when that thing closes, the plugin comes back.**

| Thing | What happens |
|---|---|
| Menus from the header, toolbar, strip | Windows of their own, above the plugin. Nothing to do |
| Small panels that point at their button (scenes, phones, MIDI monitor, limiter) | Open in windows of their own while a plugin shows (patch 0002's `callOut`) |
| A question (Remove..., Forget, unsaved) and any sheet that covers the Stage | The picture, dimmed with the rest. The plugin returns on the answer |
| **Add player** | The screen slides away first: the sheet belongs to the live room. **Add ends on the new player's screen**, where S3.1 says what they still need |
| Tooltips and notices | This design has none over the plugin: the help line has both. (plugin-host's rule: a tip that is needed is a desktop window) |
| Dragging | Nothing is dragged across a player's screen |
| The plugin makes itself another size | It is fitted to the space again and centred |

**One view per plugin: here, or in its own window, never both.**
- **Own window** hides it here and opens it there. Here: "**Superior Drummer 3 is open in its own window.** It is still playing. Close that window to have it here again." [**Bring it to the front**] [**Show it here**]. Closing that window brings it back here.
- **Selecting a player whose plugin is already in its own window leaves it there** and shows the same message. *This differs from the trial, which took it away:* somebody put it there, perhaps on a second screen.
- A phone that opens or closes the plugin's window does exactly the same.

**Neural DSP's shared size.** These plugins write the size of their window into a file that every program shares. As in the trial, the plugin is given its own size back before its view is closed, so Live Room never changes how it opens elsewhere.

### S6. A player without a plugin

Their screen must be worth opening, with only what the engine knows. The body has their instrument's picture at the left and, at the right, **what the plugin would have been: an answer to "is this one ready to play?"** Player settings is open beside it.

| Who | Headline | Below it |
|---|---|---|
| Any live instrument; a singer | **Zoe plays without a plugin.** (Ben **sings**) | "The sound goes to the headphones and the recording as it comes in. A plugin can add to it." [**Choose a plugin...**] |
| Keys or drums with no plugin and no input | **Priya's keys make no sound yet.** | "Choose a keyboard plugin to play through." [**Choose a plugin...**] |
| **An instrument on standby,** with no plugin | **Yash's acoustic is on standby.** | "Nobody hears it, and a take does not record it. Make it live to play it instead of the electric." [**Make live**] [**Choose a plugin...**] Of the lines below only Input and Headphones |

*Corrected:* without a plugin Live Room treats keys and drums as an input, not as MIDI (`Studio::missing`). With no input either, they are **left out of a take altogether**; the earlier "only its notes" was wrong. And a kit on its module's own sound still has Superior Drummer chosen (`hearsModule`), so its screen is Superior Drummer, with S3.1's grey line.

Then four lines, each a reading with a green or orange dot and a link to the one place that changes it: a chevron at the right end, and the whole line lights under the pointer. No setting is made here.

| Line | Right | Not right, and where a click goes |
|---|---|---|
| **Input** | Set to Input 4 (we know what is chosen, not what is plugged in). **Keys or drums with no plugin and no input: grey, "Only needed if the keyboard has its own sounds"** (the drum module), and Player settings' Input is not orange either: one order at a time, and it is the plugin | No input chosen → Player settings, Input |
| **Sound coming in** | a meter (the channel's level before the Main mix) | "Nothing yet. Play something." Grey: silence is not a fault. Muted, it says "Muted for everyone", because this level is taken after the mute. **With nothing that could sound: "No sound until you choose a plugin"** |
| **Headphones** | Hears through Outputs 5 + 6 | No headphones chosen → the Mixes tab, Hears through |
| **Record take** | Will be recorded (during one: Being recorded) | Will not be recorded → what fixes it |

Below: [**Open Zoe's mix**]. Under the meter, when its red light has come on: "Too loud at the input. Turn that input's knob on the audio interface down a little." No tuner and no input gain: the engine has neither.

**Drummers on another drum plugin, keys on a keyboard plugin:** their plugin, as everybody. Drum pads... and Hi-hat pedal... show only with Superior Drummer, as built.
**A plugin with no window of its own:** "This plugin has no window." [**Show its controls as a list**] (its own window, as today).
**A microphone beside a guitar** is another tab with this same screen. It is always live, so it never shows Make live.

### S7. Every state

| State | In the body | Header and the rest |
|---|---|---|
| **Loading** | A turning ring (still with Reduce Motion), "**Tone King Imperial MKII X is loading.** Yash's electric is silent until it is ready. The rest of the band can play." | Plugin reads its name; Preset grey |
| **Could not be loaded** | "**Yash's electric is silent.** Tone King Imperial MKII X could not be loaded." [**Load it again**] [**Choose another...**] "If it fails again, choose another. Your settings are kept until you do." The plugin's own reason is in the help line of Load it again | Orange dot on the tab, the strip and the name tag; S3.1 |
| **Missing** (not on this Mac) | "**Yash's electric is silent.** Archetype Nolly X is not installed on this Mac." [**Choose another...**] "Install it and open Live Room again, and it comes back with its settings." | The same |
| **... while a take is recorded** | The same first sentence, then "Press Stop, then load it again." No buttons | |
| **None chosen** | S6 | Plugin reads **No plugin** |
| **In its own window** | S5 | Own window lit |
| **Changed from a phone or a scene** | Loading, then the new plugin. The player's screen stays | Help line, 6 s: "Yash's plugin was changed to Archetype Nolly X." |
| **A setting or preset changed on a phone** | The plugin shows it itself | Preset follows |
| **Another instrument goes live** | Nothing moves: the instrument shown stays | The green dot moves; S3.1's grey line comes if it was this one |
| **The instrument shown is removed** | Their live instrument's plugin | |
| **The player is removed,** or a scene leaves them out | The screen slides away | Help line: "Yash is not in this scene." |
| **Recording** | The plugin, usable | Plugin, a drum kit's Preset, Make live and Remove... grey; an amp's or effect's Preset is not. Recording itself is in the top strip and on Stop |
| **Not being recorded** | S3.1, for any player | |

**Load it again** needs nothing new in the engine, by reading: a failed plugin's settings are kept (`pendingState`), and `assignPlugin` takes them, with `restoring` so that "No input" stays. Not tried. **Missing** must be told apart from failed: JUCE can say whether the plugin still exists (`doesPluginStillExist`); the engine has to pass it on. Until it does, a missing plugin reads as failed.

Verbs follow the instrument: Yash's electric **is**, Priya's keys **are**, Mason's drums **are**, Ana's vocals **are**.

### S8. The still room

One picture, one camera: the live room, head-on at eye height, as approved, holding the real band's gear at the eight places (R1's names and orders). It never moves, dims or blurs; the player's screen covers it.

| Action | Result |
|---|---|
| Click a player's gear or tag | Their screen. Gear shows that instrument; a tag, their live one; an amp, the instrument it belongs to |
| Point at gear, a tag or a strip entry | 1 pt `--lr-text-2` round all that player's gear, their tag and entry lit |
| Double-click an instrument | **The same as a click.** The plugin is right there. (Own window: Cmd Return or the header) |
| Right-click | The command menu, without selecting (Q4) |
| Drag gear or a tag onto a place | Moves them, or swaps with who stands there (P6). The drop does not open anyone. The drummer does not drag |
| A free place | Bare floor with its pill, **+ Add a player here** (riser: **+ Add a drummer here**), quiet once two players are in (Q4). A click opens Add player for it |
| Click bare floor | Nothing |

- **Selection is not drawn in the room:** a selected player's screen covers it. The player last looked at keeps the keyboard's focus ring on their tag.
- **Tags** as P2 and Q5's live room: stripe, name, warning dot. They never touch each other (`placeTags`, patch 0001).
- **The strip** is at its full height (P3) in the live room, with every instrument and warning.
- **Add player, drawn** in the mockup nearly as it is built. Two changes: "Hears through" reads **Headphones** here, and Input starts at **Choose an input**, with **Choose later** as the last row of its list. Add works without choosing, and the new player's screen then says what is missing. (A single MIDI device is still chosen by itself.) As built: the free places are lit, the one the new player takes has the blue edge and their name on its pill, and the sheet says "Stands at: **Front middle right**". In a full room: "**Not in the room:** every place is taken. Sam still plays, hears and records as normal."
- **The strip scrolls** when its entries at 168 do not fit (eight players at 1240, nine at 1440): "1 ›" at the edge, as built. The thin strip shows all nine.
- **Players not in the room** (a ninth, or a second drummer): no gear, no tag; their entry after the strip's divider, and their screen says under Stands at "Every place is taken. Ben still plays, hears and records as normal."
- **The pedalboard in the picture** is a picture. Click: the player's screen, like any of their gear.
- **Gear follows the band:** a new plugin, amp colour or live instrument changes the picture (150 ms crossfade, as built; none with Reduce Motion), seen when one comes back.
- **The picture fills the room area** and is cut only at the ceiling and the front of the floor. No gear or tag may be cut at any row of R3's table, 1240 x 442 included. *The approved picture cuts the amps at Front left and Front right, and in the smallest window the microphones' feet: for the stage-artist.*

### S9. Keys

A plugin that has been clicked holds the keyboard. Measured: keys the Neural DSP plugins do not use come back to us; Superior Drummer keeps letters and Escape. So **nothing depends on a key while a plugin shows**: every action has a button in the header or toolbar.

| Key | Live room | A player's screen |
|---|---|---|
| Left / Right | Moves the focus from tag to tag, in strip order. Return opens | The player before or after, **only while Live Room has the keyboard** |
| Tab | Through every place, free ones included | Header, plugin (one stop), Player settings, strip |
| Return, Space on a tag | Opens their screen | |
| Escape | A menu or drag first | A menu first, then the live room. Works from a Neural DSP plugin, **not from Superior Drummer** |
| Space (no tag focused) | Play / Stop | Play / Stop: measured, from inside both kinds of plugin |
| Cmd Return | | Own window, and back |

- **Handed on from a plugin:** Escape, and the shell's single keys (R, K, Page Up, Page Down). **Never handed on: Delete, Return, M, arrows.** Otherwise a Backspace that a plugin had no use for would offer to remove the player.
- **Typing in a plugin's field** stays there, Space and R included (plugin-host). With no field in use, Space reaches Live Room. Delete, Return, M and arrows are still never handed on.
- **Superior Drummer keeps letters and Escape** when it was clicked last. That is why **Live room** is a button that is always in sight.

### S10. VoiceOver and the words

- The room: one button per place (Q10's live-room words; "Press: open their screen").
- Opening: "Yash, Electric. Tone King Imperial MKII X." Back: "The live room."
- The header is a toolbar named "Yash". Tabs: "Electric, live, 1 of 3". The plugin is one element, named after it; what is inside is the plugin's own affair.
- Swapping plugin and picture is not announced.

| Under the pointer | Help line |
|---|---|
| Gear, live room | ***Yash's electric,*** through Tone King Imperial MKII X. · Click: open it · Drag: move Yash to another place |
| Tag, live room | ***Yash.*** Stands at Front left. *Warning, if any.* · Click: their gear · Double-click: their sound · Drag: move |
| Live room | **Live room.** Back to the whole band. · Click |
| An instrument's tab | ***Acoustic,*** on standby. · Click: show it here (it does not go live) |
| Make live | **Make live.** The acoustic sounds instead of the electric. · Click |
| Sound | **Sound.** The plugin that makes Yash's sound: Tone King Imperial MKII X. · Click: choose another |
| Preset | **Preset.** Edge of breakup, edited. · Click: choose another |
| Open full size | **Open full size.** Superior Drummer 3 is drawn at 62 % here. · Click: open it in a window of its own |
| Yash's mix | **Yash's mix.** What Yash hears in their headphones. · Click: open it on the Mixes tab |
| Level | **In the Main mix.** How loud Yash's electric is in the Main mix. Headphones have their own mixes. · Drag |
| M | **Mute for everyone.** Nobody hears Yash's electric, in the room or in any headphones. A take still records it. · Click |
| A thin strip entry | ***John.*** *Warning, if any.* · Click: go to John |
| The plugin, the bare sides | Click Live room, top left, to go back to the band |
| The same, Superior Drummer | Superior Drummer's own record button does not record the band. To record the band: Record take, top right |

Words no longer used: Pedals (the tag), Show pedals, Yash's place (as a view), Heading, Close-up, the pedal controls' names of R12 on the desktop. The phone keeps its own.

### S11. What still holds

| From | Kept | Not kept |
|---|---|---|
| **R** | R1 (eight places, names, orders); the owner's words about silence (R9) | R2 to R8, R10 to R14, R16's lists for cameras, lettering and lamps |
| **Q** | Q1's place rules and the first move by the orders; Q3's live room, Add player, dragging, empty band, first run; Q4's "in the live room"; Q6's order; Q10's live room; Q12 but for the player's view | The views, the heading and hint (Q5), Q7, Q8, Stands at showing the room, a click on the board opening a window (a click on anything opens the screen) |
| **P** | P2 tags, P3 full strip, P5 not in the room, P6 drag and swap, P7, P8, P10 | |

**The held patches** (`build-art/handoff/ux-scene/`, never compiled). Read against this spec, not tried:

| Patch | Survives | Goes |
|---|---|---|
| **0001** | The eight places in `StagePlaces`, `Engine`, Stands at, the Add player sheet, the words and refusals; the copy of the band made before it is re-seated; `placeTags` and its rule, moved to `StagePlaces`; `Tests/stage_places.py`, the docs' words | `StageCamera`, `StageScene`, `StageLabels`, `StageSceneTest` in the build; `--test-stage-scene`; its changes to revision R's text |
| **0002** | As behaviour: offer pills on every free place, a drop that does not select, a right-click that does not select, help lines, Tab and Return, VoiceOver's words; `callOut` (its condition becomes "a plugin is showing"); the checks of `Tests/stage_room.py` | `FloatOver` and everything that kept our interface above the engine's view; pointing by rays; every line that speaks to `StageLiveView` |

(2026-12-15: the files in the "Goes" column are out of the repository, `85c396e`: `StageCamera`, `StageScene`, `StageLabels`, `StageSceneTest`, `StageLiveView`. See S12.)

**Recommended for the build:** put 0002's behaviour into `StageRoom`, which already draws a still picture with tags, outlines, dragging and swaps and is tested, rather than finish `StageRoomView`, which exists to lie over a moving engine. `StageArt` (gear layers on one picture, hit masks) is then the room's painter again, with a new set of pictures. The architect decides.

### S12. Dropped, by name

So that the code can be cleaned up. **Nothing is to be deleted before the owner of each file agrees;** git keeps it all.

**Where it stands, 2026-12-15** (the architect; the owner asked for all of the old Stage to go, `docs/cleanup-old-stage.md`). Everything removed is in git under the tag `live-room-prototype`. The third column says what has gone; a row without a commit is not yet done.

| What | Files | State, 2026-12-15 |
|---|---|---|
| The live 3D room | `Source/StageLive.h`, `.mm`, `StageLivePath.h`, `StageLiveView.h`, `.cpp`; `LIVEROOM_STAGE_LIVE` and Filament in `CMakeLists.txt`; `third_party/filament` (not in git); `Tests/stage_live*` | **Removed, `85c396e`.** `Tests/stage_live_instruments.py` stays: it tests the still live room. `third_party/filament` is no longer on the Mac's disk |
| Camera, pointing by rays, pedal labels | `Source/StageCamera.*`, `StageScene.*`, `StageLabels.*`, `StageSceneTest.cpp`; `Tests/stage_scene.py`, `Tests/fixtures/stage_pedal_words.json` | **Removed, `85c396e`** |
| The Stage's knob and lamp calls | `beginControl` to `pedalLamp` in `Engine.h`, `Source/PluginPedals.*`, `Tests/stage_pedals.py`, `Tests/plugin_pedals.py`. Only the Stage, the app's lamp timer and the tests call them today. The architect's plan (`docs/stage-photoreal-plan.md` section 10) keeps them for the phones, which do not use them yet: **keep until plugin-host and companion-sync have said** | **Removed, `762ffcf`.** Plugin-host confirmed first that nothing built since 2026-12-10 calls them; the phone's pages set a plugin with `param` and never used them (checked on the three plugins' pages before and after). Edit > Undo on the Stage now takes back a move to another place or a change of an instrument's picture or amp picture, and its help line no longer names a pedal's knob. `docs/plugin-pedals.md` stays |
| The drawn pedals and turning knobs | `art/rig_pictures.py`, `room_file.py`, `live_export.py`, `export_probe.py`; `build-art/live`, `rig-mockup`. **Not** `art/pedals.py`, `pedal_shapes.py`, `amps.py`, `amp_shapes.py`: the gear in the room picture is made with them (`lookdev.py` imports them) | **Removed** (stage-artist, 2026-12-15; `docs/cleanup-old-stage.md` section 0). `build-art/live` and `rig-mockup` are no longer on the Mac's disk |
| Players' views | The per-place cameras in `art/stage_views.py` and `art/stage/study.json`, all but the home view | **`art/stage_views.py` removed** (stage-artist, 2026-12-15). `study.json`'s five other views and one move stay as views of the look study (`art/stage_study.py` renders them when asked); nothing in the app or the catalogue uses them |
| The trial | `Source/PluginEmbedTrial.*`, every line marked EMBED TRIAL, once the real thing replaces it. `Tests/plugin_embed.py` becomes its test | **Not yet done.** The real thing (`Source/PluginScreen.*`) has replaced it; the trial, its test and the Stage from before revision S that only the trial keeps reachable (the old Add player sheet, the always-open Player settings) go in `docs/cleanup-old-stage.md` step 6 |
| Mockups | `Design/mockups/stage-views.html` and its builder stay as history; the drawn pedals of `rig-screen.html` are in git at e34f51c | Kept as history |

`docs/plugin-pedals.md` stays: it is what is known of these plugins, and the phone uses it.

### S13. What others must provide

**plugin-host, before building on it** (the display on and unlocked):
1. The plugins' file windows; and their menus in the right place when the plugin is drawn smaller. (Menus at full size: done.)
2. K and Page Up / Down while a plugin's field is in use. (Space and R: done.)
3. Six plugins with the display drawing: late blocks, with a busy plugin shown.
4. The picture and the plugin swapped in one frame, without a flash; the picture taken often enough to be right.
5. Superior Drummer drawn smaller: dragging kit pieces, knobs and grooves, not only a click. And first: its own Scale and Size (S2). Can Live Room set it, in which steps, and does it change the own window too?
6. Presets on the desktop: the menu's list, "edited", and whether the plugin's own window shows a preset we loaded.

**architect / engine:** Missing told apart from failed (S7); what each player lacks, asked from any tab (today `StagePanel::soundLine`, inside the Stage); `onPluginGoing` as a real part of the engine; S11's recommendation.
**stage-artist:** one home picture's layers for the eight places, whole at S8's sizes; the hit masks; each tag's point. No other camera.
**companion-sync:** the phone's preset command and the header's menu changing one plugin at once.
**qa-tester:** S5's table, each row with a real plugin; S7's table; the header at 1240 with three instruments; a Backspace in a plugin never offers Remove; Load it again brings the settings back, also after a second failure; **what the dry track of a guitar, bass or voice holds after a take with a failed plugin,** with the interface connected (S3.1; drums and keys over MIDI are done).
**beginner-advocate:** reviewed; S3.1 looked at again, the sign and M's place are from that second review (2026-12-10).

### S13.1 As built (2026-12-10)

Live Room's part is in `Source/PlayerScreen`, `PlayerNeeds` and `PluginPlace`, joined in `StagePanel` and `MainComponent`; checked by `Tests/stage_screen.py`. The plugin's own view comes from plugin-host behind `Source/PluginPlace.h`. Where it differs from the text above, or adds to it:

- **A chosen keyboard or drum kit that is not connected** counts in the line, the list and the sign as "to fix": the player is in the take and silent.
- **Amp shown** stands in Player settings under its own heading, **In the room**, since the Sound section has gone to the header.
- **A player still called what they play** ("Keys", on the keys) is named once: "Keys will not be recorded", not "Keys's keys".
- **Drums or keys without a plugin:** Source in Player settings has no orange dot. What they lack is the plugin.
- **A copy that cannot show a plugin in the window** says "Tone King Imperial MKII X opens in its own window.", with **Open its window**. It goes when plugin-host's part is in.

### S14. Decided by the owner (2026-12-10: yes to both)

1. **May the header change a player's Main mix level?** It bends "every setting has exactly one home" (2026-12-07). *Recommended: yes.* S3 has the version for no.
2. **Choosing a preset from the header.** It was decided against for stage 3; the phones can already do it. *Recommended: yes.*

---

## Revision R (2026-12-10): the live room, and turning a pedal's real knobs

*Stopped the same day and replaced by revision S. Still in force: R1 (the eight places).*

The Stage is a live 3D room drawn by an engine inside the app (`docs/stage-photoreal-plan.md` section 9). The owner saw the prototype on 2026-12-10 and said to go ahead: "I want the camera to move to the 'single member' view, not snap there. I want to be able to click a pedal on the board and have it come up so that the actual knobs can be turned without entering the plugin." And, the same day: "make sure when we move to the close up view we get the entire rig in the image and the drums should move to behind the kit". This revision designs that. Where R and Q differ, R wins; R15 lists what it replaces.

**Approved by the owner on 2026-12-10** ("Yes, build it"), with the five recommendations in R18. The same day two things were worked in: the pedals will carry the plugin's plain words, because the owner said ours do not look like the plugin's (R6), and the beginner-advocate's review (R17). **Design only: nothing here is built yet.**

Mockup: `Design/mockups/stage-views.html`: (a) the live room; (b) Yash's place with his entire rig; (c) the close-up of his Overdrive 1; (d) the busiest Nolly pedal, and the size at which the names switch from the pedal's to ours; (e) the Darkglass preamp in a 1240 x 660 window and larger; (f) states; (g) the move and its timing; (h) the safe area and the drummer's place. (b)'s picture is a stand-in cut from the approved live room, because the prototype's own view cuts the board off; every pedal seen from close by is a plain drawing of what the art will print and colour, not the art. Revision Q's mockup is in git history.

**Settled by the owner, not reopened:** eight places; a larger band plays on with the rest not in the room; the live room head-on at eye height; a click on a player moves the camera to their place; a floor player's view at eye height and holding their **entire rig**; the drummer's from **behind the kit**; a click on a pedal moves the camera down to it; set views and smooth moves only; plain functional words printed on the pedals as the plugin has them, and no maker's name, model name or logo; amp and board follow the plugin.

### R1. The eight places

Names from the art's table (`art/stage/study.json`), in strip order: **Front left, Back left, Front middle left, Drum riser, Front middle right, Back right, Middle right, Front right**. Q1's rules stand. The strip's exact order is worked out from the home view's tag points, as before. Orders of preference, proposed, with the three added places put in so that the band of eight lands as the approved picture has it:

| Player | Order |
|---|---|
| Guitarist | Front left, Front right, Middle right, Front middle right, Front middle left, Back right, Back left |
| Bassist | Back left, Middle right, Back right, Front right, Front left, Front middle left, Front middle right |
| Keyboard player | Back right, Back left, Middle right, Front right, Front left, Front middle right, Front middle left |
| Singer | Front middle left, Front middle right, Middle right, Front right, Front left, Back right, Back left |

### R2. Three levels

| Level | What it shows | How one gets there |
|---|---|---|
| **The live room** | The band | The app opens here |
| **A player's place** | One player's entire rig | Selecting them, any way (Q2) |
| **A pedal** (the close-up) | One pedal from above, its knobs turnable, its neighbours at either side | A click on a pedal, or on the **Pedals** tag, in that player's place |

Q2's rule gains one line: *while a pedal of the selected player is open, the room shows that pedal.* Selecting anyone else, opening Add player or Stands at, and anything that ends the pedal (R9) closes it. Nothing is saved: the app never opens on a pedal. Player settings stays as it is at every level; its Plugin and Preset rows are useful beside a pedal.

**Every view fills the room area.** There is no safe frame with blurred margins any more: the camera widens until what must be seen is inside the safe area (plan 9.4).

### R3. What a player's view holds, and the safe area

**The entire rig, always whole:** the live instrument on its stand (and a second on its stand), the amp, the **complete pedalboard**, and their microphone. Nothing of it may be cut by the picture's edge, covered by the interface or hidden behind another place's gear. The prototype's guitar view is therefore wrong: it cuts the board off at the bottom.

- **A floor player:** at eye height (1.5 m), looking down enough to hold the board. Framed for the largest item each of their spots can hold, so a change of plugin never moves the camera. A microphone, stand or keyboard that they do not have is not framed for; adding or removing one moves the camera (a short move, R4).
- **The drummer: from behind the kit.** The camera stands behind the stool, on the line through the kit, and looks over the stool and the kit into the room, with the band beyond. The whole kit, the stool's seat and the drummer's microphone are inside the safe area; the overhead microphones' stands and the stool's foot may leave the frame. This replaces the view over the drummer's shoulder everywhere. Starting point, worked out from the study's sizes and not rendered: x 0, y 8.1, 1.7 m above the floor, pitch about 24 degrees down, 19 to 25 mm by window shape.

**The safe area** is the room area less what the interface covers. The insets are the same points at every size and at all three levels: **44 at the top** (the heading and the plugin window button, 8 + 26, and 10 of air), **36 at the bottom** (the Pedals tag or a message, 22 to 26), **16 at each side**. The room area is the room column above the band strip: window height less 90 for the toolbars and help line, less 128 for the strip (an entry of three instruments with its spare line). The band strip is under the picture, never over it.

| Window | Player settings | Room area | Safe area (x, y, w, h) | As fractions: top, bottom, each side |
|---|---|---|---|---|
| 1240 x 660 (smallest) | open, 380 | 860 x 442 | 16, 44, 828 x 362 | .100, .081, .019 |
| 1240 x 660 | open, 300 | 940 x 442 | 16, 44, 908 x 362 | .100, .081, .017 |
| 1240 x 760 | open, 300 | 940 x 542 | 16, 44, 908 x 462 | .081, .066, .017 |
| 1440 x 900 | open, 300 | 1140 x 682 | 16, 44, 1108 x 602 | .065, .053, .014 |
| 1920 x 1080 | open, 300 | 1620 x 862 | 16, 44, 1588 x 782 | .051, .042, .010 |
| 2560 x 1440 | open, 300 | 2260 x 1222 | 16, 44, 2228 x 1142 | .036, .029, .007 |
| 1240 x 660, live room | closed | 1240 x 442 | 16, 44, 1208 x 362 | .100, .081, .013 |
| 1440 x 900, live room | closed | 1440 x 682 | 16, 44, 1408 x 602 | .065, .053, .011 |

The points are the rule; the fractions are for the art's check. In a player's view Player settings is always open, so the closed rows concern only the live room. A strip taller than 128 (a player with four instruments) makes the room area shorter: the same insets apply, and the camera widens again.

**What may lie over the rig for a while:** the first-view hint (a second row, 40 to 66 from the top, up to 10 s, once per launch) and "Not being recorded" when it meets the heading (the same row). Neither ever covers the board. The other players' tags may lie over the floor, never over the viewed player's rig.

**How large the pedals are.** With the whole rig in frame the pedals get smaller than Q2 asked. Worked out for Front left, whose microphone stands behind and to the side of his guitar: a standard pedal is about 23 pt wide and 18 deep at 1440 x 900, and 14 by 8 at 1240 x 660 with Player settings at 380; without a microphone 31 by 31 and 19 by 16. So Q2's "at least 20 pt wide at the smallest" goes. Instead: **18 pt wide at 1440 x 900, 12 at the smallest window**, and **what is clicked is larger than what is drawn**: each pedal's click area is its whole share of the board (no gaps between pedals) and at least 20 pt tall, so a click anywhere on the board opens a pedal. The Pedals tag is the large target, and a wrong pedal is one click from the right one.

### R4. The move

| | |
|---|---|
| **What moves** | One real camera. 0.45 to 0.9 s by distance, eased in and out, level horizon; the aim stays on the gear it is going to (plan 9.4) |
| **Player to player** | Directly (it replaces Q8's way by the live room). Never through gear |
| **Down to a pedal** | The camera comes round to the player's side of the board on the way down. Seen from the room, the board runs right to left; from the player's side it runs **left to right in signal order**, guitar end first. The footswitch is nearest you, as it is for a player |
| **Pedal to pedal** | A slide along the board, 0.3 s. From any pedal to a far one (Home, End) at most 0.5 s |
| **Up again** | The same path back, to the same player's place |
| **A new click during a move** | Wins: the camera turns for the new target from where it is. Left or Right held down cuts |
| **Reduce motion** | A cut. Labels and tags are there in the first frame |
| **Player settings opening** | The room takes its new width in the click's frame and the move runs in it |

**Tags, labels and sharpness.** While sound is playing, a move is drawn at slightly lower quality and the picture sharpens when the camera has stopped.

| Moment | What happens over the picture |
|---|---|
| **The click** | The heading changes at once to where you are going. Tags, labels, outline, hint and hand fade out in 100 ms. The strip and Player settings change in the same frame |
| **While it moves** | Only the heading and the button at the right. No tag rides along: text that slides is not read, and it would be the only sharp thing on a plain picture |
| **The camera stops** | Tags or labels fade in over 120 ms, **at once. They do not wait for the sharp picture.** Knobs, switches and pedals answer from this moment |
| **The picture sharpens**, within about 500 ms | Nothing over the picture changes. Labels are placed from the camera's end position, not from a drawn frame, and the camera is the same before and after, so nothing may shift. If a click or a drag begins first, it is obeyed and the sharpening waits for the release |
| **While a knob is dragged** | The picture is the plain one, one frame per change; the label stays sharp. It sharpens after the release |

If a model is not loaded when the camera stops, it fades in when it is; its labels wait for it.

### R5. Finding out that a pedal can be clicked

With the whole board always in sight at a player's place, that is where it is shown. Three things, from always there to once:

1. **The Pedals tag**, always, centred under the board's near edge, 22 pt: **Pedals** turn their knobs ›. It is a button. A click goes to the first pedal in signal order that is on; if none is, to the first that has knobs. Never to the wah unless the wah is on. The same tag says when there is no sound (R9).
2. **The pedal under the pointer answers alone.** It gets a 1.5 pt light outline, not the whole board; the pointer is a pointing hand; a small tag over it says what it is and its state: **Overdrive 1** *on*. The help line says the rest.
3. **The pedals hint**, once per launch, the first time a player with pedals is shown: "This is Yash's place. Click a pedal to turn its knobs. Escape, or Live room at the top left, goes back." It has **its own count**: having seen Q11's hint at a singer's place does not use it up.

Also in the command menu: **Show pedals**. A lit lamp is on a lit pedal at every level. Nothing pulses or glows to attract. In the live room a click on a board goes to its player, as Q4 has it.

**A double-click on a pedal only goes down to it.** It does not open the plugin window: the first click has already started the camera, and the window would cover what one asked to see. The window opens from its button, Cmd Return and the command menu. (A double-click on the instrument or the amp opens it, as before.)

### R6. The close-up

**The picture.** The pedal from its player's side, nearly straight down, its knob end away from you. Its face fills the safe area's height less one row of values above it (24 pt), up to 5.5 pt per millimetre, so that a large window shows more neighbours and not a giant pedal. A neighbour shows at each side where the board has one (two thirds of a standard pedal in most windows; beside a double-width pedal at 1440 x 900 only its edge). Everything is in focus on the pedal's face and its neighbours' faces; only the floor may be soft.

**The pedal carries its own words** (owner, 2026-12-10: ours did not look like the plugin's). The art prints what the plugin prints, in plain type: the knobs' names, the switches' words, scale numbers, and a general pedal name (DRIVE, SMOOTH / SNAPPY, 0 to 10, OVERDRIVE 1). No maker's or model's name, no logo, no script hand copied. So a guitarist who knows the plugin knows this pedal. **Live Room adds only what a pedal cannot show: the values.**

**One rule for our words: a name of ours stands on the printed word and covers it. There are never two sets of words.**

| The printed name | What is drawn over the pedal |
|---|---|
| **Can be read** | Nothing on it. Only the value, in its own place |
| **Too small:** a printed capital under **7 pt** tall on screen | Our full name on every printed name of that pedal |
| **Cryptic, at any size:** a sign (low cut, high cut, bright), **FBK** (Feedback), **COMP** (Squeeze), **MODE** (Stereo mode) | Our full name on that one |
| **Hidden** by a knob from this camera | As cryptic. The art should leave none (R16) |

- **The size is judged once for the whole pedal,** from its smallest printed name at the camera's end position, so a pedal never has half its names ours for want of size. With the capitals R16 asks for (2.3 to 2.5 mm) every pedal is read as printed in every window, 1240 x 660 included (7.1 pt and up). As the art stood on 2026-12-10 (1.95 mm, the plugins' own proportion) the names would be ours at 1240 x 660 on every pedal but Nolly's Delay 2, and the pedal's own from 1240 x 760 up. The rule stays, for a smaller picture or a pedal to come.
- **LO MIDS / HI MIDS** count as readable. At the small size and in the help line they are Low mids, High mids.
- **The pedal's own name is printed large** (about 4 mm) and is read at every size, on the neighbours too. The overlay adds no name plates.
- A label that covers a printed word is at least as wide as the word and opaque (`#151515`), so that nothing shows through. 18 pt tall, 12 pt, 600, `--lr-text-1`. The values' plates cover nothing and keep `rgba(18,18,18,.86)`.

**Where the values stand.** The same place at every size, so nothing moves when the names switch. 12 pt, 400, `--lr-text-2`, tabular figures, on the same plate:

| Control | Its value |
|---|---|
| The upper row of knobs; a switch beside or between them | Above the pedal's far edge, over its own control |
| The lower row of knobs | Under the knob (under its name, where the name is printed below the knob) |
| A knob alone in its row | Beside its name, on the same line |
| The preamp's switches | Attack, Grunt: at the switch's right, level with it. The two "mids at": under their name |
| A switch with its positions printed (SMOOTH / SNAPPY, FAST / SLOW, NOTE / MS) | **On the chosen word**, covering it: the plate is what says which one is chosen |
| A footswitch | Under it: **On**, **Off**, **On, not heard** |

The value is the plugin's own text ("50 %", "2.75 kHz", "1/8D"), never ours, with one exception: the position in which an echo follows the song is called **Band tempo** (below).

**The pedal's likeness comes first** (owner, 2026-12-10). The art keeps the plugin's words where the plugin has them; where one of them is in the way, **our label gives way, never the print**. At rest a value that would touch a printed word it does not cover, a control or another label moves up to 12 pt sideways, then to the other side of its control or name; if no place is clear it is left out until its control is pointed at. The label of the control pointed at is always whole and drawn over whatever is there; a label under it steps aside. Built as `placeLabels` (`Source/StageLabels`). On the art's pedals of 2026-12-10 nothing has to be left out at any size.

**Clear of the knob.** A label keeps 4 pt from the furthest its knob's pointer reaches **at any setting and as seen from this camera**, not from where the pointer stands now (on the prototype's picture Tone King's pointers cross the labels above them). If the room above the pedal is too small for that, the pedal is drawn smaller, not the label moved.

**Pointed at, and in the hand:**

| | Name and value | The control |
|---|---|---|
| **Resting** | As above | |
| **Pointed at** (the control or its label) | The value's label also gives the full name, unless our name is already there: **Drive** 50 %. It goes to `--lr-bg-4` | A 1.5 pt `--lr-sel` ring. The pointer is the up-and-down drag cursor (a switch: the hand) |
| **Turning** | The same, with a 1 pt `--lr-sel` edge and a bright value | The same ring |

So the full name and value are always to be had, at every size. **Pointing at a label lights its control, and pointing at a control lights its label.** For a switch between knobs a 1 pt `--lr-sel` line joins the two while either is pointed at. The label is part of its control: dragging it turns the knob, so a small knob is never a small target.

**The help line keeps its sentence while a knob turns:** "***Drive, 50 %.*** How much grit the pedal adds." Only the value in it changes. (Elsewhere the line gives way to the value; here the person is learning what the knob does while turning it.)

**Worked cases** (drawn in the mockup): Tone King's Overdrive 1; Nolly's Delay 2, Overdrive 1 and Compressor; Darkglass's preamp, the hardest, whose eight knobs, four switches and two footswitches all have name and value at 1240 x 660. Beyond the mockup, **all 19 pedals with knobs, in the sizes and places of `art/pedal_shapes.py`** as it stood on 2026-12-10, were laid out with their longest values at four room sizes (860 x 442 to 1620 x 862) and checked by measured text (word widths of the print are estimated). With R16's requests applied, nothing touches: no label another label, a printed word it does not cover, a knob, a switch, a footswitch or a lamp. Without them six pedals have faults, the preamp and the three double-width delays at every size. The check is of a flat drawing, not of the camera's picture, and does not count the scale numbers (at 1240 x 660 Stereo mode comes against the 5 over Tone King's Feedback).

- **Time does two jobs.** The knob is printed TIME and is called **Time** in both. While Sync reads Ms or Free it shows milliseconds; otherwise a note ("1/8D") in 21 steps. The help line spells the note out: "***Time, 1/8D.*** How long until the echo: a dotted eighth note." D is dotted, T is triplet. (The first form of R changed the label to Note; with TIME printed on the pedal that would be a second name for one knob.)
- **Band tempo.** The plugins call one position of Sync Daw (Nolly), DAW (Tone King) and App (Darkglass). It means one thing: the echo follows the song's tempo in the toolbar, which Live Room gives to every plugin. It reads **Band tempo** on all three. Free and Tap keep their words. Nolly's Delay 1 has NOTE and MS printed at its switch; they stay, and the help line says the rest.
- **The read-out** shows what the echo runs on: the time or the note, and the tempo only while Sync reads Tap. It is a reading, not a control, and the overlay writes it: the art prints no words in it.
- **Tone King's Time R** while Stereo mode reads Single: a grey name without a value, and the knob still. Help: "Time R works when Stereo mode is Dual."
- **The tap footswitch** on the three delays is drawn as not available: a black cap (as Tone King's plugin draws it when it has no effect), a grey **Tap tempo** on its printed word, no hand. A click on it says, in the bottom band: "Tap works only in the plugin's window for now." [**Open plugin window**]. The toolbar's Tap is not offered as a way round: that it reaches the echo in Band tempo has not been tested.
- **The preamp's right footswitch** is BYPASS in the plugin, where on means the preamp is working. It reads **Preamp on / Preamp off**, and the art leaves BYPASS out. The left one is printed DISTORTION and reads On / Off. Which of the two preamps it is stands in the heading, in the plugin's own word (**Preamp · B7K**), not on the pedal.
- **The preamp's second EQ.** With EQ link and Distortion both off, the lower row and the two "mids at" switches set the plugin's second set, as the phone has it. The name does not change. The bottom band says: "With Distortion off, the preamp has its own Bass, Mids and Treble. You are turning those."
- **The wah** has no knob, footswitch or lamp. Its treadle is the control: drag it up towards **Toe** or down towards **Heel**, label **Position** 50 %. Its **On** or **Off** stands under the treadle, where every other pedal has it, and is a button (the plugin's switch is beside the pedal, not on it). Its auto-wah settings are in the plugin window; while auto-wah is on the help line says so.
- **Gain-reduction dots** on the compressors are meters nobody can read out: the art leaves them out.

**What the close-up does not show** is everything that is not on the pedal (tempo by hand, auto-wah, EQ link, preamp model, the amp's knobs): that is the plugin window.

**Open plugin window** stands at the top right, 8 in, a default button, 26 pt: the same words as in Player settings. Cmd Return and the command menu do the same. The close-up stays open under the window and the two follow each other.

### R7. Turning, switching, undoing

Gestures are the ones every fader and knob has (`02-direction.md` section 5), so nothing is learned twice.

| Action | Result |
|---|---|
| **Drag a knob or its label up or down** | Turns it. 200 pt is the whole range. Sideways does nothing. The pointer is hidden while dragging and comes back where it was |
| **Shift** while dragging | Fine: one tenth |
| **Scroll** over a knob | Nothing, until that knob has been clicked or has the focus; then it turns, 2% a notch (Shift: fine). Scrolling a page habitually must not change a sound |
| **Double-click** a knob or label | The plugin's own default (question 3 to plugin-host, R16) |
| **Escape while dragging** | Puts the knob back to where the drag began, and stays here |
| **Click a switch** (toggle) or its label | The next position; a click on a printed position goes to that one |
| **Click a footswitch** or its word | On or off. The lamp lights at once |
| **Drag the wah's treadle** | Moves it; it stays where it is left |
| **Click a neighbour** | Goes to that pedal |
| **Click or double-click the pedal's bare face, the board or the floor** | Nothing. A near miss between knobs must not throw anyone out |
| **Right-click** | The command menu: Open plugin window, Show pedals (in a player's place), and the player's own commands |
| **Cmd Z** | Takes back the last turn or press, while nothing else has changed that control since: **Undo Drive**, **Undo Overdrive 1 on/off**, **Undo Sync**. One list with moves between places; no redo, as today |

**Turning a knob on a pedal that is off** works: one sets a pedal before stepping on it. With the first turn the bottom band says **"Overdrive 1 is off, so you won't hear this yet."** [**Switch it on**], until the pedal is on or one leaves it. The preamp: "The preamp is off, so ...". The wah: "The wah is off, so ...".

Allowed while a take is recorded: it is playing, not setting up. What is heard is recorded in the wet track, as when a knob is turned on a phone.

**Someone else turns it.** A phone, the plugin window, a preset or a scene can change any control: the knob, label and lamp follow within a moment, without an effect. Of two hands on one knob, the last movement stays; the hand dragging here does not jump.

### R8. The way back, through three levels

**The heading is a path.** Same place, same height, always from the left. **The button with the chevron is always the way one level up;** there is only one.

| Level | Heading |
|---|---|
| Live room | None |
| A player's place | [‹ Live room] › ▌Yash · Front left |
| A pedal | Live room › [‹ ▌Yash · Front left] › **Overdrive 1** ▾ |

- **Live room** is always the first thing at the top left and always means the same. At a pedal it is quiet text (12 pt, `--lr-text-2`, no button face; a click still goes there), so that the eye finds Yash first.
- **The pedal's name is a small menu** of all the pedals in signal order, each with *on*, *off* or *on, not heard*, the open one marked. A click goes there. It is the quick way along a board of seven, and the only list of them with their names.
- The player's warning dot stays on their part. The name is cut at 160 pt, never the place or the pedal. In a player's place the whole heading goes back, as Q5 has it.

**Escape goes up one level at a time:** a menu or a drag first, then pedal, then player, then the live room. Other ways: the player's strip entry goes from a pedal to their place (it is the one case where clicking the selected entry does something); the Stage tab and Player settings' × go to the live room from anywhere, and the ×'s help line says so.

**The first close-up of a launch** has a hint in the bottom band, until the next click or key or for 10 s: "Drag a knob up or down to turn it. Escape goes back to Yash's place." **The wah has its own**, the first time it is opened: "Drag the pedal up towards Toe or down towards Heel."

### R9. When the plugin is loading, has failed, or changes

One rule: **the close-up is open only while there is a real plugin behind it.** It never shows a value that is not the plugin's.

| What happens | While at the player's place | While the pedal is open |
|---|---|---|
| **The plugin is loading** | The board of the chosen plugin is drawn, lamps dark. The tag: **Tone King Imperial MKII is loading** *it sounds as soon as it is ready*. A click on it or a pedal does nothing but say the same in the help line | Only when **the same plugin** loads again (a saved band is opened): the close-up **stays**. Values read "...", the footswitch's word is "Loading...", lamp dark, nothing turns. The band: "It sounds as soon as it is ready." When it is, the values come back. A drag in progress ends |
| **It could not be loaded** | The instrument is **silent** (the engine does not let the dry sound through), and that is what is said first. The tag: red dot, **Yash's electric is silent** *choose its plugin again* ›, for as long as it is so. Its help line gives the stored reason. A click on it, or on a pedal, does what the button does | The camera goes up, and for 6 s the top says: **"Yash's electric is silent: Tone King Imperial MKII could not be loaded."** [**Choose it again**] |
| **... and a take is being recorded** | Red dot, **"Yash's electric is silent in this take. Press Stop, then choose it again."** at the top until Stop. No button: a plugin cannot be chosen during a take. The tag: *choose its plugin again after Stop*, no chevron | The camera goes up; the same |
| **It is changed to another plugin** (Player settings, a phone, a scene) | Amp and board change in place, in one frame, when the new models are loaded (no fade of one amp through another) | The camera goes up, so the amp and board are seen to change. At the top for 6 s: "Yash's plugin was changed to Archetype Nolly X. These are its pedals." |
| **Its plugin is removed, or has no pedals** | No board, no tag | The camera goes up. "Yash's sound has no pedals now." |
| **Another of their instruments goes live** | The board becomes that instrument's | The camera goes up. "Yash's bass is live now. These are its pedals." (no pedals: the line above) |
| **The player is removed, or a scene leaves them out** | The live room | The live room |
| **One control is not found** (a plugin update) | | A grey name of ours on it, no value, and it does not turn. Help: "Live Room cannot reach this control in this version of the plugin. · Cmd Return: plugin window" |

**What "Choose it again" does:** loads the same plugin once more **with the settings it had**. Today there is no such way: choosing the same plugin in Player settings' menu while it is already chosen does nothing, and going by way of No plugin starts it with default settings (read in `ChannelControls`, `assignPlugin` and `clearPlugin`, not tried). It needs a small piece of the engine (R16) before the button may be drawn. Until then the button opens Player settings' Plugin menu.

**A row of pedals switched off.** Each plugin has a switch over all pedals before the amp, and one over those after it. With it off, none of them is heard whatever its own footswitch says. Then every lamp in that row is dark; a footswitch that is on reads **On, not heard**; and the bottom band says **"All the pedals before the amp are switched off together in the plugin."** [**Switch the row back on**]. ("after the amp"; Darkglass: "before the preamp", "after the cab".) Grey, not orange: somebody chose it. A press on the footswitch changes only that pedal. At the player's place the pointer tag reads "Overdrive 1 *on, not heard*".

**The bottom band holds one message,** the first of these that is true: "Not being recorded" (the row of values needs the top); loading; the row is off; the pedal is off and a knob was turned; Tap works only in the plugin's window (6 s, after a click); the preamp's second EQ; a hint. The row comes before the pedal because switching the pedal on would still make no sound.

### R10. Keys

| Key | At a pedal |
|---|---|
| **Left / Right** | The pedal before or after, in signal order; at the ends nothing. (At a player's place: the next player, as in Q9) |
| **Tab / Shift Tab** | Through the heading (Yash, the pedal's menu, Live room), the plugin window button, then the controls in reading order (upper row, between, lower row, footswitches), then the message's button. A focused control looks as if pointed at, with the 1 pt `--lr-sel` edge on its label |
| **Up / Down** | Turn the focused knob 1%, Shift 0.1%; a switch or note: one step |
| **Space or Return**, on a focused switch or footswitch | Press it |
| **Backspace**, on a focused knob | The plugin's default |
| **Escape** | Focus goes first, then up one level |
| **Cmd Return** | Plugin window |
| **Cmd Z** | Undo (R7) |

At a player's place Tab reaches the Pedals tag after the heading; Return on it goes down. With no control focused, Return, M and Delete mean what they do elsewhere on the Stage; with one focused they do not act on the player, so Backspace on a knob can never offer to remove anyone.

### R11. VoiceOver

- Arriving: "Showing Overdrive 1, Yash's pedals, 3 of 7. On." Back: "Showing Yash's place, Front left."
- The room's value: "Overdrive 1, Yash's pedals".
- A knob is a slider: "Drive, 50 %", always our full name, whatever is printed. A note is spoken in full: "Time, a dotted eighth note". A switch: "Sync, Band tempo, 2 of 3". A footswitch: "Overdrive 1, on", and with the row off "on, not heard". The wah: "Position, 50 %, heel to toe". The tap footswitch: "Tap tempo, not available here".
- The Pedals tag is a button: "Yash's pedals. Turn their knobs." The neighbours: "Compressor, off. Go to Compressor."
- A message in the band is spoken once when it comes. A value is spoken when a key changes it, not while another hand does.

### R12. Every visible word

Our names are the phone's words, so a knob has one name everywhere (R16 lists where the phone has to follow). **(?)** marks a sentence plugin-host must confirm against the plugin before it is shown; until then that control's help line has its name, value and actions only.

| Control | Our name | Help line's sentence |
|---|---|---|
| Compression (COMP) | **Squeeze** | Evens out loud and quiet notes. |
| Drive, Gain | as printed | How much grit the pedal adds. |
| Level, Volume (pedals) | as printed | How loud the sound leaves the pedal. |
| Level (Darkglass preamp) | **Level** | How loud the distorted sound is, before it is blended. **(?)** |
| Master (Darkglass preamp) | **Master** | How loud the whole preamp is. **(?)** |
| Tone | **Tone** | Darker to the left, brighter to the right. **(?)** |
| Bass, Treble, Low mids, High mids | as named | How much low end. / How much high end. / How much of the low middle. / How much of the high middle. |
| Low mids at, High mids at | as named | Which part of the low (high) middle the Low mids (High mids) knob changes. |
| Blend, Mix | as printed | How much of the effect is mixed with your untouched sound. |
| Time | **Time** | How long until the echo. With a note: How long until the echo: a dotted eighth note. |
| Feedback (FBK) | **Feedback** | How many times the echo repeats. |
| Mod, Tape mod | as printed | Makes the echoes waver. |
| Tape sat | **Tape sat** | Makes the echoes rougher, like old tape. |
| Low cut, High cut (signs) | as named | Takes low (high) sound out of the effect. |
| Decay (reverb) | **Decay** | How long the room rings. |
| Pre-delay | **Pre-delay** | A short gap before the reverb starts. |
| Rate, Depth | as printed | How fast it sways. / How far it sways. |
| Octave 1, Octave 2, Dry level | as printed | How loud this lower note is. / How loud your untouched sound is. |
| Sensitivity, Range, Attack, Decay (auto-wah) | as printed | How easily playing opens it. / How far it opens. / How fast it opens. / How fast it closes. |
| Attack (Darkglass preamp) | **Attack** | How much of the string's bite goes into the distortion: Boost for more, Cut for less. **(?)** |
| Grunt (Darkglass preamp) | **Grunt** | How much low end goes into the distortion: Boost for thicker, Cut for tighter. **(?)** |
| Attack (Nolly compressor) | **Attack** | Snappy lets the pick through before it squeezes; Smooth catches it sooner. **(?)** |
| Speed (Tone King compressor) | **Speed** | How quickly it lets go after a loud note. **(?)** |
| Bright (a sign) | **Bright** | Adds sparkle. |
| Sync | **Sync** | What the echo keeps time with. Band tempo: the song's tempo. / Free: the Time knob, in milliseconds. / Tap: the tempo tapped in the plugin's window. (Delay 1: Note: the song's tempo. Ms: the Time knob, in milliseconds.) |
| Ping pong | **Ping pong** | Echoes jump from side to side. |
| Stereo (chorus), Stereo mode (delay) | as named | Spreads it left and right. / Dual: left and right echo at their own times. |

| Notes, spelled out | |
|---|---|
| 1/1, 1/2, 1/4, 1/8, 1/16, 1/32, 1/64 | a whole note, a half note, a quarter note, an eighth note, a sixteenth note, a thirty-second note, a sixty-fourth note |
| ...D, ...T | a dotted eighth note; an eighth-note triplet |

| Where | Words |
|---|---|
| First view of a player with pedals | "This is Yash's place. Click a pedal to turn its knobs. Escape, or Live room at the top left, goes back." (No pedals: Q11's hint) |
| First close-up; the wah's | "Drag a knob up or down to turn it. Escape goes back to Yash's place." / "Drag the pedal up towards Toe or down towards Heel." |
| Pointer tag; the pedal menu | **Overdrive 1** on / off / on, not heard |
| Pedals tag | **Pedals** turn their knobs › (and R9's) |
| Command menu | Show pedals |
| Messages and their buttons | R6, R7, R9 |

**Help lines**

| Under the pointer | Help line |
|---|---|
| A pedal, at its player's place | ***Overdrive 1,*** one of Yash's pedals in Tone King Imperial MKII. It is on. · Click: go down to it and turn its knobs |
| The Pedals tag | ***Yash's pedals,*** in Tone King Imperial MKII. · Click: go down to them |
| The tag, plugin failed | ***Tone King Imperial MKII could not be loaded.*** *the stored reason* · Click: choose it again |
| A board in the live room | ***Yash's pedals.*** · Click: show Yash's place |
| A knob | ***Drive, 50 %.*** How much grit the pedal adds. · Drag up or down: turn · Shift: fine · Double-click: the plugin's default |
| A switch | ***Sync, Band tempo.*** What the echo keeps time with: the song's tempo. · Click: next position |
| A footswitch | ***Overdrive 1, on.*** · Click: switch it off |
| The tap footswitch | ***Tap tempo.*** Works only in the plugin's window for now. · Cmd Return: plugin window |
| A neighbour | ***Compressor.*** It is off. · Click or Left: go to it |
| The player in the heading, at a pedal | ***Yash's place.*** · Click or Escape: back up to it |
| Live room in the heading, at a pedal | ***Live room.*** · Click: back to the whole band |
| The pedal's name in the heading | ***Overdrive 1.*** · Click: all of Yash's pedals · Left and Right: the next one |
| The pedal's bare face | ***Overdrive 1.*** · Left and Right: the other pedals · Escape: back to Yash's place |
| Player settings' × | ***Close Player settings.*** · Click: close, and back to the live room |

### R13. Everything over the room moves into one overlay

Tags, heading, hint, offers, "Not being recorded", the drag tag and the Add player sheet are drawn in one transparent layer over the engine's view (plan 9.1 B). **No visible change is meant.** The plates are opaque enough to be read on any part of the room: 86% dark for labels, as here; 90% for tags, as before.

### R14. Nothing drawn that the engine cannot back

Every knob, switch, lamp, section switch and read-out above is a parameter confirmed with the plugins loaded (`docs/plugin-pedals.md` section 8), read and set by the calls proposed in plan 9.5. Q13's "pedals are never drawn on" is withdrawn: a lamp is lit when the pedal's switch and its row's switch are both on. Left out, because nothing backs them: the compressors' meter dots, typing a value (`02-direction.md`'s gesture; question 3), the tempo. The tap footswitch is there because the pedal has one, drawn as not available. **Choose it again** waits for its piece of the engine (R9). **Not confirmed, and so questions, not promises:** R16.

### R15. What R replaces in Q

| Q | Now |
|---|---|
| Q1, five places | Eight, named (R1) |
| Q2, views fitted by a safe frame; the riser's view over the shoulder; pedals at least 20 pt wide; "the board is a picture, not a control" | R3; behind the kit; R3's sizes; it is a control through the close-up |
| Q4, a click on the board opens the plugin window; so does a double-click | Both open the pedal (R5). On the instrument and the amp a double-click opens the window as before |
| Q5, the heading | A path (R8); it changes at the click |
| Q5, the first-view hint | New words, and a count of its own, when there are pedals (R5) |
| Q6, a click on the selected strip entry does nothing | From a pedal it goes to the player's place |
| Q7, 150 ms crossfades; no pedal drawn as on | A swap in one frame when loaded; lamps follow the plugin |
| Q8, push then dissolve; by way of the live room; the late view and "Loading Yash's place..." | A real move (R4) |
| Q9, Q10 | Added to by R10, R11 |
| Q11, the pedalboard's help line; Q13's last sentence; Q14's list for the stage-artist | R12; R14; R16 |

Everything else in Q stands: the one rule, the states, the offers, moving players, the strip, Stands at, the sheet, Q12's inventory.

### R16. What others must provide

**stage-artist**
1. Every place's camera holding the entire rig in R3's safe area at every row of its table, clear of other places' gear. Front left's own microphone stands behind his guitar, which is what makes his rig wide and his pedals small: moving that spot nearer the guitar would help more than any camera.
2. The drummer's camera behind the kit, and a spot for the drummer's microphone (the study's riser has none).
3. The live room's camera too: in the approved picture the amps at Front left and Front right touch or cross the picture's edge.
4. Per pedal: a camera in the close-up's frame (R6), the board's neighbours at least a third in frame, all in focus, lit evenly from the camera's side.
5. **The lettering,** against `art/pedal_shapes.py` as it stood on 2026-12-10 (distances in mm, y down from the far edge). All of it was laid out and checked together (R6).
   - Knob and switch names with capitals of **2.4 on Nolly's pedals, 2.5 on Tone King's, 2.3 on Darkglass's** (now 1.95), except Tone King's delay, 2.35. They are then read in every window and our names are needed only for the cryptic ones.
   - 4.5 : 1 against the face as lit in the close-up. Every word clear of its knob and pointer at every setting, seen from the close-up's camera.
   - **Not printed,** because it would contradict or double what the overlay says: BYPASS (the preamp, Darkglass's delay), DAW, APP, words inside the read-outs, and the preamp's 500 | 1K | 250 and 1.5K | 3K | 750: they run into LO MIDS and TREBLE, and the value says it. Darkglass's delay may have ENGAGE, as the other two.
   - **Nolly's Delay 2:** the lower row's four names and signs above their knobs (13 from the knob's middle), not below; below, the High cut value meets Tap tempo in every window.
   - **Darkglass's delay:** SYNC and PING PONG above their switches (7.6), not beside; PING PONG runs into the Feedback knob.
   - **Darkglass's chorus:** STEREO below its switch, as it is now. **Nolly's compressor:** SMOOTH and SNAPPY starting 6.2 from the switch, as now.
   - **The pedal's name** a little lower on single pedals: Tone King's at 76 (now 73.5), Darkglass's at 69 (now 67). **Tone King's delay:** the two footswitches and their words 1.5 lower.
   - FEEDBACK rather than FBK on Nolly's Delay 1 if it fits; if not, ours covers it. OVERDRIVE 1, DELAY 1 without the hyphen, as the heading writes them.
6. **The switches' places** in `art/pedal_shapes.py` are right and replace what this section asked of `art/pedals.py`. The compressors' meter dots left out. The tap footswitch with a black cap on all three delays (now Tone King's only).
7. Per pedal, as data beside `controls.json`: each control's point and its highest reach; **each printed word's box** (names, and every printed position of a switch) and its capital height; the pedal's far edge; which controls form the upper and the lower row; the order along the board.
8. Click shapes: a pedal's whole share of the board at a player's place; knobs at least as large as their scale ring.

**architect / engine**
1. The camera's end position at the moment a move starts, and `onSettled` when the camera stops, before the sharpening; the picture must not shift by more than half a point when it sharpens.
2. The picture projected to points for the overlay (control points, the tag points), as a pure function.
3. The safe area in points, not fractions, if it can be: the insets do not grow with the window.
4. The widest lens allowed (24 mm in 9.4) is too long for the drummer at the smallest window: about 19 mm is needed by arithmetic.
5. The outline for one pedal, not the whole board.
6. A sharpening that waits while a knob is held.
7. **Load the failed plugin again with the settings it had** ("Choose it again", R9): the settings are still kept in `pendingState` after a failure; nothing loads them again today. Not while a take is recorded.
8. Whether a take keeps a dry track for an instrument whose plugin failed: if it does, the message during a take can say so, which is a comfort. Until it is known, nothing is promised.

9. **The change to the eight places** (`stage::eightPlaces()`, built and tested, not in use). In one step, when the old room picture goes:
   - `stage::plan()` returns the eight places. `Engine`'s code asks only `plan()`, `accepts`, `seat`, `check` and `move`, so **no rule in `Engine.cpp` changes** (read, not tried). Its comments do: "by the side they stood on" (`load`), the example ids (`Engine.h`, `Remote.cpp`).
   - The migration then follows Q1's decision: a band from before places, and one saved for another room, is seated by the orders (`Plan::seatsOldSessionsBySide` is false). The backup stays as it is. The new floor ids (l1 to r4) are none of the old ones, so a place in an old scene or a saved player is unknown and the order is used; d1 is the riser in both.
   - With it, or the app says wrong things: `StagePanel.cpp` (Stands at's one list; the words for kinds of place in Add player, the refusals and "not in the room"; the "not shown in the room" lines), `StageRoom.cpp` (offer words), `StageArt.cpp` (it refuses a catalogue of other places, so the pictures of the old room no longer load), `docs/protocol.md`'s ids, and `Tests/stage_places.py` parts 1 to 4, `strip.py`, `stage_photo.py`.

**plugin-host, questions**
1. The section switches may be set from the Stage (they are confirmed parameters; R9's button sets one). Does switching a row on change anything else in the plugin?
2. `beginControl` to `endControl` when the plugin is unloaded in the middle: the drag must end safely.
3. `getDefaultValue` for these plugins, so that a double-click means something; and whether text can be turned into a value, so that a typed value can come later. Neither is in 9.5's surface.
4. What the wah's treadle reads while auto-wah is on.
5. Every sentence marked **(?)** in R12: Darkglass's Level, Master, Attack and Grunt (the words the plugin reports for their positions do not follow one order, `docs/plugin-pedals.md` 8.2), Nolly's Attack, Tone King's Speed, and Tone on each pedal.
6. Which of the preamp's knobs are heard with Distortion off, and that its lower row sets the second set then.
7. The rest of R12's sentences against the plugins' manuals.
8. Whether the toolbar's Tap changes the echo while Sync is on Band tempo. Only when it has been tried may the tap footswitch's message mention it.

**companion-sync, mobile-app:** one parameter moved from the Stage and a phone at once (plan 9.5). **The phone's words to match** (`Assets/remote.html`):
- Sync's DAW and App become **Band tempo** on all three delays, in the slide switches and in Darkglass's little screen.
- Darkglass: Comp becomes **Squeeze**, Sens **Sensitivity**, Lo mids / Hi mids **Low mids** / **High mids**, Lo mids at / Hi mids at **Low mids at** / **High mids at**.
- The phone calls the synced time **Note** (Note L, Note R) and shows it beside Time. The phone has two controls there, the pedal one; they can stay, if the phone spells the note out as R12 does.
- Darkglass's Bypass caption becomes **Preamp on / Preamp off**.

**stage-artist, the room's file for pointing, labels and framing.** What `Source/StageScene` reads today, with the test's own room as the example (`Tests/stage_scene.py`, `room_file`): per place its spots, the **board's** among them, with position and turn; a floor outline; the one point its name tag hangs on. Per model: the box a view must keep whole (the kit's without its overheads' stands); simple shapes to click (box, capsule, cylinder), generous for thin things; for a board, each pedal's two sides on the deck in signal order; for each control, a shape named by pedal and control. Ids: the app's places are study.json's `place` (l1, r4), not its `id` (b1, m1).

**qa-tester:** labels never touch each other, the heading or the picture's edge, for every pedal of the three plugins at every row of R3's table; a drag ends when the plugin goes; Escape through all three levels; R9's table; Backspace on a focused knob never opens Remove.

### R17. The beginner-advocate's review (2026-12-10), and what came of it

| Finding | Now |
|---|---|
| Turning a knob on a pedal that is off does nothing one can hear | R7: a message with **Switch it on**. The tag goes to a pedal that is on, or has knobs; the wah has its own hint |
| The way up one level is not the thing that looks like a button | R8: the chevron is on the player; Live room is quiet; the ×'s help says where it goes |
| A failed plugin is said as a technical fact | R9: "silent" first, then what to do; a version for while a take is recorded |
| Daw, App, 1/8D | R6, R12: Band tempo; notes spelled out |
| "Pedals *plugin*" does not say what one can do; no list of the pedals | R5, R8 |
| Level and Master, Attack and Grunt sound alike | R12, with what plugin-host must confirm |
| The silent tap footswitch is a puzzle | R6: grey, black, and it answers a click |
| Help vanishes while turning; labels under pointers; which label is whose | R6 |
| "Switch them on" is unclear | R9: "Switch the row back on" |
| A double-click opens a window one did not ask for; a scroll turns a knob | R5, R7 |

**Changed a little on the way in, and why.** (1) During a take the failed plugin's message has no button, because the app does not let a plugin be chosen while recording; it says "Press Stop, then choose it again." (2) "Choose it again" needs a piece of the engine first, or it would lose the player's settings (R9). (3) Nolly's Delay 1 keeps its printed NOTE rather than Band tempo: the word is on the pedal, beside MS, and the help line says it is the song's tempo. (4) The knob stays **Time** when it shows a note, since the pedal says TIME.

**For the next review:** is the switch from printed names to ours noticed at all (only if the capitals stay small), are the preamp's two LO MIDS told apart by knob and switch, and is a plate on the chosen word (Smooth) understood as "this one"?

### R18. The owner's answers (2026-12-10)

All five recommendations were approved.

1. **The tap footswitch** does nothing in the first version and says so; it is made to work right after the knobs are.
2. **The wah's on and off** can be switched here. Since the beginner review it stands under the treadle, not on the name.
3. **A change of plugin while a pedal is open takes the camera up** to the player's place.
4. **The pedals are small at a player's place,** because the entire rig is in the picture. Accepted, with the Pedals tag and generous click areas, and the microphone's spot moved nearer the guitar.
5. **Values are always shown,** not only while turning.

---

## Revision Q (2026-12-09): a small room, and a view for each player

*Partly replaced by revision R (R15): the views' framing, the pedalboard, the heading, the move. Its mockup is in git history.*

The owner approved the new room's look on 2026-12-09 and said to start building. This revision is phase V1 of `docs/stage-photoreal-plan.md` section 8 (the architect's plan, commit 942d953), which is its basis. It designs the Stage for one small room with a **live room** view and **a view of each player's own rig**. Nothing here is built. Where it and revision P differ, Q wins; Q16 lists what P keeps. **Revised the same day** with the owner's answers and the beginner-advocate's review (Q18 lists what changed).

Mockup: `Design/mockups/stage-views.html` (built by `Design/mockups/src/build_stage_views.py`): (a) the live room, (b) guitar 1's view at eye height, (c) the move as a storyboard, (d) details. The pictures are renders, reduced: `Design/mockups/img/stage-q-home.jpg` from the approved `build-art/look/fix3/home/home_a.png`; `stage-q-guitar1-eye.jpg` from the study's `build-art/study/s2/p_guitar1.png` (the owner's choice of camera for a guitarist; an older look, before the pedalboards and the slate rugs); `stage-q-guitar1.jpg` from the approved close-up `build-art/look/fix3/close/c_guitar1_amp.png`, used only in (d) to show the board's help.

**Decided by the owner (binding).** One small room for 5 or 6 players (how many places it has is open again: Q1). The live room: head-on at eye height, centred on the kit on its riser, the band in a horseshoe, every player visible, nobody's gear hiding another's. Clicking a player moves the camera to that player's own view of their rig, as Superior Drummer shows the kit. Each guitar or bass player's amp and pedalboard follow their amp plugin (Nolly, Tone King, Darkglass) and swap when it changes; the board includes the after-amp pedals; no pedal is ever drawn as on (the engine cannot read that). Free places show bare floor; the house kit stays on the riser. The rugs (a Persian under the kit, matching slate-blue rugs under the two guitar places) are art, not interface: they never light, mark or offer anything.

**Decided by the owner later the same day:** the band's first move into this room seats them by the orders of preference, not by the side they stood on (Q1); the trade-offs of Q12 are accepted; a guitarist's own view is at eye height (Q2). **Still open:** how many places (Q1).

**Working assumptions** (the architect's recommendations, plan 8.7; to be confirmed by the owner, Q17): one click selects, moves the camera and opens Player settings, as one act; back by Live room, Escape or Player settings' ×, never by a click on bare floor in a player's view; dragging only in the live room, and a drop does not select; push, then dissolve; tags in the live room, a heading in a player's view; Stands at as one list; Left and Right step between players with the camera following.

### Q1. Places

**The drum riser and the floor places.** How many floor places is **open** (the owner asked why the number is limited at all; the coordinator is setting out the cost). The approved art (`art/stage/study.json`) has five, and the tables below use them, but no rule in this revision depends on the count: every rule is written for "the floor places". The riser takes a drummer and only a drummer. A floor place takes **anyone who is not a drummer** (guitarist, bassist, keyboard player, singer). A place no longer has a kind on screen: no "guitar and bass place", no "singer place".

| Study id | Architect's id | Name on screen | Where, in the live room | In the approved art |
|---|---|---|---|---|
| d1 | d1 | **Drum riser** | Centre, at the back | The kit |
| b1 | l1 | **Back left** | Left arm, beside the riser | Bass, 8x10 cab |
| g1 | l2 | **Front left** | Left arm, at the front | Strat, cream combo, board, slate rug |
| v1 | l3 | **Front middle** | At the very front, a little left of the line to the kit | Microphone |
| k1 | r1 | **Back right** | Right arm, beside the riser | Keyboard |
| g2 | r2 | **Front right** | Right arm, at the front | Les Paul, Nolly stack, board, slate rug |

Names say where a place is, never what it is for, because anyone may stand there. Left and right are **as you see the band in the live room** (from the open end of the horseshoe); Stands at's help says so once. "Middle", not "Centre" (the pan read-out). The beginner-advocate found "Middle left" read as the middle of the left arm, so v1 is **Front middle** (the name P14 had for the front row's middle). Code ids are the architect's and the stage-artist's to settle; the names above are what a person reads.

**More (or fewer) floor places** need no redesign: each is one row in the table, one view, one entry in each order. The strip, Stands at, the offers, tags, Tab order and VoiceOver all work from the list. **Names for added places** follow the same pattern: Back, Front or a row between ("Middle"), then left or right as seen in the live room. If a second place joins the front row's middle, the two read **Front middle left** and **Front middle right** (the one existing place's name gains a word; its id and everything else stay).

**Orders of preference** (where a newcomer stands). Each covers every floor place, so nobody falls back. Chosen so that the usual band lands exactly as the approved art shows it. For the art's five; an added place is put into each order where the owner and the stage-artist place it in the room:

| Player (by `Engine::stationKind`) | Order |
|---|---|
| Drummer | Drum riser |
| Guitarist | Front left, Front right, Front middle, Back right, Back left |
| Bassist | Back left, Back right, Front right, Front left, Front middle |
| Keyboard player | Back right, Back left, Front right, Front left, Front middle |
| Singer | Front middle, Front right, Front left, Back right, Back left |

**The band's first move into this room (owner, 2026-12-09): by the orders, not by side.** A band saved before places (the band's own session) is seated, in band order, by these orders of preference, so Yash takes Front left, John (bass) Back left and Mason the Drum riser, as the art shows. The side rule of P16 ("the side of the room they stood on") would have put John at Back right. **For the architect:** a change to the migration rule in `docs/architecture.md` 4.1 ("A band from before places"); the backup and everything else about the migration stay.

**Not in the room** is now: a player who arrives when every floor place is taken, and a second drummer. They play, hear and record as normal; Add player is never refused (P5, kept).

### Q2. The one rule: the view follows the selected player

> A player is selected: the room shows **their view**. Nobody is selected, or the selected player is not in the room: the **live room**. While a place is being chosen (the Add player sheet is open, the Stands at menu is open, or a player is being dragged): the live room.

Worked out from what the Stage already holds (selection, sheet, menu, drag); nothing is saved. The app opens on the live room with nobody selected and Player settings closed, as today.

**Every way of selecting moves the camera** to that player: their gear or tag in the room, their strip entry, Left or Right, a warning line, Add (to the newcomer), a selection carried over from the Mixes tab. One click is one act: the strip entry lights, Player settings opens and the picture starts to move in the same frame (Q8).

**What fills the Stage** is unchanged from P1: the room picture above the band strip, Player settings at the right when open. Each view is fitted to the room area by P1's rule (its own safe frame shown whole, centred across, spare height shared as the view's margins are; never cropped). P1's size table is worked out again by the stage-artist once the cameras are fixed.

**What a view is.** The live room is one fixed camera (the approved `home_a`). Each place has its own fixed camera onto that place's gear. **A floor place's camera is at eye height** (owner, 2026-12-09), standing in the room a couple of metres from the player's gear and looking at it, as the study's `p_guitar1`; the riser's looks from behind the stool, over it and the kit, into the room (owner, 2026-12-10; R3). The close-ups from above (`c_guitar1_amp`, `c_bass_rig`) were look tests, not views. A place's view exists whether or not anyone stands there, and is shown only through a player. Other players' gear in frame is drawn as it is, from that view's own pictures (plan 8.2); a free neighbour is bare floor.

**The pedalboard at eye height.** No eye-height picture has a board yet (`p_guitar1` was rendered before the boards), so this is worked out, not seen: from `p_guitar1`'s camera (1.5 m up, 24 mm) the board lies about 1.6 m away, and a pedal about 7 cm wide comes out at about 30 pt in a 1440 window with Player settings open and about 20 pt at the smallest (1240 x 660, Player settings at 380), foreshortened to about two thirds in depth. That is enough to tell the pedals apart by colour, shape and count, and too small for their knobs, which is right: the board is a picture of what is in the plugin, not a control. In the close-up they were 60 to 80 pt. Requirements for the stage-artist: in its own place's view the board is wholly visible, not behind another place's gear (in `p_guitar1` the Front middle microphone stands in the right foreground), and each pedal is at least 20 pt wide at the smallest room area. To be checked on the first eye-height render with a board.

### Q3. The states

| State | The room shows | Player settings | Over the picture |
|---|---|---|---|
| **Live room**, nobody selected (the app opens here) | The live room | Closed | A name tag for every player in the room, and an **offer pill on every free place** (Q4) |
| **A player's view** | That player's view | Open on them | The heading (Q5) at the top left; tags on the other players in frame |
| **Choosing a place: the Add player sheet** | The live room (the camera goes back while the sheet opens) | As it was; the sheet stands to the far side (P16) | Tags; every free place that would take the new player shows its floor patch, the one they will get with the 2 pt `--lr-sel` edge and their name in the offer pill (P4, kept) |
| **Choosing a place: Stands at's menu** | The live room | Open, with the menu | Tags; the place under the highlighted row lights (patch and 2 pt edge), and on a swap row the other player's gear has the hover outline (P6, kept). The player's own place has the dashed edge. After a choice: the camera goes to the player at their new place. Escape or a click away: back to their view |
| **Dragging a player** | The live room (it only starts there) | As it was | P6's drag, kept: lit places, the floating tag with "→ Front right" or "⇄ Swap with Lee" |
| **A player who is not in the room is selected** | The live room, with no outline anywhere | Open on them: Stands at reads **Not in the room**, with its grey line under it | Tags of the others. No heading: there is no view of them to name |
| **Empty band** | The live room: the house kit on the riser, bare floor and rugs | Closed | Every place shows its offer pill, at full contrast (Q4); the strip holds "No players yet" (P9) |
| **First run** | The same as the empty band: nothing else is shown on a first run (there is no first-run guide; `docs/stage3-plan.md`). After the first **Add**, the camera goes to the newcomer's rig: their first sight of themselves in the room | Opens on the newcomer | The first-view hint (Q5), once per launch |
| **While a take is recorded** | Any view: moving between views is allowed (only pictures change) | As usual | "Not being recorded" at the top of the room, every view (Q5). Add player is disabled, so free places offer nothing |

### Q4. What can be clicked

**In the live room**

| Action | Result |
|---|---|
| Click a player's gear | Selects that player and that instrument (the amp or pedalboard: the instrument it belongs to); the camera goes to their view; Player settings opens |
| Click a player's name tag | The same, selecting their live instrument |
| Double-click a player's instrument, amp or pedalboard | Opens its plugin window (with no plugin: Player settings' Plugin menu, as built). The first click has started the move; the window opens over it |
| Right-click gear or a tag | The short command menu at the pointer (Open plugin window; Drum pads..., Hi-hat pedal... for Superior Drummer; Save player or Save again; Remove...). **Changed:** it no longer selects, so the camera does not move under an open menu. Choosing a command acts on that player as today |
| Press and drag a player's gear or tag (4 pt) | Moves them (P6). The drop moves or swaps and **does not select**: the camera stays on the live room while the band is arranged |
| Press and drag the drummer | No drag starts (the riser is the only place for a kit). Help line: "The drum riser is the only place for a kit." |
| A free place, nobody selected | Its **offer pill** shows at its tag point, always: **+ Add a player here** (a floor place) or **+ Add a drummer here** (the riser, at the house kit). With no players or one, at full contrast (`--lr-bg-3` at 92%, `--lr-text-1`, 1 pt `--lr-line-soft`); with two or more, quiet (`--lr-bg-2` at 70%, `--lr-text-2`, no edge), so the band's tags stay first. Not shown while a player is selected, or while a place is being chosen (then the patches of P4 and P6 do the work) |
| Point at a free place | Its floor patch shows with its 1 pt edge, and its pill goes to full contrast. The help line says once, on every free floor place, that anyone but a drummer can stand there |
| Click a free place (patch, pill, or the house kit) | Opens Add player with that place chosen |
| Click bare floor, wall or ceiling | Deselects, if a player not in the room was selected, and closes Player settings; otherwise nothing |

The rugs are part of the floor here: a click on a free place's rug is a click on that place only where its floor patch is.

**In a player's view**

| Action | Result |
|---|---|
| Click the viewed player's instrument | Selects that instrument. The view stays |
| Click their amp | Selects the instrument it belongs to (the live one: the room shows the live instrument's amp, P7) |
| **Click their pedalboard** | **Opens the plugin window** of the instrument it belongs to, and selects that instrument (with no plugin window yet: loading, or failed, it does as a double-click does today: Player settings' Plugin menu). The pointer is a pointing hand over it |
| Click their microphone | Selects the microphone |
| Double-click any of their gear | Its plugin window (a microphone has none: nothing). On the board, the first click has already opened it |
| Right-click their gear | The command menu, as above |
| Click another player's gear or tag | Goes to that player (selects them; the camera moves) |
| **The heading**, anywhere on it: the Live room button, the name or the place | Back to the live room; deselects; Player settings closes |
| The **Stage** tab, while it is already the current tab (any view) | Back to the live room, the same way. A click on a tab that is already showing has no other meaning, and "the Stage" is what one expects to see |
| Click bare floor, wall, rug or a free neighbour's floor | **Nothing.** In a close-up most of the picture is floor and gear is thin, so a near miss must not throw the user out. The help line says how to get back |
| Press and drag anything | No drag. Help line: "Players are moved in the live room, or with Stands at." |

No free place is offered in a player's view.

**Why a single click on the board opens the plugin** (the beginner-advocate's finding: the pedals look stompable). Recommended over keeping it to a double-click: the board's only use is the pedals, and the pedals live in the plugin window, so the one thing a person can mean by clicking a pedal is "switch it"; a single click takes them straight there. Nothing is lost: selecting the instrument comes with it, and the amp, the guitar and Player settings still select. Only in the player's own view, where the board is large and the person is clearly looking at that player's gear; in the live room a click on the board goes to the player, like any of their gear (a second click there opens the plugin). The alternative, the double-click with a help line, leaves the most natural click doing nothing visible.

**Outlines** (P1's look, per view):

| | Live room | A player's view |
|---|---|---|
| Pointer over gear, a tag or a strip entry | 1 pt `--lr-text-2` round every item of that player | The same, for any player in frame (a strip entry of a player out of frame outlines nothing) |
| The selected player | (only while choosing a place) 1 pt `--lr-sel` round their gear | No outline: the view and the heading already say who |
| The selected instrument | 2 pt `--lr-sel` | **1 pt** `--lr-sel` round the instrument, and its amp and board when they are its own. 1 pt because in a close-up the gear is large; it is there so that with two guitars on stands one can see which Player settings is showing |

**Standby** stays out of the room (P8), in close-ups too: the amp and board drawn are the live instrument's, which is the cue. A ghosted guitar in a real-looking close-up reads as broken.

### Q5. Name tags and the heading

**Name tags** keep P2's look (identity stripe, name, warning dot; click selects; hover and selected states). Their positions come from each view's anchors (the stage-artist's, per view).
- **Live room:** every player in the room has a tag. A handful of tags fit easily; P2's floating tags and hand-set back-row rules go, unless the stage-artist's build check needs them.
- **A player's view:** the viewed player has **no tag** (the heading names them). Every other player whose gear is in frame keeps a tag, at that view's anchor for their place, so the cab at the edge of the frame has a name. A neighbour cut off by the frame keeps their tag if their anchor is inside the frame; otherwise no tag. A click on it goes to them.

**The heading** names whose view it is and is the visible way back. It sits over the picture's top left, 8 pt in from the top and left of the room area.

```
[ ‹ Live room ] ▌Yash  · Front left  •
```

- **Live room**: a default button (`--lr-h`, 22 pt) with a left chevron, the first thing in the heading. **The whole heading is one way back** (beginner-advocate): a click on the button, the name or the place goes to the live room; pointing anywhere on it lights the button's hover.
- Then, on one `--lr-bg-2` ground at 90% with a 1 pt `--lr-line` edge and radius `--lr-r` (as a tag, so it reads on wood and rug alike): the player's 3 pt identity stripe, their name (`--lr-fs-l`, 600, `--lr-text-1`), and the place (`--lr-fs-s`, `--lr-text-2`) after a dot.
- The tag's warning dot ends the heading, after the place, when the player has a warning line (orange, or red for a failed plugin), as their tag would have had. Nothing else: no instrument, no live light, no meter (the strip has those).
- 26 pt tall. The name is cut with "…" past 160 pt; the place is never cut (the longest, "Front middle", is short).
- It changes at the start of the new view's dissolve (Q8), when the new picture begins to show, so it never labels the wrong picture for long.

**The first-view hint.** The first time a player's view is shown after each launch, a pill stands 8 pt to the right of the heading, on `--lr-bg-3` at 92% with a 1 pt `--lr-line-soft` edge, `--lr-fs-s`, `--lr-text-1`, one full sentence: **"Showing Yash's place. Click Live room, top left, or press Escape to see the whole band."** Where the heading and the hint together would come within 16 pt of the room's right edge (the room column is 860 pt at the smallest window with Player settings open), the hint stands 6 pt under the heading instead, and "Not being recorded" goes under the hint. It goes at the next click or key anywhere, or after 10 s, and does not come back until the next launch (nothing stored). No pulse: a still sentence says more and needs no Reduce motion case. The help line says the same while the pointer is on the heading.

**"Not being recorded"** stays one sentence at the top centre of the room (P3). In a player's view, if it would come within 8 pt of the heading, it moves down to sit 8 pt under the heading, still centred. Checked at 1240 x 660 with Player settings at 380 (room column 860 pt).

The cameras must keep the top-left 360 x 44 pt of every place's view (at the smallest room area) and the hint's 520 x 26 pt beside it (about 760 pt across in all) clear of the viewed player's largest gear (the stage-artist's build check).

### Q6. The band strip

Unchanged from P3 (entries, widths, scrolling, heights, warning lines, the not-in-the-room divider), with three changes:
- **Order:** across the live room, left to right, whichever view is showing: for the art's five: Front left, Back left, Front middle, Drum riser, Back right, Front right (worked out from the home view's tag anchors, as P3 says). It never reorders when the camera moves.
- **A click on an entry** selects that player and the camera goes straight there, from the live room or from another player's view (no stop at the live room). A click on the entry already selected changes nothing; it is not a way back.
- **Warnings for players out of frame** are in the strip (and on the scroll button's dot), as P3 has them. In a player's view the tags no longer show every player's warning dot; the strip does.

### Q7. When something changes in the view you are looking at

| Change | In that player's view |
|---|---|
| **Their amp plugin changes** (Player settings, the phone, a scene) | The amp and pedalboard swap to the new plugin's (Nolly stack, Tone King combo, Darkglass cab with its board), drawn as soon as the plugin is chosen, not when it has loaded. The camera stays. The new picture crossfades in 150 ms (no fade with Reduce motion). Every view's safe frame holds the largest rig, so nothing is cropped |
| The plugin is loading, or could not be loaded | The chosen plugin's amp and board stay drawn; the heading's dot (and the strip line) says what is wrong |
| Their plugin is removed, or changed to one with no amp ("No amp" in Amp shown) | The amp and board go: bare floor where they stood. Amp shown reads **None** |
| **Amp shown** changes (Tone King colours; Matches the plugin / No amp) | The amp (and the board with it) swaps, as above |
| A plugin's own settings change (Nolly head or cab, Darkglass cab or pedal) | The amp follows, as built (`ampItemFor`) |
| **Another instrument goes live** | The amp and board become the new live instrument's; an acoustic with no amp plugin leaves bare floor |
| An instrument is added or removed | The picture is composed again (crossfade); the view stays |
| They move place (Stands at, an undo, a scene bringing them back) | The camera goes to their new place |
| They are removed, or a scene leaves them out | The live room; nobody selected |
| They become not in the room (only by another player's swap, which needs that player selected) | Not reachable from their own view |
| A plugin changes for **another player in frame** | Their gear swaps in this view the same way |

No pedal is ever drawn as on. The help line on a board says so (Q11).

### Q8. The move between views

Push, then dissolve (plan 8.3 C), built on the plain crossfade (8.3 A), which comes first and is the fallback.

| Moment | Time | What happens |
|---|---|---|
| Click | 0 | The selection changes at once: the strip entry lights, the old view's tags fade out over 100 ms, the new view is asked for. **Player settings opens first, and the room takes its new width in this same frame**: the picture on screen is fitted to the new room size by P1's rule (stretched until its sharp copy is ready, as on any resize) |
| Push | next frame to 300 ms | The picture, at its new size, is enlarged toward the clicked player's `focus` box, up to 1.5 times, eased out. **Nothing is resized during the push or the dissolve**; a window resize during a move ends it at once (jumps to the new view) |
| Dissolve | when the new view is ready, 180 ms | The heading changes (or appears), and the new view fades in, drawn from 1.06 times down to its true size |
| Settle | at the end | The new view's tags appear (no fade) |
| Late view | | If the new view is not ready when the push ends, the picture **eases back from 1.5 to 1.4 times over 400 ms and waits there**, so it is seen to be on its way rather than frozen; the dissolve starts from wherever it is. After 1 s the help line's message area says "Loading Yash's place..." Never blank, never a wrong picture, no spinner |

- **Back to the live room:** the reverse: the player's view shrinks a little while the live room (usually kept) fades in drawn enlarged about that place, and settles.
- **Player to player, the other in frame:** a push toward their `focus` box, then the dissolve.
- **Player to player, the other out of frame: by way of the live room.** The view pulls back into the live room (the reverse move, 220 ms: the player's view shrinks a little as the kept live room fades in), then the usual push toward the other player and the dissolve. About 0.7 s in all; it shows where in the room the other stands, which is the room's point. The heading names the new player from the moment the pull-back starts, so the name is never wrong. If the live room's picture is not kept (memory pressure, plan 8.2): a plain dissolve, with the heading changed at its start.
- **A new click during a move** wins: the move in flight jumps to its end and the new one starts. Left or Right held down cuts from view to view (no pull-back while a key repeats).
- **Reduce motion:** no push, no fade: the picture changes when the new view is ready.
- **Fallback:** if two scaled pictures cannot be drawn at about 50 frames a second at 2560 x 1440 on a Retina display, the push is dropped and the plain 180 ms crossfade remains.
- Allowed while a take is recorded.

### Q9. Keyboard

| Key | Live room | A player's view |
|---|---|---|
| Left / Right | Each starts from the end it moves away from: **Right selects the first player from the left**, **Left the first from the right**; the camera goes to them | Previous / next player in strip order; the camera follows. A player not in the room: the live room. At either end: stays |
| Up / Down | (nobody selected: nothing) | Previous / next instrument of that player; the view stays |
| Tab / Shift Tab, room focused | Through every place in strip order, free ones included (P11, as built) | The Live room button, then the other players in frame, left to right; then on to the strip |
| Return or Space on a focused place or button | An occupied place: select (the camera goes). A free place: Add player for it | Live room: back. Another player: go to them |
| Escape | A menu, sheet or drag first; then deselect a player not in the room | A menu first; then the first-view hint; then **the live room** (deselects) |
| Return, M, Delete, Cmd Return | As today: make the selected instrument live, mute it for everyone, Remove..., plugin window | The same |

No key moves a player between places (P11, kept).

### Q10. VoiceOver

- The room is a group, "Room", whose value is the view: "Live room" or "Yash's place, Front left".
- A change of view is announced once: "Showing Yash's place, Front left." / "Showing the live room."
- **Live room:** one button per place, in strip order (P16, kept). Occupied: "Yash, Front left. Electric, live. Acoustic, standby. Vocals, live. Warning: Vocals, no input chosen." Actions: Press (select; the room shows their place), Show menu described as "Move (Stands at)". Free floor place: "Front right, free. Anyone but a drummer can stand here. Add a player here." The riser: "Drum riser, free. A place for a drummer. Add a drummer here."
- **A player's view:** the button "Live room" (the heading); the first-view hint is read once after the announcement; the place itself, with the description above (Press does nothing more: they are selected; Show menu: Move); one button per other player in frame: "Lee, Front right. Go to Lee."
- The words are checked by test, as now. VoiceOver itself has still not been run.

### Q11. Every visible word

New or changed only; everything else is P's.

| Where | Words |
|---|---|
| Heading | **Live room** (button); *Name* · *Place*. The whole heading goes back to the live room |
| First-view hint (once per launch) | "Showing Yash's place. Click Live room, top left, or press Escape to see the whole band." |
| Loading message | "Loading Yash's place..." (after 1 s, help line message area) |
| Place names | Drum riser, Back left, Front left, Front middle, Back right, Front right (for the art's five; added places by Q1's pattern) |
| Stands at, help | "**Stands at.** Where *Name* stands in the room. Left and right are as you see the band in the live room. Only the picture: nothing about the sound changes. · Click: choose a place, or swap with someone" |
| Offer pills | **+ Add a player here** (every floor place); **+ Add a drummer here** (the riser) |
| Add player sheet's place line | **Stands at:** Front left · **Stands at:** Back right (the place you clicked) · Drummers stand at the drum riser, so Ben stands at the **Drum riser**. · The drum riser is for a drummer, so Ana stands at **Front middle**. · **Not in the room:** every place is taken. Ben still plays, hears and records as normal. · **Not in the room:** the drum riser is taken. Ben still plays, hears and records as normal. |
| Stands at menu | No title. One row per floor place in strip order, "free" or "*Name* · swap" at the right, the current one ticked. A drummer's menu has one row, Drum riser. A player not in the room: then a separator, **Not in the room** (ticked, not choosable), and the grey note line as P6 ("Lee will then be not in the room. Lee still plays and records as normal." / "Nothing about the sound changes.") |
| Not in the room (Player settings note, strip help) | "Every place is taken. Ben still plays, hears and records as normal." / "The drum riser is taken. Ben still plays, hears and records as normal." |
| Not shown in the room | "Not shown in the room: the drum riser shows only a kit and a microphone. It plays and records as normal." (a drummer's guitar or keyboard) · "Not shown in the room: a place shows a keyboard or a guitar with its amp, not both. It plays and records as normal." (a keyboard player's guitar, a guitarist's keyboard) · P16's "there are two guitar stands, and the live guitar always has one" and the microphone line stay |
| Amp shown, with no amp | **None** (grey, not a menu). Help: "This sound has no amp, so no amp stands at this place." Replaces "The room's amp" |
| Amp shown, help | "Which amp stands at this place, with its pedals. Only the picture; the sound is the plugin's. The room shows the amp of the instrument that is live." |
| Drag refusals | "The drum riser is for a drummer." · "The drum riser is the only place for a kit." |
| Add player sheet, second button | **Add, then another** (Shift Return; help: "Adds Yash and keeps this open for the next player. The room stays on the whole band."), recommended, Q17 |
| Stage tab (help, while current) | "Stage. · Click: the live room" |
| Close Player settings (help) | "Back to the live room, with nobody selected. · Escape" (was "Gives the room the whole width. ... A click on empty floor does the same", which is no longer true in a player's view) |

**Help lines** (P13's pattern):

| Under the pointer | Help line |
|---|---|
| Gear, live room | ***Yash's electric.*** Stands at Front left. · Click: show Yash's place and settings · Double-click: plugin window · Drag: move to another place |
| Tag, live room | ***Yash.*** Stands at Front left. *Warning, if any.* · Click: show Yash's place and settings · Drag: move to another place |
| The viewed player's instrument | ***Yash's electric,*** playing through Tone King Imperial MKII. · Click: select · Double-click: plugin window |
| Their amp | ***Yash's amp,*** for the electric (the live one). · Click: select the electric · Double-click: plugin window |
| Their pedalboard | ***Yash's pedals:*** a picture of the pedals in Tone King Imperial MKII. To turn them on or off, open the plugin. · Click: open the plugin window |
| Another player's gear or tag, in a view | ***Lee's guitar.*** Front right. · Click: go to Lee |
| Live room button | **Live room.** See the whole band. · Click · Escape |
| The heading (name or place) | ***Yash, Front left.*** The room is showing Yash's place. · Click or Escape: the live room |
| Bare floor, a player's view | **Yash's place.** · Live room or Escape: see the whole band |
| Bare floor, live room | **The room.** · Click a player to see their place (with a player not in the room selected: · Click: deselect) |
| Free place | ***Front right.*** Free. Anyone but a drummer can stand here. · Click: add a player here (the riser: ***Drum riser.*** Free: a place for a drummer. · Click: add a drummer here) |
| A press-drag in a player's view | Players are moved in the live room, or with Stands at. |

### Q12. Everything the Stage does today

Every function of today's Stage, Player settings, band strip and Add player sheet, found in `Source/StagePanel.cpp`, `Source/StageRoom.cpp`, `Source/MainComponent.cpp` (menus) and revision P. "Today" is the photoreal Stage as built in phase 2 (P16). The toolbar (Add player, scenes and setlist, click, tempo, time signature, Tap, beat lights, Song, Record take) is outside the room and does not change; it is listed once.

**Removed, by the owner's decisions:** the room's own gear at free places (house combos, empty keys stands, the second kit's throne; only the house kit stays), and "The room's amp" in Amp shown (a guitar with no amp stands with no amp; Amp shown reads None). Also gone with the 14-place room, not functions a person uses: the kinds of place, the singer's fallback to "Free places with a mic", the second kit, the keys places and the vocal booth as places.

**The room**

| Function | Today | Live room (new) | A player's view (new) | What changes, and why |
|---|---|---|---|---|
| Select a player | Click gear or tag | The same; the camera goes to their view | Click another player's gear or tag in frame, or their strip entry | The camera follows the selection (Q2) |
| Select an instrument | Click it in the room, or its strip row | Click it: goes to the player's view with it selected | Click it, its amp or board | None |
| Deselect, close Player settings | Player settings' ×, Escape, a click on bare floor | Bare floor still deselects (only matters for a player not in the room) | ×, Escape, the heading (button, name or place), a click on the current Stage tab. **Not** bare floor | Bare floor in a player's view is too easy to hit by mistake (Q4); more visible ways back instead |
| Open a plugin window | Double-click the instrument; Cmd Return; the command menu; Player settings' Window | The same | The same, also on the amp; **a single click on the pedalboard** | Easier: the board looks stompable, and its only use is in the plugin (Q4) |
| No plugin yet: double-click opens Plugin menu | Built | The same | The same | None |
| Command menu (Open plugin window, Drum pads..., Hi-hat pedal..., Save player / Save again, Remove...) | Right-click gear, tag or strip entry; it selects the player | The same menu; **it does not select** | The same menu (the player is already selected) | So the camera does not move under an open menu. Player settings no longer opens on a right-click in the live room |
| Move a player by dragging | Drag gear or tag onto a lit place | The same | **Not in a player's view** | The other places are out of frame. Stands at does it from there. One step more from a player's view |
| Drop selects the player | Built (Player settings opens on the drop) | **A drop does not select** | (no drag) | Otherwise the camera would leave after every drop while the band is arranged |
| The free-place offer | Point at a free place: house gear outlined and a pill "+ Add a guitarist or bassist here" | A pill on **every free place whenever nobody is selected** (quiet with two or more players, full when pointed at), with the floor patch on pointing; "+ Add a player here" (riser: "+ Add a drummer here") | None | House gear is gone, so bare floor alone could not be found after the first Add (beginner-advocate). One wording, since places have no kind |
| Add a player at a chosen place | Click a free place | The same | Not offered | None |
| Name tags | Every player in the room | The same | The others in frame; the viewed player is named by the heading | Q5 |
| Warning dot on a tag | Built | The same | On the heading for the viewed player; on tags of others in frame; out-of-frame players' warnings in the strip and on its scroll button | The room no longer shows every player's dot while in a view (accepted by the owner) |
| Outlines (hover, selection) | Built | The same | Hover; 1 pt round the selected instrument | Q4 |
| Pointing at a strip entry outlines that player's gear | Built | The same | Only if they are in frame | None that can be helped |
| "Not being recorded" | Top of the room | The same | The same, moved under the heading if they would meet | Q5 |
| Amp of the live instrument shown | Built | The same, now with its pedalboard | The same | The board is new art, following the plugin; never drawn on |
| Standby | Not shown in the room | The same | The same | Q4 |
| The tag's 1 s highlight when someone is seated ("now stands at") | Designed in P5; not built (P16) | The same | If it is the viewed player: the camera goes to their new place | None |
| Pictures follow every band change (crossfade 150 ms) | Built | The same | The same | Q7 |
| Keyboard focus on the room, Tab through places, Return / Space | Built | The same | Live room, then the others in frame | Q9 |
| VoiceOver: the room as a group of places | Built | The same | The view's elements | Q10 |

**The band strip**

| Function | Today | New | What changes |
|---|---|---|---|
| One entry per player in the order they stand; the not-in-the-room ones after a divider | Built | The same; order from the live room always | None |
| Click an entry's header: select the player; a row: select that instrument | Built | The same, and the camera goes to them | Q6 |
| Live light: make an instrument live | Built (refused while recording) | The same; in their view the amp swaps | None |
| M: mute for everyone (Opt-click: all) | Built | The same | None |
| Meters, clip lights (click to clear) | Built | The same | None |
| Mix link: open their mix on the Mixes tab | Built | The same | None |
| Warning lines (No input chosen, Electronic kit not chosen, device not connected, No sound chosen, Loading..., could not be loaded, not being recorded): a click opens the fix in Player settings | Built | The same; selecting moves the camera to them | None |
| No headphones chosen: opens their mix with Hears through | Built | The same | None |
| Muted in your mix: opens their mix | Built | The same | None |
| No mix of their own (past the eighth player) | Built | The same | None |
| Not in the room line: opens their settings with Stands at's menu open | Built | The same; the room shows the live room while the menu is open | None |
| Scrolling, the "‹ 3" / "3 ›" buttons with a warning dot, scroll to the selected entry | Built | The same | None |
| Help line per entry | Built | The same; "Click to open their settings" becomes "Click: show their place and settings" | Words |

**Player settings**

| Function | Today | New | What changes |
|---|---|---|---|
| Opens when a player is selected; ×, Escape | Built | The same; × and Escape also mean the live room | None |
| Rename the player | Name field | The same; the heading and tag follow | None |
| **Stands at**: move, or swap with someone | Menu of the places of their kind, "free" / "Name · swap", disabled rows with a reason, "Free places with a mic" for singers; the room lights the highlighted row | One list of the floor places (a drummer: the riser). No disabled rows and no singer part are left, since any non-drummer may stand at any floor place. The live room shows while the menu is open; after a choice the camera goes to the new place | Simpler. Nothing lost |
| Undo a move | Cmd Z on the Stage (Edit > Undo move *Name*), the last move only | The same. If the moved player is being viewed, the camera follows | None |
| "*Name* now stands at *Place*. · Cmd Z: undo" | Built | The same | None |
| Not in the room: the line and its note | Built | The same words without kinds (Q11) | Words |
| Instrument list: each row live / standby, click to switch | Built | The same | None |
| Add instrument or microphone (Microphone, Audio source, Electric guitar, Acoustic guitar, bass, keys, drums) | Built | The same; the new gear appears in their view | None |
| Instrument name | Built | The same | None |
| State (Live / Standby) | Built | The same | None |
| Input: Source (interface input or MIDI device, Choose later, All MIDI devices) | Built | The same | None |
| MIDI monitor... | Built | The same | None |
| Kit setup: Drum pads..., Hi-hat pedal... | Built | The same | None |
| Sound: Plugin; Window (Open plugin window); Preset (read only) | Built | The same; a change of plugin swaps the amp and board in view (Q7) | None |
| **Amp shown** (Matches the plugin / No amp; Tone King's four colours / No amp) | Built | The same choices; now also decides the pedalboard | None |
| Amp shown: "The room's amp" when the sound has no amp | Built | **Removed** (owner): reads **None** | Owner's decision |
| Not shown in the room (an instrument the place has no spot for) | Built | The same, reworded for places without kinds (Q11) | Words |
| Save player / Save again | Built | The same | None |
| Remove... (this instrument, or the whole player; asks; not while recording); Delete key | Built | The same. Removing the viewed player: the live room | None |

**The Add player sheet**

| Function | Today | New | What changes |
|---|---|---|---|
| Open it: toolbar's Add player, Shift Cmd N, File > Add player..., a free place, the empty band's button | Built | The same; the room goes to the live room while it is open | The camera leaves a player's view while the sheet is open, and comes back to the newcomer after Add |
| Saved players: add as saved; Forget (asks) | Built | The same; after adding, the camera goes to them | None |
| New player tiles (a click picks, a double-click adds at once) | Built | The same | None |
| Name, Input, Sound (Keys: Choose later and its sentence), Hears through, Show the code for their phone | Built | The same | None |
| The place line (a reading) | Built | The same, worded for places without kinds (Q11) | Words |
| Lit places while open | Built | The same | None |
| Add (Return), Cancel (Escape) | Built | The same; Add selects the newcomer, so the camera goes to them. New, recommended: **Add, then another** (Shift Return) adds and keeps the sheet open, the room staying on the whole band | Adding a whole band is no longer a round trip through each newcomer's view (beginner-advocate) |
| Not while recording | Add player disabled | The same | None |

**Elsewhere**

| Function | Today | New | What changes |
|---|---|---|---|
| The toolbar (Add player, scenes and setlist, Next, Update, Save as new, Click, tempo, time signature, Tap, beat lights, Song, Record take) | Built | Unchanged | None |
| Scene recall keeps everyone's place | Built | The same; the view stays on the selected player if they are still in the band, else the live room | None |
| The empty band: "No players yet", its sentence, Add player, "or click a place in the room", the audio device line | Built | The same; every place shows its offer pill at full contrast | More visible offers |
| Credits (Live Room > Credits...) | Built | Unchanged; fewer house items in it | None |
| Selection carried between the Stage and the Mixes tab | Built | The same; arriving on the Stage with a player selected shows their view (no move: a cut) | None |
| Keys on the Stage (Left / Right, Up / Down, Return, M, Delete, Cmd Return, Escape, Tab) | Built | Q9 | Left / Right now also move the camera; Escape from a view goes to the live room |
| Reduce motion | No crossfades | No push, no fade | None |

**Made harder, accepted by the owner (2026-12-09):** with a player selected, the live room cannot be seen at the same time as their Player settings (the strip carries everyone's status meanwhile); moving a player by dragging needs the live room first (Stands at works from anywhere); a right-click in the live room no longer opens Player settings; in a player's view, warnings of players out of frame are only in the strip.

### Q13. Nothing drawn that the engine cannot back

Every control above uses what is built: selection, `Engine::setStation` and its undo, `standAtIfFree`, `wouldStandAt`, `canSetStation`, the plugins' amp choices (`ampItemFor`), the command menu. New and Stage-only (no engine part): the view, the move, the heading, Live room. Needs the new table first (V2): the places, `takes`, the orders, the words without kinds. Needs art first: the views, the pedalboards per plugin, the floor patches in the live room (now required: a free place is bare floor and the patch is the only thing to point at). Pedals are never drawn on, and no control says a pedal is on or off.

### Q14. What phase V2 to V4 need from others

- **stage-artist:** a camera per place (floor places at eye height, as `p_guitar1`; the riser from behind the kit, R3), keeping the heading's corner clear (Q5), the board wholly visible with pedals at least 20 pt wide at the smallest size (Q2) and few other places in frame; per view: tag anchors for the others in frame, `focus` boxes, safe frame; floor patches for every place in the live room; the riser's tag point in front of the riser.
- **architect / engine (V2):** the table with the names and orders of Q1, for however many places the owner settles; `accepts` for "riser: drummers; floor: everyone else"; the words without kinds; **the migration rule changed (owner, 2026-12-09):** a band saved before places is seated by the orders of preference, not by side (Q1), so the band lands as Yash at Front left, John at Back left, Mason on the riser; `Tests/stage_places.py` part 4 must print that.
- **qa-tester (V4):** `Tests/stage_views.py` as plan 8.5 lists it, plus: the heading against "Not being recorded" at 1240 x 660 with Player settings at 380; a right-click in the live room does not select; a drop does not select; the drummer starts no drag; Left / Right at the ends; the first-view hint once per launch and gone at the next click or key; the heading's name and the current Stage tab go to the live room; a single click on the board opens the plugin; the picture is never resized during a push; the late-view ease-back; offer pills on every free place with nobody selected, quiet with two or more players.
- **beginner-advocate:** reviewed 2026-12-09; its findings are folded in (Q18). For the final pass: whether the quiet pills read as available, not as clutter; whether the pull-back between players out of frame helps or slows; the single click on the board.

### Q15. Removed or replaced from revision P

| P | Now |
|---|---|
| P1's size table, "one fixed camera" | One table per view, from the stage-artist's cameras (Q2) |
| P1's clicks table | Q4 |
| P2's back-row floating tags and the 12-tag rules | A handful of tags; floating only if the build check needs it (Q5) |
| P4: house gear at free places, offers by kind | Only the house kit; one offer wording; floor patches (Q4) |
| P5: the orders, kinds in words, "every guitar and bass place is taken" | Q1, Q11 |
| P6: Stands at's menu by kind, "Free places with a mic", disabled rows; a drop selecting | One list (Q11, Q12); a drop does not select |
| P7: "None: the room's own amp is shown" / "The room's amp" | None (Q11) |
| P9: house gear at every place | The house kit, bare floor, every offer shown (Q3) |
| P16: migration by side | By the orders of preference (Q1, owner) |
| P11: keys and VoiceOver | Q9, Q10 |
| P14: the 14 place names | Q1 |
| P16: "Something at every occupied place" (the house item fallback) | Another model of the same kind, else nothing (plan 8.1) |

### Q16. What P keeps

P3 (the band strip) whole but for Q6; P2's tag look and clicks; P6's swap rules, the "now stands at" notice, undo and the drag's look; P7's spot rules (two guitar stands, one amp per player, the live instrument's amp, one mic); P8 (status in the strip, not the room); P9's strip empty state; P10 (Credits); P12 (removed from stage 3b); P13's help lines not replaced in Q11; P16's built behaviour except where Q changes it.

### Q17. Open for the owner

**Decided on 2026-12-09** (the owner's answers to the first version of this list): the band's first move is by the orders (Q1); the trade-offs are accepted (Q12); a guitarist's view is at eye height (Q2). The place names, orders and outline were not objected to and are kept as recommended, with Middle left renamed Front middle after the beginner-advocate's review.

1. **How many places.** *Open;* the coordinator is setting out the cost. Nothing in this design depends on the number (Q1).
2. **A single click on a player's pedalboard opens the plugin window**, in their own view (Q4). *Recommended,* because the pedals look stompable and switching them is all a click on them can mean. The alternative is a double-click, with the help line saying so.
3. **Add, then another** (Shift Return) in the Add player sheet: adds and keeps the sheet open, the room staying on the whole band, so a band can be added without a round trip through each newcomer's view. *Recommended.* It is one more button; plain Add still shows the newcomer.
4. **Offer pills on every free place whenever nobody is selected**, quiet once two or more players are in (Q4). *Recommended* (the beginner-advocate's finding: bare floor vanishes after the first Add).
5. **Between players who cannot see each other, the camera goes by way of the live room** (about 0.7 s, Q8). *Recommended,* as it shows where they stand; the alternative is a plain dissolve.
6. **A click on the Stage tab while it is showing goes to the live room** (Q4). *Recommended.*
7. **Front middle** for the front place left of the kit (was Middle left), and the naming pattern for added places (Q1). *Recommended.*
8. **The remaining working assumptions** (top of this revision): one click is select + camera + Player settings; Live room (the whole heading), Escape and × to go back, not bare floor; dragging only in the live room and no select on drop; push then dissolve; tags and the heading; one Stands at list; Left / Right with the camera; the 1 pt outline round the selected instrument. *Recommended as written.*

### Q18. What changed in this revision's second version (2026-12-09)

| From | Change |
|---|---|
| Owner | Place count open; every rule for "the floor places"; "six" gone from rules and tags (Q1, Q5, Q13, Q15) |
| Owner | The band's first move by the orders, not by side; a change to the migration rule for the architect (Q1, Q14) |
| Owner | Trade-offs accepted (Q12) |
| Owner | A floor place's view at eye height; the board's size at that height worked out, with requirements for the stage-artist (Q2); mockup (b) on `p_guitar1` |
| Beginner-advocate 1 | The board: a single click opens the plugin in the player's own view; the help line says it is a picture of the plugin's pedals and how to switch them; a pointing hand (Q4, Q11) |
| Beginner-advocate 2 | Offer pills on every free place whenever nobody is selected, quiet with two or more players; "Anyone but a drummer can stand here" on every free floor place (Q3, Q4, Q10, Q11) |
| Beginner-advocate 3 | The whole heading goes back; the current Stage tab goes back; the first-view hint as a full sentence by the heading, no pulse (Q4, Q5, Q11) |
| Beginner-advocate 4 | Middle left becomes Front middle; Stands at's help says left and right are as seen in the live room (Q1, Q11) |
| Beginner-advocate 5 | Out of frame: by way of the live room; the heading changes at the start of the dissolve (or of the pull-back); Player settings' resize happens before the push, never during it; a late view eases back to 1.4 times and says "Loading" after 1 s (Q5, Q8) |
| Beginner-advocate 6 | "a guitar rig" becomes "a guitar with its amp" (Q11, glossary) |
| Beginner-advocate 7 | Left / Right from nobody selected worded plainly (it already started from the end each key moves away from); Add, then another (Q9, Q11, Q12) |

---

## Revision P (2026-12-08): the photoreal Stage

The owner approved `docs/stage-photoreal-plan.md` and the room brief `Design/research/studio-live-rooms.md`, and decided (plan section 7): fixed places for players, with no free dragging; a player who does not fit is "not in the room" but plays and records as normal, and adding a player is never refused; the markers leave the floor for a strip under the room, with small name tags in the room; one amp per player, the one heard; recalling a scene does not move players; one camera; gear stays at empty places, as in a real room; the control-room desk is seen only as a reflection; the room is no longer dimmed.

This revision is phase 1 of the plan (6.1): the design. Nothing here is built. The engine part (stations, seating, `Engine::setStation`) is phase 2 and comes first, so no control below is drawn before the engine backs it.

**Words.** The plan's *station* is a **place** on screen ("Front left", "Drum riser"); its *spot* is never shown. A player's place is set in **Stands at**. A player with no place is **not in the room**. Code keeps `station`, `spot` and `stage::` names. The glossary has the words.

### P1. The room

**What fills the Stage.** Under the toolbar, from left to right: the room column, then Player settings when open (unchanged, section 5). The room column holds, top to bottom: the **room picture** (all the height that is left) and the **band strip** (P3). The picture is shown as rendered: no colour or brightness change, no gear tone, no fade over its top and sides. The constants that dimmed it (`roomColour`, `roomBrightness`, `gearTone`) go.

**How it fits any window.** The picture is one fixed camera's view, rendered with margin around a *safe frame* that holds every place with its largest gear (plan 2.3: master 6000 x 3600 px, safe frame 3840 x 2160 px inside it, 1080 px of margin left and right, 864 above, 576 below).

1. The safe frame is always shown whole, as large as the room area allows: scale = the smaller of (area width / 3840) and (area height / 2160).
2. It is centred across. Up and down, the spare height is shared as the master's margins are, 60% above and 40% below, so ceiling and near floor run out together.
3. The rest of the area shows the master's margin (side walls, ceiling, near floor). Where the margin runs out, the picture fades into `--lr-bg-0` over 64 pt. Nothing else is drawn there.
4. Nobody is ever cropped, and nothing moves relative to the room when the window changes shape: everything scales together. While a window is being resized, the last picture is stretched, and the sharp one replaces it about 150 ms after the resize stops (plan 3.1).

Worked out for the sizes in use (window height includes the 90 pt of chrome; a typical strip of 110 pt plus a 1 pt line):

| Window | Player settings | Room area | Safe frame shown | What the margin shows | Guitar on a front stand |
|---|---|---|---|---|---|
| 1240 x 660 (smallest) | open, 380 | 860 x 459 | 816 x 459 | a little side wall | about 102 pt tall |
| 1240 x 760 | open, 300 | 940 x 559 | 940 x 528 | a little ceiling and near floor | 117 pt |
| 1240 x 760 | closed | 1240 x 559 | 993 x 559 | side walls, 124 pt each side | 124 pt |
| 1440 x 900 | open, 300 | 1140 x 699 | 1140 x 641 | 35 pt of ceiling, 23 pt of near floor | 142 pt |
| 1440 x 900 | closed | 1440 x 699 | 1242 x 699 | side walls | 155 pt |
| 1920 x 1080 | open / closed | 1620 / 1920 x 879 | 1562 x 879 | side walls | 195 pt |
| 2560 x 1440 | open / closed | 2260 / 2560 x 1239 | 2202 x 1239 | side walls | 275 pt |

Outside these shapes the margin runs out and the fade shows: a very wide, short window (2560 x 760 with Player settings closed: the side walls fade into grey about 800 pt in from each edge) and a narrow, very tall one (1240 x 1440 with Player settings open at 380: the safe frame is 860 x 483 and about 200 pt of grey sits over the ceiling). Both are legal and look calm; neither crops anyone. At 2560 the picture is shown at 0.57 pt per rendered pixel, so it is sharp on a Retina display at every listed size (plan 2.3).

**Hovered and selected.** A player's gear is outlined by its real shape (from each item's mask, plan 3.2). The rest of the room does not change: no dimming, no spotlight, no floor ring.

| State | Outline |
|---|---|
| Pointer over a player's gear, their tag or their strip entry | 1 pt `--lr-text-2` around every item of that player's gear |
| Selected player | 1 pt `--lr-sel` at 50% around each item of their gear |
| Selected instrument | 2 pt `--lr-sel` around that instrument's item, and around the amp when the amp is that instrument's |
| Both | The selection outline wins; hover adds nothing |

The outline follows the whole shape, also where a nearer item hides part of it (a kit partly behind an amp is outlined through the amp), so a half-hidden instrument can still be found. Outlines are 2 pt at most: they mark, they do not decorate. There is no floor ring and no glow (the plan's floor patch is kept for offering places, P4).

**Clicks in the room** (replaces section 4.4's table):

| Action | Result |
|---|---|
| Click a player's gear or their name tag | Selects that player and that instrument (the amp selects the instrument it belongs to; a tag selects the player's live instrument). Player settings opens |
| Double-click a player's instrument | Opens its plugin window (as before) |
| Right-click a player's gear or tag | The short command menu (as before) |
| Drag a player's gear or tag | Moves them to another place (P6) |
| Click a free place | Opens Add player for that place (P4) |
| Click the room's own gear at a player's place (P4) | Selects that player, as their gear does |
| Click bare floor, wall or ceiling | Deselects and closes Player settings (as before) |

### P2. Name tags in the room

A **name tag** marks each player who is in the room. It is what tells you whose guitar is whose without pointing, and keeps a warning visible from the drum stool when that player's strip entry is scrolled away.

**What it shows.** The player's identity colour as a 3 pt stripe at the left, their name (`--lr-fs-s`, 600, `--lr-text-1`), and a 6 pt dot after the name only when that player has a warning line in the strip: orange, or red for a failed plugin (the worst of their lines). Nothing else: no live light, no meter, no M. Which instrument is live is a per-instrument fact and lives in the strip; one tag with one light could not say which. The tag is 18 pt tall, 6 pt padding, `--lr-bg-2` at 90%, radius `--lr-r`, 1 pt `--lr-line`, no shadow. It reads the same on a bright floor and a dark rug.

**Where it sits.** On the floor, centred under the place, just in front of the place's front-most item (its microphone, or the riser's front edge for the drum riser, or the booth window's sill for the booth): where a strip of tape with a name would be. The point is the place's `tagAnchor` in `stage.json`, written by the art script (plan 1.2) and fixed for the room. Tags never move with the band; only which ones show changes.

**How twelve tags never overlap.** The art script owns this, as a build check, not the app:
- It places every place's tag at the smallest room area (816 x 459 pt of safe frame, P1) with the tag at its widest (120 pt), and fails the build if any two tags would touch (4 pt gap) or a tag would cover more than 15% of any item's largest outline. A failing tag is moved along the floor (sideways first) in `room.json`.
- **The back row needs the fallback.** With the brief's camera, nearer gear hides the floor in front of several back places when it holds its largest items (worked out from the brief's numbers while drawing the mockup: Front right's amp hides the floor before Right wall; Right keys hides the riser's front edge; Left wall's amp the floor before the second kit; Right wall's amp the floor before Beside the drums). For such a place the tag stands just above its gear instead: centred over the place, 6 pt above the top of its largest item, with a 4 pt tick under its middle pointing down to the gear, so a floating tag reads as belonging to what is under it. The script decides per place, once, and fails the build if a floating tag would sit over a nearer place's gear (at that place's largest items). The mockup shows it at the Drum riser, Second kit, Right wall and Beside the drums.
- From that it writes each place's `tagWidth`: the widest a tag may be there without touching a neighbour's, at the smallest size (between 64 and 120 pt).
- The app draws the tag at its name's width, up to that place's limit scaled to the room's size. A longer name is cut with "…"; the help line and the strip carry it whole.
- Tags are drawn above the picture and above the outlines, nearest place last.
- **As built (stage-artist, 2026-12-09).** The tag anchors are placed and checked by `art/stage_catalogue.py` (job `tags`) on the real catalogue, at the smallest room area. Each tag sits in front of the item a taken place always shows (the kit, the keyboard, stand A, the mic), on the floor first, floating above that item where no floor position passes. A tag may lie over another place's gear only where that gear is farther from the camera than the tag's own item, never over nearer gear (every item a place may show counts, cue mixers included). It must be nearer its own item than any other place's gear that is not 1 m or more behind that item (`tags.rivalDepth`; gear further back reads as background), and cover at most 15% of its own items. Three places are set by hand in `room.json`, each with its reason: Front middle on the floor between its guitar and amp (crosses Front mic 2's stand), Right wall lower over its own guitar, and the booth inside its window. The table is `checks/tags.txt` beside the catalogue.

**Clicks.** As gear (P1): click selects, drag moves, right-click gives the command menu. The selected player's tag has `--lr-bg-5` and a 1 pt `--lr-sel` outline; a hovered tag `--lr-bg-4`.

A player who is not in the room has no tag. A free place has no tag (P4).

### P3. The band strip

The strip replaces the marker lane (section 4.3) and carries everything a marker carried.

**Where.** Under the room picture, across the room column's width (not under Player settings, which keeps its full height). A 1 pt `--lr-line` above it; background `--lr-bg-1`. The help line stays under everything.

**One row, in the order the players stand.** One entry per player, left to right in the order of their places across the picture (by the tag's x; equal x: the nearer place first). Players who are not in the room come last, after a 1 pt `--lr-line-soft` divider, in the order they were added. Entries never wrap to a second row.

**An entry** is the old marker, unchanged inside (sections 4.1 and 4.2), now standing in a row:
- Header (22 pt): 3 pt identity stripe down the whole left edge, name, and the **Mix** link at the right on a player with a mix of their own.
- Under the header, only when it applies: **No headphones chosen** (orange, a link to Hears through), **No mix of their own** (grey, no dot: a player past the eighth; help "Live Room can carry eight player mixes, and they are all taken. *Name* hears another player's mix or the Main mix."; beginner-advocate 2026-12-09), or **Not in the room** (P5, grey).
- One 26 pt row per instrument: live light, name, R (count-in and recording), M, meter, clip light.
- The warning lines under a row (17 pt): No input chosen, Electronic kit not chosen, device not connected, No sound chosen, Loading..., could not be loaded, not being recorded, and **Muted in your mix** (mute blue, underlined, a link to the player's mix; only on the player's own instrument in their own mix; only when no line above applies). Click behaviour as in 4.2.
- Selected entry: `--lr-bg-3` ground and a 1 pt `--lr-sel` outline; the selected instrument's row outlined, as before.

**Width.** As the marker rule: with *n* entries and the strip *L* pt wide inside 8 pt padding, every entry is (*L* - 8 x (*n* - 1)) / *n* wide, between 168 and 240. When *n* entries at 168 do not fit, they stay 168 and the strip scrolls sideways.

| Room column | Entries at once | 4 players | 8 players | 12 players |
|---|---|---|---|---|
| 860 (1240, Player settings 380) | 4 | 4 at 207 | 4 at 168, 4 scrolled | 4 at 168, 8 scrolled |
| 940 (1240, Player settings 300) | 5 | 4 at 225 | 5, 3 scrolled | 5, 7 scrolled |
| 1240 (1240, closed) | 7 | 4 at 240 | 7, 1 scrolled | 7, 5 scrolled |
| 1140 (1440, open) | 6 | 4 at 240 | 6, 2 scrolled | 6, 6 scrolled |
| 1620 (1920, open) | 9 | 4 at 240 | 8 at 196 | 9, 3 scrolled |
| 2260 (2560, open) | 12 | 4 at 240 | 8 at 240 | 12 at 181 |

**What gives way at 1240.** Nothing inside an entry is removed. Entries narrow to 168, the meter shrinks first (down to 36 pt), then the instrument and player names are cut with "…" (whole in the help line); then the strip scrolls. The type stays at its size.

**Scrolling.** Trackpad or Shift-scroll sideways; the strip snaps to an entry's left edge when it stops. When entries are hidden past an edge, a 28 pt button sits over that edge on a fade: "‹ 3" or "3 ›", the count of hidden entries, with a 6 pt orange (or red) dot when any hidden entry has a warning. A click scrolls by one strip's width. Selecting a player (in the room, by Left / Right, by Add player, by a warning) scrolls their entry into view. The name tags in the room show every in-room player's name and warning dot whether or not their entry is in view.

**Height.** The strip is as tall as its tallest entry plus 8 pt (4 above, 4 below), and always keeps room for one warning line more than the band needs now, so a warning that appears mid-song does not resize the room. It grows at once when a line would not fit (a warning is never hidden) and shrinks only when the band itself changes (a player or instrument added or removed), never when a warning clears. It is at most 40% of the room column's height; an entry taller than that (five instruments or more) scrolls up and down inside itself. Typical: a four-piece whose largest player has three instruments, 22 + 3 x 26 + 2 + 17 + 8 = 127 pt.

**Pointing and selecting link the two.** Pointing at an entry outlines that player's gear in the room (hover, P1); pointing at gear or a tag highlights the entry (`--lr-bg-3`). Clicking an entry's header selects the player; a row, that instrument. Entries cannot be dragged: their order follows where the players stand.

**Player settings** is unchanged: it opens when a player is selected (gear, tag, entry, Left / Right, Add player, a warning line) and closes with its ×, a click on bare floor and Escape. Opening and closing it changes the room column's width: the picture rescales (P1), the strip re-flows by the width rule, and the entry of the selected player stays in view.

**"Not being recorded"** (while a take is recorded and someone live is left out) stays where it was, one sentence at the top centre of the room picture, until Stop. The plan suggested the strip; at the top of the room it does not change the strip's height at the moment a take starts. It is the one thing drawn over the picture besides tags and outlines.

### P4. Empty places, and offering one

**What an empty place shows.** As in a real room, the room's own gear stays where it is when nobody stands there. The art adds a **house item** to the kit, keys and amp spots (plan 2.4's item-in-spot pictures, one more for each of those spots), drawn whenever the place's player does not fill that spot:

| Place | Its house gear (rendered plain: black, unbranded, no logos) |
|---|---|
| Drum riser | The house kit: a plain natural-wood kit with its throne. A drummer's kit replaces it |
| Second kit | Its rug, a throne and the overheads (the overheads are room dressing, brief 4.5). No second kit: two kits for a one-drummer band looks like a shop |
| Keys | An empty X stand and a stool |
| Guitar and bass places | The house amp: a small black combo, lower than any player's rig. No guitar stands (a stand comes with a player's guitar) and no mic stand |
| Front mics and the booth | Nothing beyond the fixed dressing: the cue mixer on its short stand marks the place. The booth's microphone stays, seen through its glass |

The rule is one sentence, so it also covers half-used places: **any spot the player does not fill shows its house item, if it has one.** A guitarist with no amp plugin, or on an acoustic, stands beside the house amp; a singer at a guitar place (the plan's fallback) uses its mic and leaves the house amp. Every place also keeps its fixed dressing (cue mixer on its stand, headphones on the hook), which is in the room picture itself (brief 4.9).

**How it reads as nobody's.** No name tag, no microphone, no instrument, and gear that is plainer and lower than the players'. For a four-piece the room then holds the band's gear at four places and, around it, a few black combos, two empty keys stands and a throne at the second kit: what a studio looks like before a session, not a showroom. Microphone stands at every free place were tried in the mockup and dropped: ten tall thin stands, several in the foreground, made the room read as cluttered and drew the eye from the band. The beginner-advocate should judge the rest at phase 2's first full render.

**Pointing at a free place offers it.** The place's floor patch (plan 3.3: a soft light patch on the floor where its gear would stand, one per place) shows, with a 1 pt edge in `--lr-text-1` at 85% so it reads on light wood and dark rugs alike (a light patch alone was invisible on the wood floor in the mockup), its house gear gets the hover outline, and an **offer** sits at its tag position: a pill in the tag's shape, `--lr-bg-3`, a plus icon and the words for the place's kind:

| Place | Offer |
|---|---|
| Drum riser, second kit | + Add a drummer here |
| Keys | + Add a keyboard player here |
| Guitar and bass places | + Add a guitarist or bassist here |
| Front mics, booth | + Add a singer here |

A click on the house gear, the patch or the offer opens the Add player sheet with that place chosen (P5). Nothing else in the room changes, and with the pointer elsewhere a free place shows only its gear: no patches, no pluses, no outlines. While a take is recorded Add player is disabled, so free places offer nothing and the help line says "Not while recording: press Stop first."

**When every free place shows.** While the Add player sheet is open, every free place of the kind chosen in the sheet shows its patch, and the one the player will take has the 2 pt `--lr-sel` edge, with its offer reading the player's name. While a player is dragged, the places that would take them show (P6).

### P5. Add player, and "not in the room"

**Seating.** After **Add**, the player takes the first free place of their kind in the room's order of preference (brief 4.3: drums d1, d2; keys k1, k2; guitar s3, s4, s1, s2, s5, s6; bass s4, s6, s2, s1, s3, s5 (owner, P15); singers v1, v2, v3, v4; a singer with no singer place free takes any free place with a microphone). Opened from a free place, the sheet's wish is that place; if the instrument chosen does not stand there, the player is seated by the order.

**What the sheet says.** One line at the bottom of the sheet's right column, above the footer, in `--lr-text-2`. It is a reading, not a control: Stands at in Player settings is the one home of where a player stands. It updates as the tiles and fields change:

| Case | Line |
|---|---|
| A free place by the order | **Stands at:** Front left |
| Opened from a free place that takes them | **Stands at:** Beside the drums (the place you clicked) |
| Opened from a place that does not take them | Beside the drums is for a guitarist or bassist, so Ana stands at **Right keys**. |
| Every place of their kind taken | **Not in the room:** every guitar and bass place is taken. Ben still plays, hears and records as normal. |

The "not in the room" line is `--lr-text-2` with no dot and no orange: it is how the room is, not a problem to fix. Add is never disabled by it. A saved player brought back takes their saved place if free, else the order (they are added at once, so there is no line to read; their tag or strip entry shows where they went).

**Not in the room, in the strip.** The entry stands after the divider at the strip's right end (P3) and has, under its header, one 19 pt line: **Not in the room** in `--lr-text-3`, no dot. The longer "Not in the room · plays as normal" was measured against the narrowest entry and does not fit (about 205 pt of text in the 149 pt an entry of 168 leaves), so the strip keeps the short form and the reassurance lives in Player settings, which stays on screen. Its help line: "**Not in the room.** Every guitar and bass place is taken, so Ben has no place in the room. He plays, hears and records as normal. · Click: open his settings (Stands at)". A click on the line selects Ben, which opens Player settings, and opens the Stands at menu there. The rest of the entry works as any other.

**In Player settings.** Stands at reads **Not in the room** in `--lr-text-2`, and under it, in `--lr-text-3`, always on screen while Ben is selected: "Every guitar and bass place is taken. Ben still plays, hears and records as normal." The menu offers every place of his kind (P6), each taken one as a swap.

**When a place comes free,** a player who is not in the room takes it at once (the earliest added first), by the plan's rule (1.4): their entry moves into place order and their tag and gear appear. The help line's message area says "Ben now stands at Front left.", and his tag takes the hover ground (`--lr-bg-4`) for about 1 s so the eye finds him (no highlight with Reduce motion). This is the only time a player moves without being moved, apart from changing kind (adding a guitar to a singer moves her to a guitar place; the message says so in the same words).

Kinds in words, used everywhere the place's kind is named: a **drum** place, a **keys** place, a **guitar and bass** place, a **singer** place.

### P6. Moving a player

Two ways, one result (`Engine::setStation`: move to a free place, or swap with the player there). Moving changes no sound, no mix and nothing on a phone, and is undoable (Cmd Z, "Undo move Yash"). It works while a take is recorded, since it is only the picture.

**Stands at** (Player settings, Player section, under Name): a menu button reading the place's name ("Front left"). Its menu:
- Title: "Guitar and bass places" (or Drum, Keys, Singer places).
- One row per place of that kind, in the room's order of preference: the place's name, and at the right in `--lr-text-3` either "free" or "*Lee* · swap". The current place is ticked.
- For a singer only, after a separator: "Free places with a mic", listing free drum, keys and guitar and bass places (only free ones: a guitarist cannot swap onto a singer place).
- For a player not in the room, the menu ends with a separator and **Not in the room**, ticked and not choosable (it is where they are, not a choice), then one grey line naming the player on the highlighted row: "Lee will then be not in the room. Lee still plays and records as normal." (with no swap row highlighted: "Nothing about the sound changes."). Choosing a taken place is the swap the plan allows.
- A place a swap would not allow (the other player could not stand at this player's place) is drawn disabled with the reason as its right-hand text: "Mason plays drums".
- **The room follows the menu** (beginner-advocate, 2026-12-08). While a row is highlighted, by pointer or arrow keys, that place lights in the room exactly as the drag target does: its floor patch with the 2 pt `--lr-sel` edge. On a swap row the other player's gear also gets the hover outline. The player's own place keeps its dashed edge while the menu is open. Nothing lights for a disabled row. The menu opens beside the room, so the lit place is in view.

**Dragging** is the quick way to the same thing.
- Press on a player's gear or tag and move 4 pt: the drag starts and the player is selected. The gear stays where it is (it is a rendered picture and would look wrong anywhere else), keeping its selection outline.
- A copy of their tag follows the pointer, lifted with the menu shadow.
- Every place that would take them shows its floor patch with its edge (free places, and taken places that can swap). Their own place's patch has a 1 pt dashed `--lr-sel` edge: where they are now.
- **Snap:** the target is the place whose patch is under the pointer; failing that, the accepting place whose tag anchor is nearest, within 60 pt. The target's patch brightens and its edge becomes 2 pt `--lr-sel`, and the tag under the pointer adds the result: "→ Front right" or "⇄ Swap with Lee". The player at the swap target gets the hover outline.
- **Drop** on a target: the move happens; the player's tag jumps to the new place at once, and the room's picture crossfades to the new one when it is ready (about 150 ms; no fade with Reduce motion).
- **Refused:** places of another kind, and swaps the other player could not make, show no patch. Over one, the floating tag shows only the name and the help line says why: "The drum riser is for a drummer." / "Mason plays drums: the drum riser and second kit are his places." A drop there, on bare floor, or Escape during the drag changes nothing.
- A player who is not in the room has no gear to drag; Stands at is their way in.
- An amp is not dragged on its own any more: it belongs to its place.

### P7. Instruments without a spot of their own

The plan's spot model decides what is drawn (plan 1.5). A place shows what it has spots for:

| A player who has | Drawn |
|---|---|
| A guitar or bass | On stand A; a second on stand B; with three or more, the live one is always drawn (on B if it is not one of the first two) |
| An amp plugin (Tone King, Archetype Nolly, Darkglass) | On the place's one amp spot: the amp of the **live** instrument. With nothing live, the first instrument that has an amp. No amp at all: the house amp (P4) |
| A microphone (a guitarist, keyboard player or drummer who sings) | On their place's mic spot |
| A second microphone | Not drawn (one mic spot per place) |
| A guitar, as a drummer or keyboard player; a keyboard, as a guitarist | Not drawn |
| An audio source (tablet, phone) | Never drawn; nothing is said, as today |

**Where "not drawn" is said.** Only in Player settings, on that instrument, as one grey line under its Instrument field: "Not shown in the room: there is no guitar stand at a drum place. It plays and records as normal." (wording of 2026-12-09) The strip says nothing (it is status, and the instrument plays as normal). Nothing in the room either.

**Amp shown** keeps its choices; its help gains: "The room shows the amp of the instrument that is live." For a guitar or bass with no amp plugin, Amp shown reads **None: the room's own amp is shown** (grey, not a menu: there is nothing to choose).

### P8. Standby, mute, recording and warnings in the room

**The room is a picture of the gear, the strip is the status.** So:

| State | In the room | In the strip |
|---|---|---|
| Standby | Nothing changes. A guitar on a stand looks the same whether it is live or not; a grey, see-through copy (plan 3.1, stage 3b) reads as a ghost in a real-looking room. The amp drawn is the live instrument's, which is the one true cue | Hollow live light, row dimmed, meter off (as before) |
| Muted for everyone | Nothing | M lit blue, name and meter at 45% |
| Muted in your mix | Nothing | Its mute-blue line |
| A warning | A dot on the player's tag | The orange or red line |
| Count-in, recording | Nothing yet. Phase 4 adds the "Recording" sign over the booth door, lit while a take is recorded (rendered off in the room picture, switched on by the engine; plan 2.5 step 2) | R blinking, then solid with the red wash, as before |
| A live player left out of a take | The one sentence at the top of the room (P3) | Their row's line |

This also saves the art a toned picture per item.

### P9. The empty band

With no players the room shows its house gear at every place, and the band strip holds the empty state instead of entries, so the room is not covered:

- The strip is 96 pt tall. At its left, aligned with the 8 pt padding: the title **No players yet**, one sentence, "Add each person in the band. Then choose the input they plug into and the sound they play through.", the button **Add player** (default style), and after it, in `--lr-text-3`, "or click a place in the room" (not in the plain room, which has no places to click).
- When the sound plays through the Mac's own speakers or nothing, the existing engine line follows on its own row, as now: "Sound plays through: MacBook Air Speakers. Change..." (orange text, the link opens Audio settings).
- Pointing at a place in the room offers it (P4).
- The toolbar's Add player is there too.

### P10. Credits

CC-BY assets must be credited where a user can find them (plan 2.10).

- **Where:** the app menu, **Live Room > Credits...**, between About Live Room and Settings... . The About window, when it exists, gains a "Credits..." button that opens the same window. No key.
- **The window:** a separate window (`.lr-window`), 520 x 560 pt, resizable taller, titled "Credits". Not modal; Escape or Cmd W closes it.
- **Contents,** read from `Assets/stage/credits.json` (written by the art script from `art/items.json`):
  - One sentence at the top: "The room and its gear are built from these free models and pictures. Thank you to the people who made them."
  - Sections **Instruments**, **Room**, as the file groups them. One row each: what it is in the app ("Electric guitar, sunburst"), then the work's title and its author, the licence as a link ("CC BY 4.0"), "Changed: black shells" when we changed it, and a "Source" link. Links open in the default browser.
  - A last line in `--lr-text-3`: "Everything else in the room was made for Live Room."
- Scrolls when long. Text can be selected and copied.

### P11. Keyboard and accessibility

| Key | On the Stage |
|---|---|
| Left / Right | Previous / next player, in strip order (players not in the room last). Unchanged otherwise |
| Up / Down | Previous / next instrument of that player (unchanged) |
| Tab / Shift Tab with the room focused | Step through the places in strip order, free places included. An occupied place gets the hover outline and a focus outline on its tag; a free place shows its patch and offer |
| Return or Space on a focused place | Occupied: select that player. Free: open Add player for that place |
| Escape | Closes a menu, sheet or drag first; then deselects (unchanged) |

Moving a player from the keyboard is Stands at: Tab to Player settings, Space opens the menu, arrows and Return choose. No extra key: a key that moves players would be one stray press from rearranging the room mid-song.

Focus order on the Stage: toolbar, room, band strip, Player settings.

**VoiceOver.** The room is a group, "Room", with one element per place, in strip order.
- Occupied: "Yash, Front left. Electric guitar, live. Acoustic guitar, standby. Vocals. Warning: no input chosen." Actions: Select, Open Player settings, Move (opens Stands at).
- Free: "Front right, free guitar and bass place. Add a player here." Action: Add player.
- Tags are not separate elements (they are the place's). Strip entries keep the marker's accessible text, plus "Not in the room" where it applies.

**Contrast.** Tags and offers sit on their own `--lr-bg-2` / `--lr-bg-3` ground at 90%, so their text keeps 4.6:1 or better over any part of the picture. Outlines are drawn in `--lr-sel` or `--lr-text-2` at 1 to 2 pt, visible on wood, rug and wall alike (seen in the proof, `build-art/proof/full/app/proof-1440-hover.png`).

**Reduce motion:** the picture changes without a crossfade; the strip scrolls without easing.

### P12. Removed from stage 3b

| Removed | Why | Now |
|---|---|---|
| Marker lanes on the floor, their width and lane rules, two and three lanes (4.3) | They covered up to half the room | The band strip (P3) |
| Leader lines from gear to marker | Nothing left to join: the strip is ordered as the room, and tags name the gear | Tags (P2); pointing at an entry outlines the gear |
| The rule that drew gear no lower than 12 px above the lanes, and the picture moving up when lanes rose | Gear is rendered where it stands and cannot be moved | The safe-frame rule (P1) |
| Room dimming (42% colour, 46% brightness), gear at 80%, the dark fade over top and sides | It worked against a real-looking room | The picture as rendered; a fade only where the margin runs out (P1) |
| Standby gear grey and see-through | A ghost in a real room | No change in the room (P8) |
| The floor ellipse for hover and selection | A flat shape on a perspective floor | Outlines from the masks (P1) |
| Free dragging of players and amps; sliding an amp along the wall; `Member::pos`, `ampX`, `ampSide` as positions | Fixed places (owner) | Stands at and snap-or-swap dragging (P6); old values carried by the engine (plan 1.8) |
| One amp per guitar or bass in the backline | One amp per player, the one heard (owner) | P7 |
| A scene recall moving players | Gear would hop about between songs (owner) | Players keep their places on recall; a player the scene brings in takes the scene's place if free (plan 1.8) |
| The room card covering the middle of the room when the band is empty | It hid the room | The empty state in the strip (P9) |

### P13. Help lines (added or changed)

| Control | Help line |
|---|---|
| Gear in the room | ***Name*'s *instrument*.** Stands at *place*. · Click: select · Double-click: plugin window · Drag: move to another place |
| Amp in the room | ***Name*'s amp,** for their *instrument* (the live one). · Click: select · Drag: move to another place |
| Name tag | ***Name*.** Stands at *place*. *Warning, if any.* · Click: select · Drag: move to another place |
| A free place | ***Place*.** Free *kind* place. · Click: add a player here |
| House gear at a player's place | ***Name*'s place, *place*.** The room's own *amp / stand*. · Click: select *Name* |
| Bare floor | **The room.** · Click: deselect |
| While dragging | **Move *Name*.** Drop on a lit place. · → *Place* / ⇄ Swap with *Other* / *the refusal* · Escape: cancel |
| Strip scroll button | **3 more players.** *One has a warning.* · Click: scroll · Shift-scroll: scroll |
| Not in the room (strip line) | **Not in the room.** Every *kind* place is taken, so *Name* has no place in the room. *He / She / They* play, hear and record as normal. · Click: open *Name*'s settings (Stands at) |
| Stands at | **Stands at.** Where *Name* stands in the room. Only the picture: nothing about the sound changes. · Click: choose a place, or swap with someone |
| Credits (menu) | Opens the list of the free models and pictures the room is built from, with their makers and licences |

### P14. What phase 2 needs from others

- **stage-artist:** house items (P4: the house kit and the second kit's throne, two empty keys stands, six house combos: 10 renders; stand and mic spots have none); `tagAnchor` and `tagWidth` per place with the tag checks of P2, including which back places put their tag above their gear; the floor patch per place (plan 3.3); `credits.json` grouped as Instruments and Room with a "what it is in the app" text per item; the place names below in `stage.json` (`name`).
- **architect / engine:** `Engine::setStation` refusing swaps the other player could not make; the "now stands at" message when a not-in-the-room player is seated or a player changes kind; undo of a move.
- **qa-tester:** the strip's width table at each window size; tags at 12 players at 1240 x 660; that a warning appearing mid-song does not change the room's size; the drag's refusals; that the Drum riser's floating tag does not touch "Not being recorded" at the top of the room at 1240 x 660 with Player settings open at 380.

**Place names** (shown in Stands at, help lines, VoiceOver; `stage.json` `name`):

| Id | Name | Id | Name |
|---|---|---|---|
| d1 | Drum riser | s3 | Front left |
| d2 | Second kit | s4 | Front right |
| k1 | Right keys | s5 | Front middle |
| k2 | Left keys | s6 | Beside the drums |
| s1 | Left wall | v1 | Front mic 2 |
| s2 | Right wall | v2 | Front mic 3 |
| | | v3 | Front mic 1 |
| | | v4 | Vocal booth |

Front mics are numbered left to right as seen in the picture (v3, v1, v2), so the first singer (v1, by the order of preference) stands at Front mic 2. "Centre" was not used for s5 because it is the pan read-out (beginner-advocate, 2026-12-08); s5 is in the front row, so **Front middle**.

### P15. Decided by the owner (2026-12-08)

**Approved.** The owner approved revision P on 2026-12-08 with all five recommendations below, and three art changes:

- **Bass takes Front right (s4) first.** The bass order of preference becomes s4, s6, s2, s1, s3, s5 (P5's list said s6 first; the rest keep their order). The guitar order is unchanged (s3, s4, s1, s2, s5, s6), so in a four-piece the guitarist stands at Front left and the bassist at Front right.
- **Cue mixers appear only at occupied places.** A free place shows its house gear and no cue mixer; the cue mixer on its short stand comes with a player. This changes P4's last row and its rule's "every place also keeps its fixed dressing (cue mixer on its stand...)": the cue mixer leaves the fixed dressing and becomes a place's item, drawn when someone stands there. The headphones hook stays dressing. For the shared front-mic stand (v1 to v3), it is drawn when any of the three is taken.
- **The safe frame moves up about 120 master px**, so less near floor and more of the back of the room is kept whole. The stage-artist gives the final value in `room.json` (`safe`); P1's table is worked out again from it then.

Phase 2 starts with the engine part (places, seating, not in the room, Stands at, migration), then Stands at in Player settings and Add player's line, which read straight from the engine. The compositor, the tags and the band strip come after the architect's review of the engine and the stage-artist's catalogue.

The text under this heading is kept as the review left it, for the record.

### P16. Phase 2, the engine part, as built (2026-12-08; for the architect's review)

Built in a test copy only (`Source/StagePlaces.h/.cpp`, `Engine::seatEveryone`, `Engine::setStation`; tests `Tests/stage_places.py`). The old room picture still draws from `Member::pos`; the compositor, tags and band strip are not started.

- **Singer fallback order** (P5's "any free place with a microphone", made exact): s5, s1, s2, s6, s3, s4, k2, k1, d2, d1. The guitar and bass places come first because there are six and a band seldom fills more than three, starting with Front middle (the front row's centre), then the places guitarists and bassists take last; keys next; the drum places last, since a singer on the riser looks wrong. A singer who has fallen back is never moved off a place when a guitarist arrives later (nobody is moved without being moved); that guitarist may then be not in the room before the sixth guitar or bass player. Stands at's "Free places with a mic" lists in the same order.
- **Migration of a band saved before places** (replaces plan 1.8's "nearest legacy point", which needs a `stage.json` that does not exist yet): in band order, each player takes the first free place of their kind, in their order of preference, **on the side of the room they stood on** (old x below 0.40 left, above 0.60 right, else the middle); failing that, one in the middle; failing that, the normal order, then not in the room. The booth is never taken by side, only by order. So a left-hand guitarist goes to Front left and a right-hand bassist to Front right, as the owner's orders want, and left stays left. The old file is copied to `session.xml.before-stations` once, before the first write.
- **Scene recall:** players already in the band keep their places; a player the scene brings in takes the scene's place if it is free, otherwise the order (an old scene with no places: the order). **Saved players:** their saved place if free, else the order.
- **"Now stands at":** the engine's notice ("Ben now stands at Front left.", 5 s in the help line) when a player who was not in the room is seated, or a change of kind moves someone. Not yet: the tag's 1 s highlight (no tags yet).
- **Stands at** in Player settings, under the player's name, and the Add player sheet's place line are built as P5 and P6 say. Not yet: the room lighting the highlighted menu row (needs the compositor); dragging. A choice says "Yash now stands at Front right. · Cmd Z: undo". Cmd Z on the Stage undoes the last move ("Undo move Yash" in the Edit menu) while the room is still as that move left it.

**Architect's review (2026-12-08), changes to the rules above** (reasons in `docs/architecture.md` 4.1):

- **Migration: drummers are not seated by side.** The first drummer of a band saved before places takes the Drum riser wherever they stood; as built, a band's only drummer who had been dragged to the left went to the Second kit, beside an empty riser. Everyone else is seated by side as above. The side rule replaces the plan's nearest point for good.
- **Saved players are seated once, when all of them has been added.** As built, a saved player with a plugin was seated half way through: a player saved before places was put on the side they stood on instead of taking the order, and a singer with a guitar was given a singer place and then moved, with a "now stands at" message nobody asked for.
- **The backup is whole or not there:** written under another name, compared with the session, then renamed. While it cannot be made, `session.xml` is not written, at quit either.
- Accepted as built: the singer fallback order and not moving a singer who has fallen back; scene recall keeping places; undo of the last move only, while the room is as that move left it; a move not passing through `touch()`; the table of places in code until `stage.json` exists (a test now holds it against `art/stage/room.json`).
- **Not to be installed for the band before the room draws from places.** Until the compositor is in, Stands at and the Add player line change nothing the band can see, and the old room can still be dragged.

### P16 (continued). Phase 2, the app part, as built (2026-12-08)

Built in a test copy only: the room draws from the art only with `LIVEROOM_STAGE_ART` set (and its own `LIVEROOM_DATA_DIR`), while the catalogue is the half-size one (`build-art/catalogue_half`). Code: `Source/StageArt.h/.cpp` (catalogue, layout, compositor), `Source/StageRoom.cpp` (the room's tags, pointing, dragging, keys, VoiceOver), `Source/StagePanel.cpp` (band strip, Player settings lines), `Source/Credits.cpp`. Tests: `Tests/stage_photo.py` (pictures in `build-art/app/`), `Tests/strip.py` (the strip's rule, shared by stage_tab, stage_edges, stage_shots and one_home).

- **Crop (P1), made exact.** scale = min(room width / safe width, room height / safe height); centred across; the spare height shared as the master's own margins are (744 above to 696 below at full size, 51.7% above). It gives all five rows of the stage-artist's table to within a pixel, and the test holds every room size to it.
- **Compositor.** One background thread: the plate's visible part is decoded once per size and crop (at a half or a quarter when the room is that much smaller than the master) and kept; each change of band draws shadows (black through the shadow as a mask), then beauties far to near, over a copy of it. Decoded layers are kept up to 64 MB (least recently used goes first). Pictures are decoded by ImageIO into our own buffers (grey 1 byte a pixel, colour 4), not by JUCE's loader (which made every grey picture 4 bytes and copied it twice). The composite and each piece's outline are reused between composites: a composite no frame shows any more is drawn over again, and outlines are made once per size. A new band in the same picture crossfades in 150 ms; a new size does not, and nothing fades with Reduce motion.
- **Memory** (1440 x 900, twelve players, the half catalogue, Blender rendering at the same time): what the art holds is about 37 MB (picture, kept plate, layers, outlines and patches, masks; 25 MB at 1240, 57 MB at 1920), inside the 150 MB budget. Over 60 composites, a fifth of them with Player settings opening or closing (a new size), the footprint levelled off (479 MB after 20, 438 MB after 60). The footprint itself varies a lot between runs; how much of it is the art is not yet measured apart from the plugins and the rest.
- **Something at every occupied place.** A player whose own picture the catalogue lacks gets the room's own item in that spot where the spot has one (P4's one rule): a drummer the house kit, a keyboard player the empty X stand, a guitarist or bassist the house combo. A guitar or bass stand has no house item (P4: "a stand comes with a player's guitar"), so a guitarist whose guitar picture is missing stands with the house combo and no guitar. Every item id the room can ask for is in `art/items.json` (tested), so with the full catalogue each player's own instrument and amp are drawn. A missing guitar, bass or kit picture first falls back to another model of the same kind: electric to electric (Strat, Les Paul, ES-335 in that order), bass to bass, kit to kit; an acoustic has no other model and goes straight to the house rule (decided 2026-12-09). Only a half or unfinished catalogue can lack one.
- **Band strip (P3).** An edge with entries past it has its 28 pt button over the fade, and the button's width is kept clear: an entry reaching under it counts as hidden on that edge and is not drawn, so the button never covers part of an entry (its Mix link or M). Selecting a player scrolls their entry clear of the buttons.
- **Keyboard (P11).** The room takes the keyboard focus. Tab and Shift Tab step through every place in strip order (across the picture, nearer first; free places included); arriving by Tab lands on the first place, and past the last the focus moves on. An occupied place gets the hover outline, its strip entry lit and a 2 pt focus ring on its tag; a free place its patch and offer. Return or Space selects the player, or opens Add player for the free place. A pointer that has not moved does not undo the place Tab is on.
- **VoiceOver (P11).** The room is a group "Room" with one button per place, in the same order, each over its tag (or its floor patch when free). Occupied: "Yash, Front left. Electric, live. Acoustic, standby. Vocals, live. Warning: Vocals, no input chosen." (each warning with its instrument) with Press (select) and Show menu, described as "Move (Stands at)"; JUCE gives the action its system name (VoiceOver says "Show menu"), so the description carries the words. Free: "Right keys, free. A place for a keyboard player. Add a player here." (a drummer, a guitarist or bassist, a singer for the other kinds) with Press (Add player). (Beginner-advocate's final pass, 2026-12-09.) The words are checked by the test; VoiceOver itself was not run.
- **Player settings.** An instrument the place cannot show has one grey line under its Instrument field, wrapped: "Not shown in the room: there are two guitar stands, and the live guitar always has one. It plays and records as normal." (the same pattern for a kit, keyboard, guitar stand or mic). A guitar or bass whose sound has no amp reads "Amp shown: The room's amp", grey, not a menu, with "This sound has no amp" in its help (the advocate's longer value was cut off in the 280 to 380 pt row). Tone King's choices read "Red combo" and so on (beginner-advocate's final pass, 2026-12-09).
- **Beginner-advocate's final pass (2026-12-09).** The selected player's other gear has its 1 pt outline in the selection colour at full strength (at half it was lost on the wood). While a player is dragged, every place that would take them is outlined 1 pt (text 2) round its house gear or the gear of the player they would swap with, and the place under the pointer 2 pt in the selection colour; a free front mic, which has no gear of its own, shows its name in a pill at its tag point ("Front mic 3", no plus: a move adds nobody; "+ Add a singer here" stays for pointing at a free place with nothing dragged); the one under the pointer gives way to the drag's own label ("Vocalist -> Front mic 3"), which stands at the same point. Starting a drag selects nobody: Player settings opens on the drop (or a plain click), so the room never rescales under the pointer (owner's answers, 2026-12-09). Known busy case, accepted for now: a singer can fall back to almost any place with a mic, so dragging a singer lights nearly the live room. The outlines stay when floor patches arrive, unless the two together read as too much. A microphone row in the band strip has its live light on, solid (a mic is always live), its help saying so. Add player opened from a place stands to the far side of the window, so the lit place stays in sight (when the window is wide enough). Hears through says "No headphones chosen", and when every output is taken, "Every headphone output is in use." on its own line under it.
- **Keys' sound (owner, 2026-12-09).** Add player's Keys tile gives Sound: Choose later, never a drum plugin, with one grey sentence under it: "Live Room has no keyboard sound of its own yet. Choose a keyboard plugin in Player settings." The strip's "No sound chosen" takes over from there. Superior Drummer stays in the menu.
- **The catalogue in the app (2026-12-09).** The build copies `Assets/stage/catalogue/` (the stage-artist's, in git) into the bundle as `Contents/Resources/stage/`. The room reads `LIVEROOM_STAGE_ART` first (the stage-artist's builds), then the bundle's copy; a test copy can ask for the older room with `LIVEROOM_NO_STAGE_ART=1`. Still test copies only: nothing is read without `LIVEROOM_DATA_DIR`, until the owner says yes. A catalogue whose places are not the app's table (ids, names, kinds in order, and the orders of preference) is refused, the reason goes to the log, and the room keeps its older picture; so is one with a place missing its name tag. Over the dragged player's own gear nothing is targeted, so a drop there leaves them where they are (a floor patch behind their mic stand does not count).
- **Credits (P10).** Live Room > Credits..., after About and before Settings: the instruments and the room from `Assets/stage/credits.json` (built into the app), each with what it is, title and maker, what was changed, and links to its licence and source. Cmd C copies it all as text; Escape or Cmd W closes it.
- **Removed:** the lanes, the leaders, the room dimming, gear toning and the old proof (`StageProof.h`, `Tests/stage_proof_shots.py`).
- **Not built yet:** the house gear redrawn over a lit patch (the patch lightens it a little); the strip's scroll easing.
- **With the full catalogue** (2026-12-09; `build-art/catalogue`, 257 layers): each test player's own instrument and amp are drawn (ES-335 or Les Paul with the Tone King combo, P bass with the Darkglass 8x10 and its pedal, Strat with the Nolly head and cab, both kits, both keyboards, the mics at Front mic 1 to 3, the acoustic); the room's own gear shows only at free places. Each layer is also kept drawn at the picture's size while the size and crop stay, so a change of band copies pixels instead of resampling. The catalogue has no floor patches (`"floor": null` for every place; its floor job was not run), so free places are offered and dropped on through their house gear, and a free front mic, which has none, only by the nearest tag within 60 pt.

### P15 (as reviewed). Open for the owner

The beginner-advocate reviewed revision P on 2026-12-08; their fixes are applied above (the menu lights the room, the reassurance kept on screen, Middle for Centre, Right keys and Left keys, reasons first in refusals and in Add player, "No players yet", the floating tag's tick and checks, the tag highlight when someone is seated, Amp shown's "None", Front mics numbered left to right). On the questions below their view is given as a **recommendation awaiting the owner**; nothing here is decided.

1. **House gear at free places** (P4): a plain house kit on the riser, a throne at the second kit, a black combo at each guitar and bass place, empty X stands at keys places, nothing extra at singer places. *Recommended: this amount is right.* (Mic stands at every free place were tried and dropped as clutter.)
2. **Standby not shown in the room** (P8). *Recommended: keep standby out of the room.* An option for the owner, not built and not in the mockup: the tag's name dims to `--lr-text-2` when none of that player's instruments is live.
3. **Where "Not being recorded" goes** (P3). *Recommended: at the top of the room*, so the strip does not change height when a take starts (the plan suggested the strip).
4. **"Place"** as the word on screen for a station. *Recommended: "place".* Alternatives considered: spot (the plan's code word for something smaller), station (sounds technical), position.
5. **Moving players while a take is recorded.** *Recommended: allowed*, since only the picture changes.
