# The player's real pedals on the floor of both rooms: the plan

Architect, 2026-12-15, from the owner's decisions of that day. **Plan only.** Nothing in `Source/`, `Assets/`, `Tests/` or `art/` was changed, nothing was built or rendered, no test copy was started, nothing was committed. Section 16 says what was read and what was not checked.

It replaces the rule of `docs/amp-looks-plan.md` section 6 for the built-in amp ("one picture per pedal count, a fixed set of pedals") and takes the first item off that plan's later list (section 17, "the built-in amp's pedals in their paints"). Everything else in that plan stands.

Words used here: the **built-in amp** is Neural Amp Modeler. A **spot** is a fixed place on the floor where one pedal can lie. A **body** is the picture of one pedal at one spot. The **chain** is the picture of the short leads that join the pedals. The **meeting point** is the fixed floor point where the chain hands over to the amp's lead. A **picture-only** set of pedals is the one drawn for any other amp plugin, whose pedals Live Room cannot see.

## 1. The decisions on one page

The owner's (2026-12-15):

1. Loose pedals on the floor, no board, set out in a line: "they are to be used just not on a board". Approved from the stage-artist's pictures of that day.
2. The floor shows the player's **actual** pedals, in the order of their Pedals page.
3. **Six spots** at every place: four before the amp (today's most: the Boost and three added pedals) and two for the reverb and the delay that come later (`docs/nam-plan.md` Phase 8). Adding those later means rendering new bodies only, never new spots or leads.
4. Names cannot be read at room size and are left off.

Proposed here, each with its reason in its section:

| | Proposed | Section |
|---|---|---|
| What a room pedal follows | Its place in the order, how many knobs it has (1 to 4), and its paint. Nothing else | 3 |
| What it does not follow | Its name, its knob caps (every room pedal has the metal caps), where its knobs point, its light, whether it is on. Never lit, as every pedal in the rooms | 3 |
| Bodies | Four at each spot, one per knob count: `nam_pedal_1` to `nam_pedal_4`. The Boost is the two-knob body in Slate, as the Pedals page already draws it; no body of its own unless the artist's trial shows a difference at the equipment room's size | 4 |
| Paint | One paint layer per body, tinted by the app with the Amp page's own sum (colour times the paint's light, plus its sheen), then the room's own curve. Twelve paints today; a thirteenth costs no render | 6 |
| Leads | **By count, not by order.** Every body is the same enclosure with its jacks in the same two places, and pedals fill the spots from spot 1 with no gaps, so the leads depend only on how many pedals there are. Six chain pictures per place; the eight lead pictures per place stay as they are | 5 |
| More than six pedals | Cannot happen today (the amp holds four). If the amp is ever given more, the first six in order are drawn and the Gear sidebar says so in words | 3 |
| Picture-only pedals (any other plugin) | The **same** body pictures, a fixed set in Slate (two, three, four, one knob: today's set), one to four as the player picks. The per-count pictures with pedals in them are retired for both uses | 3 |
| `stage.json` | Six spots of a new kind `pedal` per place, three optional words on a layer, one `pedals` block. An older catalogue with none of it is read and drawn exactly as today | 7 |
| The rule's word for the board | Unchanged: `nam_board_<n>`. So the phone, the Gear sidebar and `docs/protocol.md` do not change | 8, 9 |
| The phone and the sidebar | No change. Neither draws pedals; both read the count from the same word | 9 |
| Real time | Nothing here is near the audio thread | 13 |

## 2. What is there today

- **The rule** (`Source/Looks.cpp`): `Rig::board` is `nam_board_<n>`, n = the number of pedals on the built-in amp's board (`amp::Processor::board().size()`, the Boost counts, 4 at most), or the player's choice of 1 to 4 for a picture-only board (3 when not chosen). `Rig::boardKind` says which: `real`, `picture`, or `own` for a look-alike.
- **The rooms** (`Source/StageArt.cpp`): one `board` spot and one `lead` spot per place. A piece is one item at one spot, with a beauty picture, a shadow and a quarter-size hit mask. `boardAndLeads` holds the standing rule: the board and the leads are drawn together or not at all, and never without their amp.
- **The pictures** (the stage-artist's, uncommitted on 2026-12-15): `nam_board_1` to `_4` and eight `lead_nam_<cab>` / `lead_nam_bass_<cab>` at each of the 10 places (7 in the live room, 3 in the equipment room): 280 files, 9.0 MB. The four pedals lie loose on the floor in fixed places (`art/nam_board.py`, the table `LIE`); n pedals are the first n. Each count's picture holds its pedals, their patch leads and the amp lead's stretch from the last pedal to the meeting point; the lead picture holds the instrument's lead and the amp's lead from the meeting point on (`art/pedals.py`, `split_lead`).
- **A pedal's look** (`Source/Amp.h`, `PedalLook`): a name, which knobs it has beside Level (drive, tone, blend: so 1 to 4 knobs), a paint, a knob style, a light. The paints are 12, in `Assets/amp/page.json` (`board.paints`: id, name, colour, sheen). The Boost is listed there as layout 2 in Slate.
- **How the Amp page paints a pedal** (`art/amp_page.py`, "the board's pedals as layers"): a body is rendered once in white; its paint layer holds the paint's light and its sheen in linear light, a quarter as bright so white does not clip (`BOARD_HEADROOM` 4); the page works out colour times light plus sheen, and lays the metal parts over it. Checked there against Blender's own render of each paint (`board_truth`).
- **Sizes.** A pedal is 66 by 118 by 46 mm. In the equipment room and at the live room's near places it is about 25 to 40 points wide at 1440 by 900; at the far places about 10. So the paint shows everywhere; the knob count shows near and in the equipment room, and hardly at the far places.

## 3. What the floor shows

**For the built-in amp (`boardKind` `real`).** One body per pedal on the player's board, in the board's order, pedal 1 at spot 1, no gaps.

| From the pedal | In the room |
|---|---|
| Its place in the order | Its spot |
| Its knobs (Level, and drive, tone, blend if it has them) | The body: `nam_pedal_<1 + how many of the three it has>` |
| Its paint | The tint (section 6) |
| The Boost | `nam_pedal_2` in Slate (as `page.json` `board.boost` says: layout 2, Slate) |
| A pedal whose file is not on this Mac (no look is known) | The knobs its settings hold, in Cream, as the Pedals page draws it. It is on the board, so it is drawn (changed at step 2, section 15) |
| A paint id the app does not know, or none | Cream, as the Pedals page draws it (changed at step 2, section 15) |
| Off, loading, no room in the band | Drawn the same. Nothing in the rooms is lit |

**Left out, and why.** The name (cannot be read). The knob caps: black caps vanish on the dark floor (the artist found this on 2026-12-15 and gave the room's pedals the metal caps), and three cap styles would triple the body pictures. Where the knobs point, the light, on or off: those are the Pedals page's to show, the standing rule. So "do not draw a control the engine cannot back" holds as before: the pedals are a picture of what is on the board, and a click on them opens the Pedals page.

**No pedals at all** (the Boost taken off, nothing added): no pedals, and so no leads, as today.

**More than six.** The amp holds four today (`amp::pedalPlaces` 3, and the Boost) and six once Phase 8's two arrive. The rule draws `min (pedals, 6)` and a table test holds that six is at least what the amp can hold, so it cannot be passed by accident. If a later decision gives the amp more: the first six in order are drawn, the leads are those for six, and the Gear sidebar's Pedals row says "6 of *n* pedals shown" (the words are the designer's). A second row on the floor would be new spots and new leads, which is the cost the six were chosen to avoid.

**Reverb and delay, when they come.** They are the last two on the Pedals page, so they lie in the same line at the amp's end, joined in the one chain. On a real floor they would be wired back from the amp; the room does not draw that (two more leads to every amp at every place, for something nobody can follow at this size). This fixes the leads now, so it is a point for the owner (section 15).

**Picture-only pedals, any other plugin (`boardKind` `picture`).** The same body pictures at the same spots: the fixed set two, three, four, one knob (today's set), all in Slate, the first n of them, n as the player picked (1 to 4, three when not chosen). Slate for all four on purpose: real pedals come in the player's colours, a row of four the same grey reads as generic. Still no outline and no click of its own, still said to be only a picture in the sidebar and the help line (`docs/amp-looks-plan.md` section 6, unchanged). The player's choices stay `none` and `1` to `4`.

**Look-alikes (`boardKind` `own`).** Unchanged: their own board picture and leads.

**The rules that stand.** Amp, pedals and leads are one rig: no amp, no pedals, no leads. Now also: if any one of a rig's pedal pictures is missing at its spot, none of the pedals, the chain or the leads is drawn there.

## 4. Spots and layers

**Six spots per place**, of a new kind `pedal`: `<place>.pedal1` to `<place>.pedal6` (`g1.pedal3`, `eq2.pedal1`). Each has its own far-to-near order, because at some places the row is seen nearly end on and the pedals overlap in the picture. 60 spots: 42 in the live room, 18 in the equipment room.

**At each spot:**

| File | What | How many |
|---|---|---|
| `nam_pedal_<k>.png` | The body's parts that are not paint: knobs (metal caps), footswitch, jacks, screws, the dark light. Colour with alpha, as any beauty. Drawn over the paint | 4 (k = 1 to 4) |
| `nam_pedal_<k>.paint.png` | The paint layer: R the paint's light, G its sheen (both linear light over the headroom, as the Amp page's), A where the paint is. The knobs' shadows on the paint are in the light | 4 |
| `body.shadow.png` | The body's shadow on the floor. One for the spot: the four bodies are the same enclosure | 1 |
| `body.hit.png` | The hit mask, half size (a quarter is too coarse for a pedal 25 pixels wide). One for the spot | 1 |

Ten files per spot. Each body is rendered alone, so a neighbour's shadow never falls on it and two neighbours' floor shadows multiply where they overlap, as any two pieces of gear in the rooms do today. Accepted at this size; the artist's truth render (section 12) puts a figure on it.

**At each place's `board` spot:** the chain, `nam_board_1` to `nam_board_6`, each a beauty and a shadow, no hit mask (leads are nothing to point at). Section 5.

**At each place's `lead` spot:** the eight lead pictures, as today.

**The constraint that makes all of this work, and that every later body must keep:** one enclosure, 66 by 118 by 46 mm, input jack and output jack at the same two points of its back. A reverb or delay body drawn wider, or with its jacks elsewhere, would need its own chains. The artist's catalogue check holds it.

**The line.** The stage-artist sets the six places and turns (`art/nam_board.py`, `LIE`): a loose line as approved, pedal k in the same place whatever the count. Two things to aim for, in this order:
1. Six fit in the floor the room's checks already keep clear (0.518 m today, for four at about 12 cm apart; six at about 9 cm fit the same width with smaller turns).
2. Spot 1 and the meeting point stay where they are today. Then the 80 lead pictures already rendered stand. If six do not fit that way, they move and the leads are rendered once more (section 10).

After this the six places and the meeting point are frozen: written into `stage.json` (section 7) and held by the artist's check, so a later render cannot shift them without saying so.

## 5. The leads with one to six pedals in any order

**The order does not matter to the leads.** Every body has the same outline and the same jacks, and n pedals always lie on spots 1 to n. Swap two pedals on the Pedals page and two spots swap their body and tint; no lead moves. So the leads depend on the count alone, which is what today's pictures already do, and the "any order" problem goes away rather than being solved with more pictures.

| Picture | Where | Holds | Per place |
|---|---|---|---|
| The lead, `lead_nam_<cab>`, `lead_nam_bass_<cab>` | `lead` spot | The instrument's lead to spot 1, and the amp's lead from the meeting point to the amp's input. The same for every count | 8, as today |
| The chain, `nam_board_<n>` | `board` spot | For n pedals: the n - 1 patch leads, every plug that sits in a pedal's jack (the instrument's at spot 1 too), and the stretch from pedal n's output along the floor, behind the empty spots, to the meeting point | 6 |

- The chain is rendered with n bodies in place as cut-outs (they hide and shade the leads but are not in the picture). Any body serves, since they are one enclosure. It is drawn after the pedals of its place, so a plug in front of a body is over it and a lead behind a body is already cut away.
- The lead picture must not pass behind or in front of any of the six spots as the camera sees them, or it would be wrong for some count. The artist's check holds it.
- **Why per count and not a piece per spot.** Pieces per spot (a patch for each neighbouring pair, an exit for each spot) would be 11 pictures a place where 6 do, and up to six lead pieces to put together where one does, for no gain while there are no gaps. Gaps are what would need pieces, and there are none: the rule fills from spot 1.
- **Names.** The chain keeps the name `nam_board_<n>`. It is what `Rig::board` already says, the phone already reads the count from it, and the Gear sidebar too. Only the picture's content changes (the pedals leave it), and counts 5 and 6 are added, unused until Phase 8.

## 6. The paint

The app makes one ordinary beauty for a pedal from its two files and the paint's colour, when the layer is decoded, and from there on it is a layer like any other (scaled, outlined, cached, faded on standby).

**As built (the stage-artist, step 1's trial and step 4, 2026-12-15).** This replaces the first sketch below it: the light and the sheen are not neutral (the room's light is warm), so each layer carries their colour, and the grade is applied after the curve, as `art/stage_grade.py` does to every other picture of the built-in amp (the sketch's gain before the curve was off by up to 20 of 255 on orange).

The files of a body at a spot (section 4): `nam_pedal_<k>.paint.png` (8-bit RGBA: R the light, G the sheen, both as luminance in linear light divided by `headroom` and then sRGB-encoded; B unused, 0; A where the paint is, straight) and `nam_pedal_<k>.png` (the parts, an ordinary straight-alpha beauty, already brightened and graded). The two have the same size and the same `box`.

For each pixel, in floating point, with `T` = `stage.json` `pedals.tint`, `v` = the layer's entry, `p` = the paint from `Assets/amp/page.json` `board.paints`:

```
decode(u)  = sRGB to linear of u/255          encode(x) = linear to sRGB, x clamped to 0..1
lum(c)     = 0.2126 c.r + 0.7152 c.g + 0.0722 c.b

paint[c]   = min(1, T.lift * decode(p.hex[c]))                 the paint's albedo, lifted (T.lift 2.0)
light      = decode(R) * T.headroom                             sheen = decode(G) * T.headroom
value[c]   = paint[c] * light * v.lightColour[c]  +  p.sheen * sheen * v.sheenColour[c]      (p.sheen 1.0 if absent)
d[c]       = curve(value[c])                                    each channel alone (below); display value 0..1
-- the grade (art/stage_grade.py, the same sum):
lin[c]     = sRGB to linear of d[c]
w          = clamp((T.grade.fade[1] - lum(d)) / (T.grade.fade[1] - T.grade.fade[0]), 0, 1)     (lum of the display values d)
w          = T.grade.high + (1 - T.grade.high) * w
out[c]     = lin[c] * T.grade.gain[c] ^ w
out[c]    *= lum(lin) / lum(out)                                (the brightness kept; skip when lum(out) is 0)
paintRGB   = encode(out),  paintA = A / 255
```

`curve`: `T.curve.values` has 1025 entries; entry i is the display value of the linear value `T.curve.max * (i / 1024)^2` (`max` is 64). Between two entries the app goes straight; below 0 take entry 0, above `max` the last. It is the room's view (Filmic, Medium High Contrast) at the catalogue's exposure with its brightening (`stage.json` `exposure`, +0.5) included, read from Blender itself; per channel it is within 1.6 of 255 of Blender on coloured light (`art/brighten.py`'s own check).

Then the parts over it (both straight alpha): `a = pa + paintA * (1 - pa)`, `rgb = (parts * pa + paintRGB * paintA * (1 - pa)) / a`, where `pa` is the parts' alpha. The result is the body's beauty, `box` as the layer says. The shadow is the spot's `body.shadow.png`, drawn as every shadow is.

- The light and sheen colours are one per layer (`lightColour`, `sheenColour`: rgb whose luminance is 1). The pass marks hold that this is enough at this size (below).
- The knobs and jacks in `nam_pedal_<k>.png` were rendered over a mid-grey paint (0.15 linear): they reflect a middling body, not the paint the player chose. At 25 to 90 pixels a pedal this cannot be seen.
- `headroom`: whatever the catalogue says (2.0 in the live room, where the brightest light on a white body reaches 1.28; the trial's single place had 1.0). Never write it in the program.
- **Checked by the art** (section 12): six bodies in six paints, rendered really painted in the room with chain 6, against the same put together this way. Figures in `stage.json` `pedalsTruth` and in the step 4 report.

**The first sketch (2026-12-15, before the trial), kept for the record:** `value = gain[c] * (lift * paint[c] * light + paintSheen * sheen)`, `out = curve(value)`. Not what was built.

- `art/brighten.py` and `art/stage_grade.py` leave paint layers alone (`brighten.py` copies a `.paint.png` and follows a layer's `shadow` and `hit` words; `stage_grade.py` skips `.paint.png`). The chain, the bodies' parts and the shadows are brightened and graded as every layer is. The floor pedals themselves are rendered by `art/floor_pedals.py`, finished by `art/floor_pedals_post.py` and put into the shipped catalogues by `art/floor_pedals_merge.py`, which also runs the catalogue check.
- **Cost.** A body is at most about 100 by 100 pixels: ten thousand pixels, three channels, a table look-up each. Far under a millisecond a pedal, on the art's own background thread.

Tinting in the app, not 12 painted copies of every body: 12 x 240 would be 2,880 pictures, and every new paint a full render.

## 7. `stage.json`

All additions are optional. A catalogue without them (an older one, a test's made-up one) is read and drawn as today: its `nam_board_<n>` is taken to be the whole picture.

**As shipped (step 4, 2026-12-15), in both `Assets/stage/catalogue/stage.json` and `Assets/stage/equipment/stage.json`:**

**Spots.** Six more per place with a `board` spot (live room: g1 g2 b1 k1 m1 v1 v2; equipment room: eq1 eq2 eq3), in the `spots` list like any other:

```json
{ "id": "g1.pedal3", "station": "l2", "kind": "pedal", "order": 403 }
```

- `station` is the place's own. `order` lies between the place's instrument (`stand`) and its chain (`board`): the chain's order minus 9 to minus 4, so the six are drawn after the instrument and before the chain. Their order among themselves is far to near **as they overlap in the picture**, which is not always 1 to 6 (at g2, m1, v2 it is 6 first; at b1 2, 1, 4, 3, 5, 6; the art chooses it from where the six really overlap, art/floor_pedals.py fit). Draw by `order`, never by the number in the id. `hitBox` may equal `box` when one body is the widest at that spot.
- No two spots share an `order`.

**Layers.** Under `layers["g1.pedal3"]`, the four bodies:

```json
"nam_pedal_2": { "box": [1781, 2345, 79, 54], "paint": true,
                 "lightColour": [1.3769, 0.9284, 0.5991], "sheenColour": [1.4895, 0.8982, 0.567],
                 "shadow": "body.shadow.png", "shadowBox": [1766, 2359, 105, 53],
                 "hit": "body.hit.png", "hitScale": 2, "hitBox": [1781, 2345, 79, 54],
                 "seconds": 1.8, "bytes": 3557 }
```

- `paint`: the layer has `<item>.paint.png` beside its `<item>.png`, the same size, and is drawn only tinted (section 6). `lightColour`, `sheenColour`: section 6.
- `shadow`: the file to use in place of `<item>.shadow.png`, in the same folder; one for the spot's four bodies, with the same `shadowBox` in each.
- `hit`, `hitScale`, `hitBox`: the hit mask file in place of `<item>.hit.png`, one for the spot. It covers **`hitBox`, not `box`**: the union of the spot's four bodies, so a pointer finds the spot whatever body lies there. It is at half size (`hitScale` 2): its size is `ceil(hitBox.w / 2)` by `ceil(hitBox.h / 2)`, and its pixel (i, j) covers master pixels `hitBox.x + 2j, hitBox.y + 2i` and the next one each way. 8-bit grey, 255 inside.
- `seconds`, `bytes`: the art's own, not read.

**The chains** at `<place>.board`: `nam_board_1` to `nam_board_6`, each `<item>.png` and `<item>.shadow.png` with `box` and `shadowBox` as any layer, **no `hitScale` and no hit file** (the old count pictures' hit masks are removed: a chain is nothing to point at; a click on the pedals is found through the pedals' own masks).

**The block that says the catalogue has pedals of this kind:**

```json
"pedals": {
  "spots": 6,
  "bodies": ["nam_pedal_1", "nam_pedal_2", "nam_pedal_3", "nam_pedal_4"],
  "tint": { "headroom": 2.0, "lift": 2.0,
            "curve": { "max": 64.0, "values": [0.0, "... 1025 numbers, rising, 0 to 1 ..."] },
            "grade": { "gain": [0.6168, 1.0307, 1.8241], "fade": [0.3, 0.7], "high": 0.45, "note": "..." } },
  "geometry": "98e45f8b333d327e",
  "note": "..."
}
```

- With the block: `nam_board_<n>` is a chain, and a rig's pedals are drawn from the `pedal` spots. Without it: today's behaviour.
- `grade.gain` differs between the rooms (the equipment room's is its own: 0.6564, 1.0405, 1.6103), as each room's other pictures were graded. Read it from the catalogue, never write it in the program.
- `geometry` is the art's fingerprint of the six places, the jacks, the meeting points and each place's frame (`art/floor_pedals.py` fit), one per room (live `98e45f8b333d327e`, equipment `125984cc7db13ec5`), for the art's own check; not read by the app.
- `headroom` is the equipment room's own too (2.0 in both as shipped).
- `note` strings are for people, not read.

**Also:** a top-level `pedalsTruth` (the art's truth figures; not read by the app). The equipment room's `oneOf` groups gain their place's six spots (`["eq2.stand", "eq2.amp", "eq2.board", "eq2.lead", "eq2.pedal1", ..., "eq2.pedal6"]`). `leads`, `standIn` and the rest are unchanged. `art/items.json` has the four bodies (kind `pedal`) and chains 5 and 6, and its words for `nam_board_<n>` say they are the leads only.

**The first sketch (before the trial), for the record:** the same spots; `paint`, `shadow`, `hit` as above but no `hitBox`, `lightColour`, `sheenColour`; `tint` with `gain` and `curve.max` 8. The trial's `-app` catalogues (`build-art/floor-pedals-g1-app`, `-eq2-app`) already had the shipped shape except `geometry`.

## 8. The code, and who builds it

Per the routing in `CLAUDE.md` and as the amp looks were built (`docs/amp-looks-plan.md` section 14).

**`Source/Looks.h/.cpp`: plugin-host.**

```cpp
struct FloorPedal { String body; String paint; };   // "nam_pedal_3", a paint's id ("olive")

struct Asked { ...  Array<FloorPedal> floor; };      // the built-in amp's board, in order; `pedals` stays (its size)
struct Rig   { ...  Array<FloorPedal> pedals; };     // what lies on the floor, spot 1 first; empty: none, or a look-alike's own board
```

- `askedFor` fills `floor` from `amp::Processor::board()` by section 3's table. Message thread, the call it makes today.
- `rigFor` stays pure. `real`: `pedals` is the first six of `floor`, `board` is `nam_board_<their number>`. `picture`: the first n of the fixed Slate set, `board` as today. `own`, No amp, `none`: empty.
- `everyItem()` gains `nam_board_5`, `nam_board_6` and the four bodies. `describe()` gains `pedals`.
- One small seam is needed: the paints table for code that is not the Amp page. Today it is read inside `Source/AmpPage.cpp`. Proposed: `amp::paints()` (id, name, colour, sheen), read once from the app's `amp/page.json`, message thread. The Amp page then asks the same function.

**`Source/StageArt.h/.cpp`, `Source/StageRoom.cpp`, `Source/GearRoom.cpp`: ux-designer** (the Stage's code, as in the cleanup). Architect reviews.

- `Catalogue`: reads the `pedals` block, the three layer words; `file()` follows `shadow` and `hit`.
- `Piece` gains the paint as plain values (a colour and a sheen, set on the message thread from `amp::paints()`) and a `group` (the `board` spot it belongs with). Both join `operator==`, so a repaint or a reorder asks for a new picture. The art's thread still never touches the Engine, a `Member` or the Amp page.
- `layout` and `layoutEquipment`: with the block, a rig's pedals go on `pedal1` to `pedal<n>`; `boardAndLeads` grows by one condition (every one of those pictures is there, or nothing of the rig's pedals, chain and leads is drawn). Standby fades the pedals with their instrument.
- `Art::decodedLayer`: a layer with `paint` is made by section 6's sum, and the layer cache's key gains the paint. Written as plain C++ over pixel rows, with nothing of macOS in it, so the Windows port's step W6 uses the same lines (say so in the commit message: `StageArt.h` is a shared file).
- The rooms: the pedals of one rig are one thing to point at. Pointing at any of them outlines them all (each pedal's own outline, lit together; the chain has none); a click does what a click on the board does today (the built-in amp: the Pedals page; picture-only: nothing of its own). `GearRoom` and `StageRoom` today ask for a spot ending `.board`; they ask for the piece's `group` instead.
- `Design/03-stage.md` gets a short revision note for the outline of loose pedals (no new control, no new words). The beginner-advocate reads it.

**`art/`: stage-artist.** `nam_board.py` (six places, the bodies as separate items, the chains), `pedals.py`, `stage_catalogue.py` (the new spots, words and block), `brighten.py` and `stage_grade.py` (section 6), the truth and the catalogue check, `items.json`.

**Nothing for audio-engine, companion-sync or mobile-app.**

## 9. The phone and the Gear sidebar

**No change to either, and none to `docs/protocol.md`.**

- The phone (`Assets/remote.html`) draws the stack's cut-out and says the count in words, which it reads from `ampBoardItem` (`nam_board_3`). That word is unchanged. Its pattern reads one digit, so 5 and 6 work when Phase 8 arrives.
- The Gear sidebar draws the stack's cut-out and the same words; for the built-in amp its Pedals row already says these are the pedals on the player's Pedals page. That sentence becomes fully true.
- `/state` could carry the pedals' bodies and paints later, if a phone screen ever wants to draw them. Not now: nothing would use it.
- A change of a pedal's paint or knobs (`amp::Library::updatePedal`, from the Mac or a phone's `pedalLook`) and a change of the board (`setBoard`) must show in the rooms at the Stage's next look. Today the rooms notice the count; the ux-designer confirms the same path carries a repaint (section 12 tests it).

## 10. Memory, load, counts and time

**Pictures** (the recommended four bodies):

| | Per place | 10 places | On disk (estimate) |
|---|---|---|---|
| Bodies: 6 spots x 4 x (parts + paint) | 48 | 480 | about 1.7 MB |
| Shadow and hit mask per spot | 12 | 120 | about 0.2 MB |
| Chains 1 to 6, beauty and shadow | 12 | 120 | about 1.2 MB |
| **New** | **72** | **720** | **about 3 MB** |
| Retired: `nam_board_1` to `_4` with pedals in them | 12 | 120 | 1.2 MB (measured) |
| Leads, kept | 16 | 160 | 7.8 MB (measured) |

Net: about 600 more files and about 2 MB more, in catalogues that are 1,995 files and 182 MB today. With a fifth body for the Boost: 120 more files, about 0.5 MB. The megabytes for new pictures are estimates from today's board pictures (21 to 27 KB for four pedals and their leads), not measured.

**Memory.** A tinted body kept in the layer cache is at most about 40 KB (100 by 100 pixels, four bytes); a rig of six, a quarter of a megabyte. Today one board picture is up to 250 KB (353 by 179 at the place `g1`). So a band's pedals cost about what their board pictures cost now, well inside the cache's 24 MB. The paint file and the parts file are held only while the tinted layer is made.

**Load.** More pieces per picture: one per pedal instead of one per board, so a band of four guitars and basses with four pedals each adds 12 small pieces to the live room's 44 spots. Each is a scale and a draw of a tiny image, and a tiny outline. `stage.json` grows by about 300 entries across the two rooms. No figure is promised here: `Tests/stage_still.py` prints the decoded megabytes and the milliseconds for a picture, and is run once before and once after (section 12).

**Render time** (128 samples, GPU; from the last run's pace of 120 layers in about 35 minutes, 17.5 s a layer; estimates):

| | Renders | About |
|---|---|---|
| Bodies, one render each with the paint's passes split out | 240 | 60 min |
| ...if a body needs a second render for its other parts | +240 | +60 min |
| Floor shadow and hit mask per spot | 60 | 10 min |
| Chains | 60 | 15 min |
| Leads, only if spot 1 or the meeting point moves | 80 | 25 to 30 min |
| Brighten, grade, truths | | 15 min |
| **In all** | | **about 1 h 40 min to 3 h 15 min**, unattended |

The trial of step 1 (one place in each room: 48 bodies, 12 chains) is about 20 minutes and gives the real pace.

## 11. Steps, owners and order

| Step | Who | What | Needs |
|---|---|---|---|
| **0** | stage-artist, with the coordinator | Today's approved loose-pedal pictures and art scripts committed as they are, so `devel` holds a working state before this starts | Nothing |
| **1** | stage-artist | The six places. A trial at `g1` and `eq2`: the four bodies at six spots, chains 1 to 6, the tint's truth, in a catalogue of its own. Says whether the leads stand, whether the Boost needs its own body, the real pace | The owner's answers to section 15 |
| **2** | plugin-host | `Looks` (section 8), `amp::paints()`, the table test | Nothing; beside step 1 |
| **3** | ux-designer; architect reviews | `StageArt`, both rooms' pointing and clicking, the design note. Tried against step 1's trial catalogue (`LIVEROOM_STAGE_ART`, `LIVEROOM_EQUIPMENT_ART`) | Step 2; the old-Stage cleanup's steps that edit the same files committed first (below) |
| **4** | stage-artist | The full render of both rooms, brighten, grade, truths, the catalogue check, `items.json`. Looked at for makers' names and logos: none | Step 1 agreed |
| **5** | qa-tester | Section 12's tests. No audio-thread change, so no full round for this | 3, 4 |
| **6** | beginner-advocate | One read of both rooms as built: do the real pedals read as "mine", does the Slate set read as only a picture | 3, 4 |
| **7** | architect | `docs/amp-looks-plan.md` sections 6 and 17, `docs/architecture.md`, `docs/stage-photoreal-plan.md` 10.4. `docs/protocol.md`: nothing | As each lands |
| **8** | the owner's yes | The deploy | All of it |

Finish before showing: the owner is shown the rooms of a test copy after step 4, not the trial.

**Collisions.**

- **The old-Stage cleanup (`docs/cleanup-old-stage.md`), running now.** Its builder is editing `Source/StageArt.cpp`, `Remote.cpp`, `StagePanel.cpp`, `PlayerScreen.cpp`, `Engine.h` and `CMakeLists.txt`. Step 3 here edits `StageArt.cpp` and starts only when the cleanup's steps 1 to 3 are committed. Step 2 here (`Looks.*`, `Amp.*`, `AmpPage.cpp`) touches none of those files and can start at once.
- **The cleanup's step 5** removes `Tests/stage_pedals.py`, which tests the stopped 3D room's knobs. The new test here is named `Tests/stage_floor_pedals.py` so the two are not confused.
- **`Source/StageScene.cpp`** (the stopped 3D room, in `build-drums` until the cleanup's step 3) walks spots by kind. A new kind `pedal` reaches it only if step 3 here lands first; it should not.
- **`docs/amp-looks-plan.md` Phase 2** (the look-alikes leave) also changes `Catalogue::read` and the board spots. One after the other, either order.
- **The Windows port.** `StageArt.h` is shared; `Source/win/StageArtWin.cpp` shows no pictures until W6. The tint is written once, for both (section 8).
- **The stage-artist's uncommitted work**: 616 new and 50 changed pictures under `Assets/stage`, `art/nam_board.py`, `art/pedals.py`, `art/stage_catalogue.py`, `art/items.json`. Step 0 settles it.

## 12. Tests

Each run once by its builder; names are proposals.

| Test | Checks |
|---|---|
| `Tests/amp_looks.py` (the table, `--test-looks`), plugin-host | A real board gives its pedals in order with the right body and paint; reordering changes the list and not `board`; the Boost is two knobs in Slate; a pedal with no look has the knobs its settings hold, in Cream; an unknown paint is Cream (both as the Pedals page); more than six gives six and `nam_board_6`; six is at least what the amp can hold (`amp::pedalPlaces + 1` today); a picture-only board gives the first n of the set, each in its own paint drawn by the instrument's uid; `none`, No amp and a look-alike give none; `everyItem` |
| `Tests/stage_leads.py`, ux-designer | Its made-up catalogue with the `pedals` block: pedals, chain and leads all or nothing; a body's picture missing at one spot draws none of the three; a chain missing, the same; the catalogue without the block gives today's pieces exactly |
| New `Tests/stage_floor_pedals.py`, qa-tester | The shipped catalogues, a made-up band, a guitar on the built-in amp with the Boost and three made-up pedals of different knobs and paints. The pieces at every place of both rooms; a reorder swaps bodies and paints and moves no lead; a repaint from the Pedals page shows at the Stage's next look; the colour of the picture at each pedal's paint is the paint's hue; standby fades the pedals. One picture of each room **looked at**. The picture-only set needs a plugin that is not the built-in amp: skipped unless the tests' own plugin cache is filled |
| The art's truth and catalogue check, stage-artist | Six pedals in six paints at one place per room, rendered whole and put together the app's way: the difference, as the catalogues' other truths. Every place has six spots and four bodies with both files; the shared shadow and hit exist; every body's enclosure and jacks agree; no lead picture crosses a spot; `geometry` is unchanged |
| `Tests/stage_still.py` and `Tests/stage_rooms.py`, qa-tester | One run each before and after: the decoded megabytes and the milliseconds for a picture, reported. No pass mark until there are figures |
| `Tests/phone_looks.py`, `Tests/amp_picker.py` | Unchanged, run once: the phone and the sidebar still say the count |

## 13. Threads and real time

Nothing here runs on, or is read by, the audio thread. `looks::askedFor` reads the amp's board on the message thread, as it does today for the count. The paint is worked out on the art's own low-priority thread from plain values handed to it. No lock, parameter, node or buffer of the engine is touched. `docs/realtime-rules.md` was not needed and was not reread for this.

## 14. Trade-offs, said plainly

- **Leads by count** is the cheapest scheme that is right, and it rests on one rule: every pedal body is the same box with the same jacks. A pedal of another shape later is not just a new body.
- **Each body rendered alone** means no shadow of one pedal on the next. At 10 to 40 points wide this was judged not worth a picture per neighbour.
- **Metal caps on every room pedal** means a player who chose black or cream caps does not see them in the room. They see them on the Pedals page.
- **The lift** means a paint is a little lighter in the room than on the Pedals page. Without it the dark paints cannot be told from the floor.
- **Reverb and delay in the one chain** is wrong as wiring and right as a picture of what the player has.
- **The same pictures for real and picture-only pedals** keeps the honesty problem `docs/amp-looks-plan.md` section 6 already names. Slate for the picture-only set, against the player's colours for the real ones, makes it a little better than it was.
- None of this costs latency or stability. For a beginner it is simpler: the floor shows what their Pedals page has.

## 15. Points for the owner

1. **Knob caps.** Every pedal in the rooms has the metal caps, whatever caps the player chose (black ones cannot be seen on the dark floor; following all three would triple the pedal pictures). Recommended. Yes?
2. **Reverb and delay, later.** They lie in the same line, at the amp's end, joined in the one chain, not wired back from the amp. This decides the leads now. Recommended. Yes?
3. **The picture-only pedals** (any other plugin) stay all in Slate, so they look generic beside real ones. Recommended. Or a few colours?

**The owner's answers (2026-12-15):** 1. Yes, metal caps for every room pedal. 2. Yes, reverb and delay later lie in the same line at the amp's end, in the one chain. 3. **No: the picture-only pedals are "a random pedal board, different colours for each pedal".** So each picture-only pedal gets its own paint from the twelve, chosen at random but fixed per instrument (seeded by the instrument's id, so the same player always shows the same colours and a redraw never changes them), no two neighbours alike; the knob layouts stay the fixed set. Section 6's "all Slate" and its tests change to this. And: "Start trial and Looks code" (step 1's trial at g1 and eq2, and plugin-host's Looks work).

**Decided while step 2 was built (the coordinator, 2026-12-15; `Source/Looks.h`, `Tests/amp_looks.py`):**

- **The seed is the instrument's `uid`** (`Member::uid`), not its number: the number changes when a saved player comes back, the uid stays with the instrument through a quit, a redraw and a return.
- **The lot picks by a paint's place in the table** (`Assets/amp/page.json`, `board.paints`). With the twelve, an instrument's four picture-only pedals all differ. A thirteenth paint, or the table put in another order, gives every picture-only instrument other colours, once. Accepted.
- **The floor never disagrees with the Pedals page.** Section 3 said Slate for a paint the app does not know and one knob in Slate for a pedal whose file is not on this Mac; the page draws Cream for the first (`board::paintOf`) and the knobs the pedal's settings hold, in Cream, for the second (`Page::artOf`). The floor now does the same in both cases. Section 12's two test rows read so too.
- **The Amp page still reads the table itself.** `amp::paints()` is made from the page's own reading of `page.json`, so there is one reading; the page's drawing code was not changed to call it.

Not asked, decided by the artist's trial unless the owner wants a say: whether the Boost needs a body of its own; how much lighter the paints are drawn in the room.

## 16. Read, and not checked

**Read:** `docs/amp-looks-plan.md` (sections 1, 2, 4 to 10, 13, 14, 17), `docs/cleanup-old-stage.md` (sections 1, 2, 5.3, 7), `docs/nam-plan.md` (the Phase 8 note); `Source/Looks.h/.cpp`, `Source/StageArt.h`, the parts of `Source/StageArt.cpp` that read `stage.json`, lay out a rig and decode a layer (as it stood on 2026-12-15, while another session was editing it); `Source/Amp.h` (`PedalLook`, `BoardEntry`, `pedalPlaces`); where `Source/GearRoom.cpp`, `GearSidebar.cpp`, `StageRoom.cpp`, `Remote.cpp` and `Assets/remote.html` use the board; `art/nam_board.py`, the uncommitted changes to `art/pedals.py` and `art/stage_catalogue.py`, the board's part of `art/amp_page.py`, the heads of `art/brighten.py` and `art/stage_grade.py`; both `stage.json` files and `Assets/amp/page.json`; the heads of `Tests/stage_leads.py`, `stage_pedals.py`, `stage_still.py`, `amp_looks.py`. The two pictures the owner approved (four counts at one place close up; the sixteen stacks at `g1`) were looked at.

**Not checked:**

- Whether six pedals fit the floor kept clear at all ten places, and whether spot 1 and the meeting point can stay. That is step 1, and it decides whether 80 lead pictures are rendered again.
- Whether the Boost's own model looks different from the two-knob body at room size. `page.json` says it is layout 2; `art/nam_board.py` builds it from its own function.
- Whether one render can give a body's paint passes and its other parts together. The render estimate gives both cases.
- That the room's view really is exact as a table per channel for the tint; `art/brighten.py` says so for Blender 3.6 and checks it for its own use. The truth of step 1 checks it for this one.
- How the neutral grade's fade in the highlights should be folded into `gain`. The artist's, held by the same truth.
- The megabytes of the new pictures and every figure of section 10 marked as an estimate. Nothing was rendered or measured.
- How `StageRoom` and `GearRoom` draw outlines and find the piece under the pointer, beyond the lines that name `.board`. The ux-designer reads them for step 3.
- That a pedal's repaint reaches the rooms today without a new hook (section 9).
- The band's data folder was not read. No test copy was started; port 8750 was not touched.
