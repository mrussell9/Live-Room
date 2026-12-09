# Stage tab: design spec

Mockups: `Design/mockups/stage.html` (built by `Design/mockups/src/build_stage.py`). Since 2026-12-08 it shows the photoreal Stage (revision P below): a, a four-piece at 1440 with a free place offered; b, eight players at 1240 with the band strip scrolling; c, twelve players with two not in the room and the Stands at menu open; d, moving a player by dragging; e, the empty band; f, details (Add player's place line, Credits). The stage 3b screens (lanes, leaders) are in git history (commit 69df6a3 and later). Rules this follows: `Design/02-direction.md`, above all **one home per setting** (section 2 there). Words are the glossary's: player, instrument, channel, scene, setlist, song, take, live / standby, Player settings, place, Stands at, not in the room.

**Read revision P first.** Where it and an older section disagree, revision P wins. Sections it replaces carry a note saying so.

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
- **The back row needs the fallback.** With the brief's camera, nearer gear hides the floor in front of several back places when it holds its largest items (worked out from the brief's numbers while drawing the mockup: Front right's amp hides the floor before Right wall; Keys, right hides the riser's front edge; Left wall's amp the floor before the second kit; Right wall's amp the floor before Beside the drums). For such a place the tag stands just above its gear instead: centred over the place, 6 pt above the top of its largest item. The script decides per place, once; the mockup shows it at the Drum riser, Second kit, Right wall and Beside the drums.
- From that it writes each place's `tagWidth`: the widest a tag may be there without touching a neighbour's, at the smallest size (between 64 and 120 pt).
- The app draws the tag at its name's width, up to that place's limit scaled to the room's size. A longer name is cut with "…"; the help line and the strip carry it whole.
- Tags are drawn above the picture and above the outlines, nearest place last.

**Clicks.** As gear (P1): click selects, drag moves, right-click gives the command menu. The selected player's tag has `--lr-bg-5` and a 1 pt `--lr-sel` outline; a hovered tag `--lr-bg-4`.

A player who is not in the room has no tag. A free place has no tag (P4).

### P3. The band strip

The strip replaces the marker lane (section 4.3) and carries everything a marker carried.

**Where.** Under the room picture, across the room column's width (not under Player settings, which keeps its full height). A 1 pt `--lr-line` above it; background `--lr-bg-1`. The help line stays under everything.

**One row, in the order the players stand.** One entry per player, left to right in the order of their places across the picture (by the tag's x; equal x: the nearer place first). Players who are not in the room come last, after a 1 pt `--lr-line-soft` divider, in the order they were added. Entries never wrap to a second row.

**An entry** is the old marker, unchanged inside (sections 4.1 and 4.2), now standing in a row:
- Header (22 pt): 3 pt identity stripe down the whole left edge, name, and the **Mix** link at the right on a player with a mix of their own.
- Under the header, only when it applies: **No headphones chosen** (orange, a link to Hears through), or **Not in the room** (P5, grey).
- One 26 pt row per instrument: live light, name, R (count-in and recording), M, meter, clip light.
- The warning lines under a row (17 pt): No input chosen, No drum kit chosen, device not connected, No sound chosen, Loading..., could not be loaded, not being recorded, and **Muted in your mix** (mute blue, underlined, a link to the player's mix; only on the player's own instrument in their own mix; only when no line above applies). Click behaviour as in 4.2.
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

**Seating.** After **Add**, the player takes the first free place of their kind in the room's order of preference (brief 4.3: drums d1, d2; keys k1, k2; guitar s3, s4, s1, s2, s5, s6; bass s6, s2, s1, s4, s3, s5; singers v1, v2, v3, v4; a singer with no singer place free takes any free place with a microphone). Opened from a free place, the sheet's wish is that place; if the instrument chosen does not stand there, the player is seated by the order.

**What the sheet says.** One line at the bottom of the sheet's right column, above the footer, in `--lr-text-2`. It is a reading, not a control: Stands at in Player settings is the one home of where a player stands. It updates as the tiles and fields change:

| Case | Line |
|---|---|
| A free place by the order | **Stands at:** Front left |
| Opened from a free place that takes them | **Stands at:** Beside the drums (the place you clicked) |
| Opened from a place that does not take them | **Stands at:** Keys, right. Beside the drums is for a guitarist or bassist. |
| Every place of their kind taken | **Not in the room:** every guitar and bass place is taken. Ben still plays, hears and records as normal. |

The "not in the room" line is `--lr-text-2` with no dot and no orange: it is how the room is, not a problem to fix. Add is never disabled by it. A saved player brought back takes their saved place if free, else the order (they are added at once, so there is no line to read; their tag or strip entry shows where they went).

**Not in the room, in the strip.** The entry stands after the divider at the strip's right end (P3) and has, under its header, one 19 pt line: **Not in the room** in `--lr-text-3`, no dot. Its help line: "**Not in the room.** Every guitar and bass place is taken, so Ben is not drawn in the room. He plays, hears and records as normal. · Click: choose a place in Player settings (Stands at)". A click on the line selects Ben and opens the Stands at menu. The rest of the entry works as any other.

**In Player settings.** Stands at reads **Not in the room** in `--lr-text-2`, and under it one grey line: "Every guitar and bass place is taken." The menu offers every place of his kind (P6), each taken one as a swap.

**When a place comes free,** a player who is not in the room takes it at once (the earliest added first), by the plan's rule (1.4): their entry moves into place order and their tag and gear appear. The help line's message area says "Ben now stands at Front left." This is the only time a player moves without being moved, apart from changing kind (adding a guitar to a singer moves her to a guitar place; the message says so in the same words).

Kinds in words, used everywhere the place's kind is named: a **drum** place, a **keys** place, a **guitar and bass** place, a **singer** place.

### P6. Moving a player

Two ways, one result (`Engine::setStation`: move to a free place, or swap with the player there). Moving changes no sound, no mix and nothing on a phone, and is undoable (Cmd Z, "Undo move Yash"). It works while a take is recorded, since it is only the picture.

**Stands at** (Player settings, Player section, under Name): a menu button reading the place's name ("Front left"). Its menu:
- Title: "Guitar and bass places" (or Drum, Keys, Singer places).
- One row per place of that kind, in the room's order of preference: the place's name, and at the right in `--lr-text-3` either "free" or "*Lee* · swap". The current place is ticked.
- For a singer only, after a separator: "Free places with a mic", listing free drum, keys and guitar and bass places (only free ones: a guitarist cannot swap onto a singer place).
- For a player not in the room, the menu ends with a separator and **Not in the room**, ticked and not choosable (it is where they are, not a choice), then one grey line: "A swap puts the other player out of the room. Nothing about the sound changes." Choosing a taken place is the swap the plan allows.
- A place a swap would not allow (the other player could not stand at this player's place) is drawn disabled with the reason as its right-hand text: "*Mason* cannot stand here".

**Dragging** is the quick way to the same thing.
- Press on a player's gear or tag and move 4 pt: the drag starts and the player is selected. The gear stays where it is (it is a rendered picture and would look wrong anywhere else), keeping its selection outline.
- A copy of their tag follows the pointer, lifted with the menu shadow.
- Every place that would take them shows its floor patch with its edge (free places, and taken places that can swap). Their own place's patch has a 1 pt dashed `--lr-sel` edge: where they are now.
- **Snap:** the target is the place whose patch is under the pointer; failing that, the accepting place whose tag anchor is nearest, within 60 pt. The target's patch brightens and its edge becomes 2 pt `--lr-sel`, and the tag under the pointer adds the result: "→ Front right" or "⇄ Swap with Lee". The player at the swap target gets the hover outline.
- **Drop** on a target: the move happens; the player's tag jumps to the new place at once, and the room's picture crossfades to the new one when it is ready (about 150 ms; no fade with Reduce motion).
- **Refused:** places of another kind, and swaps the other player could not make, show no patch. Over one, the floating tag shows only the name and the help line says why: "The drum riser is for a drummer." / "Mason cannot stand at a guitar and bass place." A drop there, on bare floor, or Escape during the drag changes nothing.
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

**Where "not drawn" is said.** Only in Player settings, on that instrument, as one grey line under its Name field: "Not shown in the room: a drum place has no guitar stand." The strip says nothing (it is status, and the instrument plays as normal). Nothing in the room either.

**Amp shown** keeps its choices; its help gains: "The room shows the amp of the instrument that is live."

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

- The strip is 96 pt tall. At its left, aligned with the 8 pt padding: the title **The room is empty**, one sentence, "Add each person in the band. Then choose the input they plug into and the sound they play through.", the button **Add player** (default style), and after it, in `--lr-text-3`, "or click a place in the room".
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
  - A last line in `--lr-text-3`: "Everything else in the room was made for Live Room. CC0 works need no credit and are not listed."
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
| Not in the room (strip line) | **Not in the room.** Every *kind* place is taken, so *Name* is not drawn in the room. *He / She / They* play, hear and record as normal. · Click: choose a place (Stands at) |
| Stands at | **Stands at.** Where *Name* stands in the room. Only the picture: nothing about the sound changes. · Click: choose a place, or swap with someone |
| Credits (menu) | Opens the list of the free models and pictures the room is built from, with their makers and licences |

### P14. What phase 2 needs from others

- **stage-artist:** house items (P4: the house kit and the second kit's throne, two empty keys stands, six house combos: 10 renders; stand and mic spots have none); `tagAnchor` and `tagWidth` per place with the tag checks of P2, including which back places put their tag above their gear; the floor patch per place (plan 3.3); `credits.json` grouped as Instruments and Room with a "what it is in the app" text per item; the place names below in `stage.json` (`name`).
- **architect / engine:** `Engine::setStation` refusing swaps the other player could not make; the "now stands at" message when a not-in-the-room player is seated or a player changes kind; undo of a move.
- **qa-tester:** the strip's width table at each window size; tags at 12 players at 1240 x 660; that a warning appearing mid-song does not change the room's size; the drag's refusals.

**Place names** (shown in Stands at, help lines, VoiceOver; `stage.json` `name`):

| Id | Name | Id | Name |
|---|---|---|---|
| d1 | Drum riser | s3 | Front left |
| d2 | Second kit | s4 | Front right |
| k1 | Keys, right | s5 | Centre |
| k2 | Keys, left | s6 | Beside the drums |
| s1 | Left wall | v1 | Front mic 1 |
| s2 | Right wall | v2 | Front mic 2 |
| | | v3 | Front mic 3 |
| | | v4 | Vocal booth |

### P15. Open for the owner

1. **House gear at free places** (P4): a plain house kit on the riser, a throne at the second kit, a black combo at each guitar and bass place, empty X stands at keys places, nothing extra at singer places. Right amount? (Mic stands at every free place were tried and dropped as clutter.)
2. **Standby not shown in the room** (P8). Accept, or keep a mark (for example, the live guitar's stand outlined in green while nobody is selected)?
3. **Where "Not being recorded" goes** (P3): kept at the top of the room (recommended: the strip does not change height when a take starts), or in the strip as the plan suggested?
4. **"Place"** as the word on screen for a station ("every guitar and bass place is taken"). Alternatives considered: spot (the plan's code word for something smaller), station (sounds technical), position.
5. **Moving players while a take is recorded** is allowed (only the picture changes). Refuse it, for calm, like Add player?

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

*Lines 1 to 3 are superseded by revision P: the room is shown as rendered, markers are entries in the band strip under it, and dragging moves a player to another place (P1, P3, P6).*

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

*Superseded by revision P1: the picture is shown as rendered, fitted by its safe frame, with no dimming.* **The room picture (stage 3b).** Scaled to cover the room area, anchored to the bottom (the ceiling crops first), at about 42% saturation and 46% brightness, with a soft dark fade at the top and sides. Gear is drawn at 80% so the players stand out. Standby instruments are grey and faded.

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

*Superseded by revision P3 (the band strip) and P6 (moving). Kept for the record.*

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

*Superseded by revision P1's table of clicks.*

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

**Empty room** (nobody added; *superseded by revision P9: the empty state is in the band strip*): title "The room is empty", one sentence, one button **Add player** (the empty-state pattern of the direction, section 5; the toolbar's Add player is also there).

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

The smallest window is 1240. Toolbar items leave as in section 3. Player settings keeps its width (280 to 380) and scrolls. *Revision P:* the band strip scrolls instead of taking rows (P3); the room keeps its safe frame whole (P1). There is no separate narrow marker form: the width formula covers it.

---

## 10. States

| State | What you see |
|---|---|
| Playing (signal) | Meters move; live light green |
| Muted | M blue; name and meter dim to 45% |
| Standby | Row dim, meter off, hollow live light; the gear in the room does not change (revision P8) |
| Selected | Outline of their gear from its masks, outline on the strip entry and row, the tag outlined (revision P1, P2); Player settings open on it |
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
| `Member::pos`, `ampX` | Drag in Edit | Replaced by `Member::station`: Stands at in Player settings, or drag to a place (revision P6) |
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
