# Stage tab: design spec

Mockups: `Design/mockups/stage.html` (built by `Design/mockups/src/build_stage.py`). Since 2026-12-08 it shows the photoreal Stage (revision P below): a, a four-piece at 1440 with a free place offered; b, eight players at 1240 with the band strip scrolling; c, twelve players with two not in the room and the Stands at menu open; d, moving a player by dragging; e, the empty band; f, details (Add player's place line, Credits). The stage 3b screens (lanes, leaders) are in git history (commit 69df6a3 and later). Rules this follows: `Design/02-direction.md`, above all **one home per setting** (section 2 there). Words are the glossary's: player, instrument, channel, scene, setlist, song, take, live / standby, Player settings, place, Stands at, not in the room.

**Read revision P first.** It was approved by the owner on 2026-12-08 (P15). Where it and an older section disagree, revision P wins. Sections it replaces carry a note saying so.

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

- The strip is 96 pt tall. At its left, aligned with the 8 pt padding: the title **No players yet**, one sentence, "Add each person in the band. Then choose the input they plug into and the sound they play through.", the button **Add player** (default style), and after it, in `--lr-text-3`, "or click a place in the room".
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
- **Beginner-advocate's final pass (2026-12-09).** The selected player's other gear has its 1 pt outline in the selection colour at full strength (at half it was lost on the wood). While a player is dragged, every place that would take them is outlined 1 pt (text 2) round its house gear or the gear of the player they would swap with, and the place under the pointer 2 pt in the selection colour; a free front mic, which has no gear of its own, shows its name in a pill at its tag point ("Front mic 3", no plus: a move adds nobody; "+ Add a singer here" stays for pointing at a free place with nothing dragged); the one under the pointer gives way to the drag's own label ("Vocalist -> Front mic 3"), which stands at the same point. Starting a drag selects nobody: Player settings opens on the drop (or a plain click), so the room never rescales under the pointer (owner's answers, 2026-12-09). Known busy case, accepted for now: a singer can fall back to almost any place with a mic, so dragging a singer lights nearly the whole room. The outlines stay when floor patches arrive, unless the two together read as too much. A microphone row in the band strip has its live light on, solid (a mic is always live), its help saying so. Add player opened from a place stands to the far side of the window, so the lit place stays in sight (when the window is wide enough). Hears through says "No headphones chosen", and when every output is taken, "Every headphone output is in use." on its own line under it.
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
