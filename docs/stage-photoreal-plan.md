# A photoreal Stage: plan

**Revised 2026-12-09: read section 8 first.** The owner changed direction after trying phase 2: a smaller room, a head-on home view, and a camera that moves to each player. Section 8 replaces 1.3, the singer's fallback in 1.4, the orders in 1.5, 2.1's requirements, 2.2 (one camera), 2.6 and 3.3; where it and an older section disagree, section 8 wins.

Plan only. Nothing here is built, rendered or installed. Written 2026-12-08 by the architect from `docs/competitive-research.md` (section A, commit a6ae405), `Design/03-stage.md`, `Source/StagePanel.*`, `RoomComponent` in `Source/MainComponent.*`, `Source/Art.h`, `Source/Engine.*`, `art/render.py`, `art/models.py`, `Assets/sprites.json` and `Assets/models/CREDITS.md`.

The owner's ask: a Stage as photoreal as Superior Drummer 3, "a completely real feeling Live Room that a band would record in". Redoing the whole Stage and how players are added is allowed.

## 0. Where this starts

### Decided by the owner (relayed 2026-12-08)

| Decision | Consequence for this plan |
|---|---|
| **No budget.** No bought assets, no paid artist or photographer | Everything is free assets plus our own modelling by script in Blender. Section 2.9 says what that is |
| **A generic studio**, with its look taken from a survey of real live rooms | The room's dimensions, camera, floor plan, materials and dressing come from `Design/research/studio-live-rooms.md` (the room brief; being written, not in the repo yet). This plan does not invent them: every such value is a parameter marked *per the room brief* |
| **An acoustic drum kit** on the riser | The kit is an acoustic kit, modelled by us (2.9). No e-kit |
| **The app may one day be shared beyond the band** | Every shipped picture must come from assets licensed for commercial use and redistribution inside an app: CC0 preferred, CC-BY only with attribution shown in the app. The two non-commercial models are replaced (2.10). No GPL code ships in the app (2.11) |
| **Blender may be used and installed** | Blender 3.6.0 is already at `/Applications/Blender.app` (dated June 2023; I read its `Info.plist`, I did not run it). The research's "not found" was wrong. The proof is planned for 3.6 (section 5) |

One point to confirm: "generic" and "modelled on a real room" are read here as *a room of our own that follows the brief's proportions, plan and dressing*, not a named replica of one studio.

### The approach, in one paragraph

Option (b) of the research: one fixed camera, the empty room rendered once, and every gear item rendered **in the place it stands** with its own shadow, then laid over the room by the app in a fixed back-to-front order. That needs fixed places, so free dragging goes. The app does 2D image compositing only; there is no 3D engine and no GPU work beyond drawing images.

### What this does not promise

The pipeline makes gear sit in the room correctly: right perspective, right light, shadow on the rug it stands on, contact darkening. How *good* the picture looks is then set by the room, the models, the materials and the lighting. With no budget those are made by script and from free assets. Expect a clear step up from today, and a believable rendered studio. Reaching Superior Drummer's level is not certain, and the plan has a gate where the owner looks before the full catalogue is rendered (section 6).

---

## 1. The spot model

### 1.1 Words

- A **spot** is a place where exactly one gear item can stand: a kit, a keyboard, a guitar or bass on its stand, an amp, a vocal microphone.
- A **station** is one player's place in the room: a small fixed group of spots (for a guitarist: two stands, one amp, one microphone).
- An **item** is one piece of gear with a picture: "Stratocaster on a stand", "Tone King, cream", "Nolly rhythm head on lead cab", "Blue kit".

"Station" and "spot" are design and code words. What the user reads is the ux-designer's choice and goes in the glossary.

### 1.2 What a spot is

| Field | Meaning |
|---|---|
| `id` | `<station>.<role>`: `d1.kit`, `s3.standA`, `s3.amp`, `s3.mic`, `v2.mic` |
| `kind` | `kit`, `keys`, `stand`, `amp` or `mic`. It decides which items may stand there: a `stand` takes any guitar or bass, an `amp` any amp rig, and so on |
| `footprint` | The largest item the spot holds (width, depth, height in metres). An item that is larger fails the build (2.7) |
| position | Where its floor point is in the 3D scene, and which way the item faces. *Per the room brief.* Written once in the room's parameter file (2.1) |
| `order` | Its draw order, an integer: larger is nearer the camera. Worked out by the script from the spot's distance along the camera's view, and checked (2.4) |
| `anchor` | Its floor point in the master picture, in pixels. Generated |

A station has an `id` (`d1`), a `kind` (`drum`, `keys`, `stringed`, `vocal`), its spots, a `tagAnchor` (where the player's name tag is drawn, 4.3), a floor decal (3.3) and a place in each instrument's order of preference (1.5).

### 1.3 How many

*Replaced by 8.1 (2026-12-09): six or seven places (the owner's to settle), the riser and floor places that take any player who is not a drummer.*

This is the capacity the room brief must find floor for. The brief may move, rename or regroup them; the counts are the requirement.

| Station kind | Count | Spots in each | For a player who has |
|---|---|---|---|
| `drum` | 2: the riser, and a second kit place | `kit`, `mic` | a drum kit |
| `keys` | 2 | `keys`, `mic` | a keyboard, and no kit |
| `stringed` | 6. The research's "amp line", "bass corner" and "guitar spots" are all this kind; the one beside the riser is first choice for a bass | `standA`, `standB`, `amp`, `mic` | a guitar or bass, and no kit or keyboard |
| `vocal` | 4: three open microphones and the booth | `mic` | only microphones |

14 stations, 36 spots. That seats any band of up to 12 with at most two drummers, two keyboard players, six guitarists and bassists in any split, and singers in whatever is left (1.4). Twelve is the largest band the tests use; the mixer has 23 instrument slots (`Engine::maxSlots` less the Studio's).

### 1.4 More players than spots

Two rules, so that a picture never gets in the way of playing:

1. **A station is only a picture.** Sound, mixes, phones and recording never depend on it. Adding a player is never refused because the room is full.
2. **Overflow is "not shown".** A player with no station plays, is mixed and is recorded as normal. They have their marker (4.3) but no gear in the room, and the marker says so in one grey line (wording: ux-designer). When a station of their kind comes free they take it automatically.

Before overflow, one fallback: a singer may stand at any free station that has a `mic` spot (a stringed, keys or drum station), using only its microphone. So overflow starts at the seventh guitarist or bassist, the third drummer or the third keyboard player.

Items can overflow too. A station shows what it has spots for; anything else a player owns is not shown: a third guitar, a drummer's guitar, a guitarist's keyboard. Player settings says "not shown in the room" on that instrument. Trade-off, stated plainly: a spot for everything would multiply the renders (2.6) for cases the band does not have today. Stand spots can be added to drum and keys stations later with no change to saved data, because the mapping below is a rule, not stored.

### 1.5 How players and their gear map to spots

Only one thing is stored: **which station a player stands at**. Everything else is worked out from the band, by one pure function (`stage::layout`, message thread), so it can be unit-tested with no pictures.

**Which kind of station a player needs**, from everything they own: a kit, then a keyboard, then a guitar or bass, else vocal. (Yash is a singer who owns two guitars: stringed. Mason is a drummer with a microphone: drum.)

**Which station they get** (`Engine::seat`): the first free station of that kind in the preference order for their main instrument. The stringed stations have two orders, one for guitar-first players and one for bass-first, so a bass goes beside the drums first. *The orders are per the room brief.* None free: the singer fallback, then "not shown".

**Which item stands in which spot of their station:**

| Spot | Holds |
|---|---|
| `kit`, `keys` | That instrument |
| `standA`, `standB` | The player's guitars and basses in their list order: first on A, second on B. With three or more, the live one is always shown: if it is not one of the first two it takes B |
| `amp` | The amp of the player's **live** guitar or bass, if it has one (`Member::usesAmp`: Tone King, Archetype Nolly, Darkglass, and "Amp shown" not set to No amp). With nothing live, the first instrument that has an amp, drawn as standby |
| `mic` | The player's microphone (`Engine::micOf`, or the player themselves when they are a singer) |

An audio source (tablet, phone) has no picture, as today.

**A change from today, for the ux-designer and the owner to accept:** today every guitar and bass has its own amp in the backline, a standby one drawn grey. In this plan a station has one amp spot and it shows the amp you hear. John on bass shows his Darkglass; when he switches to guitar it becomes his Tone King. It is truthful and it halves the amp renders. The alternative, two amp spots per station, adds about 144 item-in-spot renders (2.6).

**When gear changes kind.** Adding a guitar to a singer changes the station they need, so they move to a stringed station. That is a visible jump, caused by a deliberate act. Nobody else moves.

### 1.6 What replaces free dragging

Gone: `Member::pos` as a free position, `ampX`, `ampSide`, `Engine::pickSpot`, `updateBackline`, `placeAmp`, `RoomComponent::constrain`, the amp slide, `setFloorLimit` and the picture moving up for the marker lanes.

Moving is now choosing another station, through one engine call:

`bool Engine::setStation (Member& player, const String& stationId)`: allowed if the station accepts the player's kind. A free station: they move. A taken one: the two players swap. A player who was not shown and takes a taken station leaves the other not shown. It changes no sound, marks the session changed (`touch`), and phones see nothing different.

How the user reaches it is section 4.2. Players never move on their own, except for 1.5's change of kind and a not-shown player taking a station that comes free.

Trade-off, stated plainly: the band loses the freedom to arrange the room. They gain a room that looks real, a layout that cannot be knocked out of place, and no overlapping gear. For a beginner this is simpler: there is nothing to arrange.

### 1.7 Data model

```
struct Member
{
    String station;   // on a player (ownerId == 0): the station they stand at, "" = not shown. Only a picture.
    // kept as they are: model, amp, toneKingColour, nollyHead/Cab, darkglassPedal/Cab  (which picture)
    // removed: pos, ampX, ampSide  (their saved values are carried, see 1.8)
};
```

- `Engine::seatEveryone()`, message thread, called wherever `updateBackline()` is called today and after `attach`, `detach`, remove and `applyBandXml`: seats players who have no station, re-seats a player whose kind changed, resolves two players claiming one station (the earlier in `members` keeps it).
- `stage::Plan`: the stations, their kinds, spots and preference orders, read once from `stage.json` (2.5). The engine needs only this small table, no pictures, so the command-line test modes that run without a window still seat players.
- Nothing here is read by the audio thread. No atomics, no locks, no graph change. `docs/realtime-rules.md` is not touched by this feature.

### 1.8 session.xml, scenes, saved players and old sessions

**Written from now on,** on each player's element (`Engine::writeMember`): `station="s2"`. On the root of `session.xml`: `stageRoom="<id>"`, the id of the room the stations belong to, so a later, different room picture re-seats everyone by rule instead of trusting ids that no longer exist.

**Old values are carried, not dropped.** `x`, `y`, `ampX` and `ampSide` are read into a small legacy holder and written back unchanged. The band's installed app is still the old build; if a session written by the new build is ever opened by the old one, everyone still stands where they stood. Drop them one release after the redesign is installed for good.

**Old sessions migrate on load.** A player with no `station` attribute is seated from their old position: in `members` order, each takes the nearest free station of their kind, measuring from their old `x`, `y` to each station's `legacy` point (that station's anchor as a fraction of the old 2:1 picture, a generated field in `stage.json`). No free station of the kind: the normal rule (1.5). *As built (2026-12-08), by the side of the room instead of the nearest point, drummers by the order: `docs/architecture.md` 4.1; no `legacy` field is needed in `stage.json`.* The first time this happens, `session.xml` is copied to `session.xml.before-stations` before anything is written. The migration is one function with a table test (old `x`, `y` in, station ids out).

**Scenes.** A scene stores the whole band through the same `writeMember`, so it will carry `station` too. Rule: **where a player stands belongs to the player, not the scene.** On a scene recall, a player already in the room stays where they are; a player the scene brings in takes the scene's station if it is free, otherwise the normal rule. Without this rule, gear would hop about the room between songs. Old scenes need no rewrite: their players have no `station` and are seated by rule when the scene brings them in. This changes behaviour (today a recall restores positions) and needs the owner's nod (6.4).

**Saved players** (`members.xml`): `station` is a wish, taken if free when they are added back.

**Not in the session:** nothing about the view. The panel's own settings stay in `stage-view.xml`.

---

## 2. The render pipeline

### 2.1 Where the room comes from

The room, the camera and every spot position come from the room brief. To keep them adjustable they live in one parameter file, `art/stage/room.json` (hand-written from the brief): room dimensions, wall and floor materials by name, the treatment and furniture list, the lights, the camera, and each station with its spots (position, facing, footprint) and preference orders. The room is then **built by script from that file**, as `build_room()` in `art/render.py` does today from constants. A scripted room is what "no budget, modelled by us" means in practice, and it keeps every later change (a moved spot, a different lens) a re-run, not hand rework.

What this plan needs from the room brief:

1. Floor for the 14 stations of 1.3, with their spots at least far enough apart that (a) their back-to-front order is the same whatever stands in them and (b) no item casts a noticeable shadow onto another item (soft overhead light makes shadows short; about 0.4 m between footprints is the working figure, to be checked in the proof).
2. One camera from which every spot's largest item is at least about 70% visible when its neighbours hold their largest items. This favours a raised camera over eye height; the brief decides.
3. A horizontal field of view of no more than about 52 degrees across the safe frame, which is about 75 across the master (2.3), so the margins do not look stretched.
4. Fixed things that stand in front of gear (a gobo, the booth glass, an overhead boom) listed as "foreground", so the script can cut them out of the item layers (2.2).
5. Room to spare beyond the safe frame on all four sides: side walls, ceiling and the floor towards the camera must exist in the model.

### 2.2 The camera

*Replaced by 8.2 and 8.3 (2026-12-09): a home view and a view per place, each with its own plate and layers. What this section says about one camera holds for each of them.*

**One camera, fixed.** A second view would be a second catalogue (2.6 doubled); not planned.

Position, height, tilt and lens are *per the room brief*, in `room.json`. Every picture (the room, each item, each shadow) is rendered through this one camera with the same lights and the same colour settings. Cropping happens by render region, never by moving the camera. No depth of field in the render (a soft edge on a layer cannot be composited correctly); if the look wants it, it is a mild grade applied identically to the plate and to every layer by the script.

Changing the camera or the lights later means rendering everything again. That is machine time, not hand work (2.6).

### 2.3 Resolution and margin

Window widths run from 1240 to 2560 points, and Retina doubles the pixels. The room area's shape varies a lot: about 1.06:1 (a 1240 x 900 window with Player settings open at 380) to about 2.8:1 (1240 x 660 with it closed and the markers under the picture, 4.3). A fixed camera cannot zoom out, so the picture is rendered with margin.

| | Size | What it is |
|---|---|---|
| **Safe frame** | 3840 x 2160 px (16:9) | Every spot, with its largest item and its shadow, lies inside it. It is always shown whole |
| **Master frame** | 6000 x 3600 px (5:3) | The safe frame plus margin: 1080 px left and right, and 1440 px of height split between ceiling above and floor below (the split is *per the room brief*; start with 864 above, 576 below). Same camera, larger film |

- The room plate is rendered at the master size. Gear layers are render regions inside the safe frame.
- 3840 across the safe frame is pixel-for-pixel on a 13-inch MacBook Air (about 2670 px of safe frame), a 16-inch MacBook Pro (about 3380) and a 4K display at 2x (3200). A 5K display full screen shows it enlarged by about 1.25; acceptable, and noted.
- The margins cover room shapes from 1.06:1 to 2.78:1. Outside that (only the very smallest window, closed, comes close), the leftover is a soft fade into the window's grey, as the top and sides fade today.

### 2.4 The passes, per item in a spot

For item *I* standing in spot *S*, the script renders two regions and derives three shipped files:

| Shipped file | Made from | Holds |
|---|---|---|
| `layers/<S>/<I>.png` (**beauty**) | Render 1: the item alone, lit by the whole room, the room hidden from the camera, transparent film, "foreground" room objects as holdouts | The item with exact alpha, cropped to its box. Its alpha is the mask: hover and selection outlines are drawn from it (3.2) |
| `layers/<S>/<I>.shadow.png` (**shadow**) | Render 2: the room with the item present but hidden from the camera, against the empty plate | One 8-bit channel: how much the item darkens the room at each pixel (floor, rug, riser, wall), contact darkening included. Cropped to its own, larger box |
| `layers/<S>/<I>.hit.png` (**hit mask**) | The beauty's alpha, grown by about 6 px, holes filled, at quarter scale | One 8-bit channel: the clickable shape. A microphone stand is thin; this makes it easy to hit |

Notes that matter for getting it right:

- **Shadow and beauty are separate files** because they are drawn at different times (2.5): every shadow goes onto the room before any item, so a front item's floor shadow never darkens the item behind it; and standby dims the item, not its shadow.
- **How the shadow is extracted is the proof's first question.** Two candidates: the ratio method `render.py` already uses (floor with the item over floor without), now against the real room instead of a grey test floor; or Cycles' Shadow Catcher pass, which exists for exactly this and is in 3.6. Either way the darkening must be computed **after** the colour transform, on display values, because the app multiplies display values. (Today's script computes it on linear light; that is a small error to fix.)
- **Shadows are grey.** JUCE's 2D drawing has no multiply mode. A shadow is drawn as black with the layer as its alpha, which is an exact multiply for a neutral shadow. Coloured light bounce from an item onto the floor is lost. Accepted.
- **An amp is one item.** A Nolly head on its cab, or a Darkglass pedal on its cabinet, is rendered whole as one rig per combination (16 Nolly, 4 Darkglass, 4 Tone King colours). One beauty, one shadow, one hit mask, like everything else; the head's contact with the cab top is right. If a later plugin has too many combinations (more than about 30), it may be split into a cab item and a head item with the head drawn straight after its cab.
- **Depth is a build check, not a shipped pass.** Occlusion between items is by draw order alone. For every pair of spots whose boxes overlap, the script renders a depth pass with the largest items and fails the build if the nearer spot is not in front everywhere they overlap. Nothing uses depth at run time.
- **The booth** is the one spot seen through glass. Because nothing else overlaps the booth window, its microphone is shipped as an opaque patch (room with it minus room without), not as beauty plus shadow. Phase 4.
- **Truth pictures.** For a few standard bands (the band of three, 8 players, 12 players) the script also renders the whole room with all the gear really in it, and reports the difference from the composite. That is the check that the layer method loses nothing visible.

Build-only files (`.lit`, depth, truth pictures, contact sheets) go to `build-art/`, which `.gitignore` already covers (`build*/`), and never ship.

### 2.5 The index and the compositing order

`Assets/stage/stage.json`, generated, is the one interface between the art and the app:

```
{ "room": "<id>", "blender": "3.6.0", "master": [6000, 3600], "safe": [1080, 864, 3840, 2160],
  "stations": [ { "id": "s2", "kind": "stringed", "name": "...", "tagAnchor": [x, y], "legacy": [fx, fy],
                  "floor": { "file": "stations/s2.floor.png", "box": [x, y, w, h] } } ],
  "prefer":   { "guitar": ["s1", ...], "bass": ["s4", ...], "drums": [...], "keys": [...], "vocals": [...] },
  "spots":    [ { "id": "s2.amp", "station": "s2", "kind": "amp", "order": 40, "anchor": [x, y] } ],
  "layers":   { "s2.amp": { "toneking_cream": { "box": [x, y, w, h], "shadowBox": [x, y, w, h] } } } }
```

Boxes are in master pixels. File names follow from the spot and item ids.

**Order at run time:**

1. The room plate.
2. Room state patches whose state the engine backs (the lit "Recording" sign, phase 4).
3. The floor decal of a station that is being offered or pointed at (3.3).
4. **Every shadow** of every item present, in any order.
5. **Every beauty**, sorted by its spot's `order`, far to near. A standby item is drawn toned (3.1).
6. The hover and selection outlines (3.2).
7. Above the picture, as ordinary components: name tags, then whatever the Stage lays over the room.

### 2.6 How many renders, how big

*Replaced by 8.2 (2026-12-09). The measured figures for the catalogue as built are there.*

Items today: 4 guitars and 3 basses (stands), 24 amp rigs, 2 kits, 1 keyboard, 1 microphone.

| Spots | Items each | Item-in-spot pictures |
|---|---|---|
| 12 stand spots (6 stations x 2) | 7 | 84 |
| 6 amp spots | 24 | 144 |
| 2 kit spots | 2 | 4 |
| 2 keys spots | 1 | 2 |
| 14 mic spots | 1 | 14 |
| **Total** | | **248** |

- About 500 region renders (two per picture), one plate, 14 floor decals, the depth checks and three truth pictures. The research guessed 100 to 150 pictures; the difference is the 16 Nolly combinations in six amp spots and two stands per station.
- **Render time: unknown until the proof measures it.** Regions are small (a guitar is about 5% of the frame), so a night on one Mac is the working guess. Never while the band is playing: this Mac is a fanless MacBook Air, and hours of rendering will heat it and slow everything else.
- **App size: about 90 to 140 MB more** (guess, from today's sprite sizes: about 0.3 MB of PNG per beauty, 0.05 per shadow, a 6 to 9 MB JPEG plate). About 760 files.
- **Not in `BinaryData`.** Today's pictures are compiled into the program. A hundred megabytes cannot be; the stage folder is copied into the app bundle's `Resources` by CMake and read from disk. (`deploy.sh` copies the whole bundle, so it should need no change. Not verified: I did not open `deploy.sh`.)
- **Git.** Each full re-render adds its size to the repository's history. Commit the catalogue at milestones only, never proof output. (`Assets/models` is already 265 MB in git.)

### 2.7 Adding a gear item later

1. Get or make the model. Record its source and licence in `art/items.json` (2.10); a licence outside the allowed list fails the build.
2. Prepare it: real size, floor point at the origin, facing the camera side, materials set.
3. Add its entry to `art/items.json`: id, kind (which spots take it), footprint, finish variants (a Tone King colour is a material swap, not a new model).
4. Run the script for that item. It renders the item in every spot of its kind, extracts shadows and hit masks, runs the checks (fits the footprint, inside the safe frame, shadow not cut by its box, order still valid), updates `stage.json` and `credits.json`, and writes a contact sheet.
5. Look at the contact sheet.
6. Add the one line of C++ that says when this item is shown (`art::itemFor (const Member&)`, the successor of `art::sprite` / `ampSprite` / `ampHead`).

No layout code changes, and no other item is rendered again.

### 2.8 Script and hand

| By hand (by the art owner, in files that are kept) | By script |
|---|---|
| `art/stage/room.json`, from the room brief: the room, camera, lights, stations and spots | Building the room scene from it |
| Model preparation and materials; our own models are themselves scripts, like the amps in `render.py` | Every render: plate, beauty, shadow source, decals, depth checks, truth pictures |
| The look: light levels, exposure, the grade | Crop boxes, shadow extraction, hit masks |
| Looking at every contact sheet. A render nobody looked at is not checked | All checks in 2.4 and 2.7; `stage.json`; `credits.json`; contact sheets of standard bands at 1240, 1440 and 1920 |
| `art/items.json`: sources and licences | The list of files CMake copies |

### 2.9 Where the assets come from (no budget)

Licences checked on 2026-12-08 where it says so; everything else must be checked per asset before use and recorded.

| Need | Source | Licence | Notes |
|---|---|---|---|
| Floor, wall, plaster, fabric, carpet, wood, metal textures | **Poly Haven** | CC0 for all its HDRIs, textures and models ([polyhaven.com/license](https://polyhaven.com/license), checked) | Already used (`art/fetch_room_assets.py`) |
| The same, wider choice (acoustic fabric, foam, tolex-like leather, grille cloth) | **ambientCG** | CC0 for its materials, models and other assets ([docs.ambientcg.com/license](https://docs.ambientcg.com/license/), checked) | Not used yet |
| Rugs | The Met's open-access photographs via Wikimedia Commons | CC0 | Already used |
| HDRIs | Poly Haven | CC0 | The room is closed and lit by its own lamps, so an HDRI is needed only if the room brief has a window to outdoors, and for looking at models on their own |
| Furniture and small props (a sofa, lamps, stools, a plant) | Poly Haven models | CC0 | Check what exists per prop. A search found only a ukulele among instruments there, so **instruments do not come from Poly Haven** |
| Guitars, basses, keyboard, microphone | The CC-BY 4.0 Sketchfab models already in `Assets/models` (see 2.10) | CC-BY 4.0: commercial use and redistribution allowed with credit | Kept for now, with credit in the app. Any new Sketchfab model: CC0 or CC-BY only, checked on its page and in its file |

**Never used:** NonCommercial (NC), NoDerivatives (ND), ShareAlike (SA), "editorial", "personal use", store or "standard" licences, or anything whose licence cannot be shown.

**What we model ourselves,** by script, as the Tone King, Nolly and Darkglass rigs are modelled in `render.py` today:

- The room: walls, floor, ceiling, the drum riser, acoustic panels, bass traps, diffuser, ceiling clouds, gobos, the booth front, the control-room window, doors, the stage box, lamps. All *per the room brief*.
- **The acoustic drum kit** (shells, hoops, lugs, heads, cymbals, stands, pedals, throne). A kit is mostly cylinders and tubes, which suits scripted modelling, and it is the most important single item for the Superior Drummer comparison. Finishes are material variants.
- Amps (exist), stands for guitars (exists), microphones, keyboard and its stand, boom and short microphone stands.
- Session dressing: cables (a `cable()` helper exists), pedalboards, DI boxes, headphones on a hook, a music stand.
- A generic four-string bass, to replace the Rickenbacker (2.10). Later, generic guitars of our own, so the credit list and the brand question (below) go away.

**Brand shapes and names.** The kept models are named after real products (Stratocaster, Les Paul, ES-335, Fender PJ Bass, Yamaha), and our amps copy the look of the Neural DSP plugins. A Creative Commons licence covers the model's copyright, not a maker's trademark or the shape of a headstock. For a band's own use this does not matter. Before the app is shared, the owner should decide whether to remove logos and use our own generic shapes. This is a flag, not legal advice.

### 2.10 The two non-commercial models, and credits

| Model | Licence | Replacement |
|---|---|---|
| Rickenbacker 4001 (`Bass/Rickenbacker4001`) | CC-BY-NC-SA 4.0 | Removed from the catalogue. The third bass becomes a bass we may ship: our own generic four-string, or a CC0 or CC-BY model found and checked. Until then basses offer two models, and a saved `model` of 2 on a bass shows the PJ Bass. "Rickenbacker 4001" leaves `art::models` |
| Black drum set (`Drums/drum_set.glb`) | CC-BY-NC 4.0 | Removed. "Black kit" stays as a choice and becomes a black finish of the kit we ship: first the CC-BY blue kit with black shells (a changed material, credited as changed), then our own kit in both finishes. A saved `model` of 1 on drums keeps meaning "Black kit" |

- Both are replaced **before the first full catalogue is rendered** (phase 1), so no layer made from them ever exists. Their old sprites (`bass_ric4001.png`, `drums_black.png`) leave the app with the old Stage, and must be out before any copy is shared.
- The two files are deleted from the working tree then. They remain in git history; rewriting history is not proposed.
- **Credits in the app.** CC-BY needs the credit where the user can find it. The app has no About or Credits window today (none found in `Source/`). The script writes `Assets/stage/credits.json` from `art/items.json`, and a small Credits window shows it (ux-designer). `Assets/models/CREDITS.md` stays the human record.

### 2.11 No GPL code in the app

Scripts that use Blender's Python module must be GPL if they are published; Blender's output is not covered by it (`docs/competitive-research.md` A.4). So:

- Everything that imports `bpy` lives in `art/` and is a build tool. CMake never compiles, bundles or copies anything from `art/`.
- The app reads only what the tools write: PNG, JPEG and JSON. `stage.json` is data.
- If the repository is ever published, `art/` carries its own licence note. The app's code is unaffected.
- Outside this plan, and not checked here: sharing the app also depends on the licence of JUCE itself.

### 2.12 Blender 3.6 or newer

`art/render.py` is written for Blender 3.x: it sets Principled BSDF inputs by their 3.x names ("Clearcoat", "Specular", "Sheen", "Emission") and uses `Mesh.use_auto_smooth`. From the release notes as I know them, 4.0 renamed those inputs and 4.1 removed `use_auto_smooth`, so the script runs on 3.6 as it is and needs porting for any 4.x or 5.x.

| Topic | In 3.6 | Newer |
|---|---|---|
| Shadow catcher | Yes, with its render pass (Cycles has had it since 3.0). The older "Shadow" pass was removed in 3.5; do not use it | Nothing needed |
| Denoising | OpenImageDenoise on the CPU | 4.1 runs it on Apple Silicon GPUs ([4.1 Cycles notes](https://wiki.blender.org/release_notes/4.1/cycles/)). Faster, similar quality. Our renders are small regions, so the gain is minor |
| Colour | Filmic | AgX from 4.0, with gentler bright highlights (lamps, chrome). This changes the look of everything, so it is a choice to make once, before the catalogue |
| Materials | Principled v1 | The 4.0 Principled has better coat and sheen: a small gain on lacquer and tolex |
| Light linking (4.0) | No | Not wanted: every layer must be lit exactly as the plate is |
| 5.x | | Its Cycles headline is volume rendering ([5.0 notes](https://developer.blender.org/docs/release_notes/5.0/cycles/)); nothing we need. More script changes to port |
| This Mac | **Unknown.** 3.6 is older than the M5 chip and this macOS. Whether its Metal renderer works here is the proof's step 0; the script already has a CPU switch | Better odds on new hardware |

Recommendation: **the proof on 3.6.** If 3.6's GPU renderer fails or is very slow on this Mac, or the owner wants AgX, port the script and move once, before the full catalogue. The plate and every layer must come from one Blender version: `stage.json` records it and the script refuses to add layers with another. Homebrew offers 5.3.1 (per the coordinator; whether it would replace the 3.6 app or sit beside it is not checked). I have not installed or upgraded anything.

---

## 3. The runtime

### 3.1 How the room is drawn

`RoomComponent` keeps its name and its place in `StagePanel`, and most of its hooks (`select`, `setHover`, `onPick`, `onSelectionChanged`). It loses its child `MemberComponent`s, the mats, the backline and all layout arithmetic.

New, in `Source/StageArt.h/.cpp`:

- `stage::Plan` (1.7) and `stage::layout (engine)`: which item is in which spot, as a plain list. No pictures; unit-testable.
- `stage::Art`: reads `stage.json`, and owns one background thread ("Live Room stage art", low priority) that decodes files and builds pictures. Nothing is decoded on the message thread, and nothing here goes near the audio thread.

Drawing works from **one composite**:

1. When the list from `stage::layout` changes (someone added, moved, switched live, changed amp), or the room area changes size, or the window moves to a display of another scale, the room asks `stage::Art` for a new composite: the plate's visible part, the shadows and the beauties (2.5 steps 1 to 5), scaled once with high quality to the room area's exact device pixels.
2. The thread builds it and hands it to the message thread. Until it arrives, the old composite is drawn stretched to the new size, so resizing stays smooth and sharpens a moment after it stops (about 150 ms after the last change).
3. `paint()` draws that one image, pixel for pixel, then the outlines (3.2). No scaling, no filtering, no per-item drawing in `paint()`.

The room itself has nothing that moves at 30 Hz (meters are in the markers), so it repaints only when something changes.

**Standby** is a toned copy of the item's beauty, made on the thread as part of the composite (as `standbyPicture` does today). Its shadow stays. How standby should look in a photoreal room is the ux-designer's: grey and half transparent, as today, will look like a ghost.

**The room's own tone.** `Design/03-stage.md` section 2 dims the room to 42% colour and 46% brightness and the gear to 80%. That fights the goal. The three constants (`roomColour`, `roomBrightness`, `gearTone`) go, and the picture is shown as rendered. The spec change is the ux-designer's (6.2).

### 3.2 Hover and selection from masks

- **Hit testing.** The pointer's position is mapped into master pixels. The items present are tested front to back against their hit masks (quarter scale, kept in memory, under 1 MB for a full band). The first hit gives the instrument and its player. No hit: the floor decals of empty stations are tested (3.3). Nothing: empty floor, which deselects as today.
- **Outlines.** For each item present, the thread also makes an outline image from the beauty's alpha at view size (the alpha grown by about 2 px, minus itself): one 8-bit channel. `paint()` draws it filled with a colour: the selection colour on the selected instrument's item and its amp, fainter on the rest of that player's gear; fainter again for hover. This replaces the ellipse on the floor, which was a flat shape on a perspective floor.
- **Hooks that change shape.** `onActivate` and `onContextMenu` pass a `Component*` today (the `MemberComponent`, to place a menu). They pass the item's screen rectangle instead; `StagePanel::showCommandMenu` and `activate` follow.

### 3.3 Empty stations: offering a place

*Changed by 8.0 and 8.4 (2026-12-09): a free place shows bare floor (the house kit on the riser stays), so the floor patch is its only target.*

Each station has one extra render: a **floor decal**, a soft patch of light on the floor where its gear would stand, in the room's perspective (14 small one-channel files). It is the empty station's hit area and its picture:

- Pointer over an empty station: its decal shows faintly with a small "+" label (wording: ux-designer; the research suggests "Add a bassist here"). A click opens the Add player sheet with that station as the wish and its kind chosen.
- While the Add player sheet is open, or while a player is being dragged: every free station that would take them shows its decal.
- Otherwise empty stations show nothing. The room stays a clean picture.

The decal can also sit under the selected player's gear as the selection's floor glow, if the ux-designer wants one.

### 3.4 Performance and memory

- **GPU:** none beyond what drawing one image costs. No shaders, no 3D, no animation timer.
- **CPU:** a composite at 2880 x 1500 px should take well under a quarter of a second on the background thread (guess; the proof measures it). It runs only on a change, on one low-priority thread.
- **Memory**, steady state, guess for a 12-player band on a Retina laptop: the composite 18 MB, a half-size plate kept for quick resizes 21 MB, decoded layers in use about 35 MB, outlines and hit masks under 5 MB. **About 80 to 100 MB; a hard cap of 150 MB** on the decoded-layer cache (least recently used out first). The full plate (86 MB decoded) is decoded only while a sharp composite is being built, then released.
- Why the cap matters: this Mac has 16 GB and Superior Drummer holds several. If the system starts swapping, the audio suffers. The proof reports the real figures.
- **Start-up:** the room appears as soon as the plate and the present layers are decoded (a few dozen files). Until then the Stage shows the window grey, not a wrong picture.

### 3.5 Narrow windows

One rule replaces "the room crops its sides before it shrinks" and "the room zooms out before a player would leave the view":

> The safe frame always fits whole in the room area and is as large as it can be. The rest of the area shows the master's margin. Where the margin runs out, the picture fades into the window's grey.

All spots are inside the safe frame, so nobody is ever cropped, at any size, and nothing moves relative to the room when the window changes shape. At the smallest case (1240 wide, Player settings open, markers under the picture: about 860 x 440 points) the safe frame is about 780 points wide and a guitar about 130 points tall: small, still readable. Name tags (4.3) shorten before they would touch.

---

## 4. What changes for the user

The designs here are recommendations to the ux-designer, who owns `Design/03-stage.md`; the beginner-advocate reviews before anything is built.

### 4.1 Add player

- The sheet is unchanged. After **Add**, the player appears at the first free station for what they play. No new field.
- New: clicking an empty station in the room opens the same sheet with that station as the wish (3.3). If the user then picks an instrument that station does not take, they are seated by rule.
- Room full for their kind: the player is added and works; their gear is not shown, and their marker says so (1.4).

### 4.2 Selecting and moving

- Click a guitar, kit, amp or microphone: that instrument and its player are selected, outlined by their real shapes; Player settings opens. Double-click, right-click, empty floor and Escape work as today.
- Left and Right step through players in station order, left to right.
- **Moving.** Recommended one home: a **Stands at** menu in Player settings' Player section, listing the stations of their kind ("free", or "swap with *Name*"). Dragging a player's gear in the room is the quick way to the same thing: the gear does not follow the pointer (it is a rendered picture and would look wrong anywhere else); the player's name tag does, the stations that would take them light up, and a drop on one moves or swaps. This keeps moving reachable by keyboard and visible in a menu.
- Dragging an amp along the wall is gone. "Amp shown" stays where it is.

### 4.3 The status markers

They leave the floor so the picture is not covered. Recommended:

- **A band strip under the room**, above the help line: the markers as they are now (header with the Mix link, one row per instrument with live light, name, R, M, meter and clip light, and the warning lines), in **one row**, ordered left to right as the players stand. Widths by today's rule (168 to 240). When they do not all fit, the strip scrolls sideways, and selecting a player scrolls their marker into view. It never takes a second row, so the room keeps its height.
- **A name tag in the room** at each occupied station's tag anchor: the player's colour, their name, and a dot when they have a warning. Small, fixed in place, never overlapping (the anchors are checked by the script at the smallest window). A click selects. This is what tells you whose guitar is whose without pointing at it, and it keeps a warning visible from the drum stool even when that player's marker is scrolled out of the strip.
- **Gone:** the lanes on the floor, the leader lines, the rule that pushes gear back above the lanes, the picture moving up. Pointing at a marker still outlines that player's gear, and the reverse.
- "Not being recorded: ..." moves from over the back wall to the strip.

Trade-off, stated plainly: with more than about seven players at 1240, some markers are off screen until scrolled. The tags cover names and warnings; meters for the hidden ones are a scroll away. Today's lanes show everything at once but cover up to half the room.

### 4.4 Player settings

- New row: **Stands at** (4.2).
- An instrument the station has no spot for says "not shown in the room".
- **Amp shown** keeps its choices. Its help gains one sentence: the room shows the amp of the instrument that is live.
- A drum kit's model choice (Blue kit / Black kit, `Member::model`) keeps working, by a new picture.

### 4.5 The phone

- **Nothing changes on the phone page.** The phone shows no room, and where a player stands is a Stage setting on the Mac.
- `/state` gains one read-only field per player: `members[].station` (the id, or `""`). It costs a few bytes and lets tests check seating over HTTP. **No new command.** A player added from a phone (`addMember`, `addSaved`) is seated by the engine like any other.
- The `amp` command is unchanged (it sets which amp picture).
- **Must not break:** the phone page loads `/art/toneking_<colour>.png` and `/art/nolly_head_<name>.png` by name from `BinaryData` (`Assets/remote.html`, near lines 2296 and 2540). Those eight pictures stay in `BinaryData` under those names when the other sprites leave.

---

## 5. The first proof step

**Question it answers:** does a guitar and an amp, rendered in place and composited by the app, sit in the room well enough to commit to the catalogue? It tests the *method* with today's room and models. It does not test the final look; that needs the room brief and the new models.

**What is made:** one guitar on its stand and one amp, in two spots, composited into the room and seen in a test copy next to today's picture.

**Exactly what it needs:**

| Need | Detail |
|---|---|
| Blender | 3.6.0, already at `/Applications/Blender.app`. Nothing to install. Run headless: `/Applications/Blender.app/Contents/MacOS/Blender -b -P art/render_stage.py -- ...` |
| Step 0 | Does 3.6 start on this Mac and render a 64-sample test on the GPU? If the GPU fails, the script's CPU switch. Record the time either way |
| Assets | Already in the repo, nothing downloaded: the room from `build_room()`, the Stratocaster (CC-BY, on the scripted stand) and the cream Tone King (our own script) |
| Camera | Today's (`CAM_POS`, `CAM_AIM`, `CAM_LENS`), so the comparison with today's Stage is like for like. The plate at twice today's size, 5120 x 2560 |
| Two spots | One on the left rug (the shadow must fall on the rug's pattern) and one on bare floor at the back right near the wall (a different angle to the camera and different light). Each: the stand, with the amp about a metre behind it. These are proof positions only, not the room brief's |
| A script | `art/render_stage.py`, proof size: the plate; for each of the four item-in-spot pictures a beauty and a shadow by **both** candidate methods (2.4); hit masks; a small `stage.json`; one **truth** render per spot with the guitar and amp really in the room; and a contact sheet that composites the layers with numpy and shows composite, truth and difference side by side |
| Output | To `build-art/proof/` (ignored by git). Nothing in `Assets/` changes |
| App | On a throwaway branch off `redesign`: a minimal compositor in `RoomComponent` that, in a test copy only and only when `LIVEROOM_STAGE_ART=<folder>` is set, draws the plate, the shadows and the beauties from that folder with the hover outline, in place of the usual room. The variable is ignored outside a test copy |
| Test copy | Built in `build-drums`, started and stopped through `Tests/lr.py`, silent, one at a time. `Tests/stage_proof_shots.py` takes pictures at 1240 x 760 and 1440 x 900 (and 1920 x 1080 if the display allows), each beside today's Stage |
| Not needed | No purchase, no download, no new model, no engine or session change, no phone change, no `deploy.sh`, nothing on port 8750 |
| When | Not while the band is playing: the render loads the Mac |

**What it reports:**

1. The pictures, looked at: does the gear stand on the rug and the floor, or float? Do the two spots show different angles and light?
2. Composite against truth: the difference in and around the items, and which shadow method is closer.
3. Whether any edge of a layer's box can be seen.
4. Whether the hover outline follows the shape, and a click on a thin stand lands.
5. Measured: render seconds per layer (and so the catalogue's time), megabytes per layer (and so the app's size), composite time and memory at 2880 px wide.
6. Whether 3.6's GPU renderer works on this Mac.

About 3 to 5 working days: the art owner for the script and renders, the ux-designer for the compositor, the qa-tester for the pictures, then the beginner-advocate and the owner to look.

---

## 6. Phasing, owners and risks

### 6.1 Phases

| Phase | What | Gate |
|---|---|---|
| **0. Proof** (section 5) | The method, with today's art | The owner looks: go on, or stop |
| **1. Design** | The ux-designer revises `Design/03-stage.md` and its mockup for stations, the band strip, name tags, Stands at, empty-station offers, standby and the undimmed room. The room brief lands. The beginner-advocate reviews | The owner approves the design |
| **2. The structure, with today's models** | Engine: `station`, seating, migration (1.7, 1.8). Art: `room.json` from the brief, the scripted room, the two non-commercial models replaced, the full catalogue rendered. App: the compositor, hit testing, outlines, the strip and tags, Credits. `/state.station`. Tests | QA at 1240, 1440 and 1920 with 1, 4, 8 and 12 players; the beginner-advocate's final pass; the owner looks. This is the point to judge the look before spending on phase 3 |
| **3. The look** | Our own drum kit, the generic bass, better materials and lighting, session dressing per the brief; decide Blender version and colour transform; render the catalogue again. No app code | The owner looks |
| **4. Polish** | The "Recording" sign lit by the recording state, the booth, per-station dressing shown when occupied (cables, a pedalboard, headphones), more stand spots if wanted | |

The order follows the project rule: architect plans, ux-designer designs, beginner-advocate reviews, owners build, qa-tester tests, beginner-advocate's final pass.

### 6.2 Owners

Nobody owns art today. **Recommendation: a new agent, `stage-artist`,** owning `art/`, `Assets/stage/`, `Assets/models/` and its credits, `art/stage/room.json`, the render script, the licence record and the contact sheets. Creating an agent is a change to the project's configuration, so it is the owner's to make. Until then, the nearest fit is the ux-designer for the look with the architect holding the pipeline, which will be slow.

| Owner | Has |
|---|---|
| architect | This plan; the spot model; `stage.json`'s shape; the session and migration rules; `docs/architecture.md` (sections 4, 8, 9) and `docs/protocol.md` (section 5) when it is built; review of the engine change |
| stage-artist (new) | Everything in section 2; the proof's renders |
| product-researcher | The room brief, `Design/research/studio-live-rooms.md` |
| ux-designer | `Design/03-stage.md` and its mockup; the glossary's new words; `RoomComponent`, `StageArt`, `StagePanel` and the Credits window; the engine's seating code (it is band data, not audio), reviewed by the architect |
| companion-sync | `station` in `/state`; keeping the phone's `/art` names |
| mobile-app | Nothing to build; confirm the amp pictures still load |
| qa-tester | Seating and migration table tests; the Stage tests reworked (below); pictures at each size and band; memory and composite time |
| beginner-advocate | The design review and the final pass |
| audio-engine, plugin-host, studio-features | Nothing. No audio-thread code changes |

### 6.3 Risks

| Risk | What we do about it |
|---|---|
| **The look falls short of Superior Drummer.** The pipeline is sound, but scripted models and free assets set the ceiling | The proof, then the owner's look at the end of phase 2 before phase 3 is spent. The kit gets the most effort |
| **Stage 3b's work is partly thrown away:** lanes, leaders, the lane-driven picture. `Tests/stage_tab.py`, `stage_shots.py`, `stage_edges.py` and `one_home.py` (about 970 checks between them) test those | Accepted by "redo the whole Stage". Budget the test rework in phase 2 |
| Missing shadows between items, or a wrong overlap | The spacing rule (2.1), the depth check (2.4), the truth pictures |
| The catalogue multiplies with each plugin that has many amp combinations | Whole rigs up to about 30 combinations, split parts beyond (2.4) |
| Memory on a 16 GB Mac beside Superior Drummer | The 150 MB cap; measured in the proof |
| The band's session | The one-time backup, the carried old values, a table-tested migration (1.8) |
| Blender 3.6 on this Mac; script drift between versions | Step 0; one version per catalogue, recorded in `stage.json` (2.12) |
| Rendering heats the rehearsal Mac | Never during a session; the output is files, so any Mac can render |
| A licence slips in | The build fails on any licence outside the list; credits are generated (2.9, 2.10) |
| Players do not understand "not shown" | Plain words on the marker and in Player settings; the beginner-advocate's review |
| Repository size | Commit the catalogue at milestones only |
| The room brief asks for something this plan cannot hold (two cameras, free placement) | The five requirements in 2.1 go to the researcher now |

### 6.4 The owner's decisions

**Phase 1 approved (2026-12-08).** The owner approved `Design/03-stage.md` revision P with all five of its P15 recommendations: the house gear as drawn; standby shown only in the band strip, the room unchanged; "Not being recorded" at the top of the room; "place" as the word on screen; players can be moved during a take, with undo. Three art changes were approved with it: the bass takes Front right (s4) first (bass order s4, s6, s2, s1, s3, s5); cue mixers appear only at occupied places; the safe frame moves up about 120 master px, final value from the stage-artist. Phase 2 begins with the engine part (1.7, 1.8) in a test copy.


**Made** (section 0): no budget; a generic studio from the room brief; an acoustic kit; licences fit for sharing; Blender allowed.

**Still open:**

1. **Fixed stations in place of free dragging,** with "not shown" as the overflow (1.4, 1.6). Recommended.
2. **The markers move under the room, with name tags in it** (4.3). Recommended; the ux-designer will draw it.
3. **One amp per player, the one you hear** (1.5). Recommended.
4. **A scene recall no longer moves players** (1.8). Recommended.
5. **One camera** (2.2). Recommended.
6. **About 90 to 140 MB more app,** and the catalogue kept in git (2.6).
7. **A `stage-artist` agent** to own art (6.2).
8. **Blender:** stay on 3.6 for the proof (recommended); decide on a newer version and its colour transform before the full catalogue (2.12).
9. **Brand names, logos and shapes** on instruments and amps before the app is shared (2.9).
10. **"Generic" confirmed** as our own room that follows the brief, not a replica of a named studio (section 0).
11. **When renders may run** on this Mac.

---

## 7. Owner's decisions (2026-12-08)

The owner approved this plan's recommendations and the room brief (`Design/research/studio-live-rooms.md`) and said "start it". This settles most of 6.4's open list:

- **Fixed stations, no free dragging** (1.4, 1.6), with "not shown" as the overflow.
- **The markers go in a strip under the room**, with name tags in it (4.3).
- **One amp per player**, the one you hear (1.5).
- **A scene recall does not move players** (1.8).
- **One camera** (2.2). *Withdrawn 2026-12-09: section 8.*
- **A `stage-artist` agent** owns the art (6.2); it exists in `.claude/agents/stage-artist.md`.
- **Renders run only when the installed app is not running** (6.4, item 11). `art/render_stage.py` checks before every render and stops if it is.
- **Brands are stripped before the app is shared**: logos and names off instruments and amps (2.9, item 9).
- **The room is our own**, built after the Sound Emporium A kind of room in the brief, not a replica of a named studio (section 0, item 10).
- **Gear stays at empty stations.** *Withdrawn 2026-12-09 except for the kit on the riser: section 8.* This changes 3.3, where an empty station shows nothing until it is offered. Which gear an empty station shows, and how it reads as nobody's, is for phase 1's design.
- **The control-room desk is seen only as a reflection** in the control-room glass, never as a model in view.

Still open: the app's extra size and keeping the catalogue in git (6.4, item 6), and the Blender version and colour transform before the full catalogue (item 8). The proof's measurements feed both.

---

## 8. Revision (2026-12-09): a small room, and a view for each player

Plan only. Nothing in this section is built. Written by the architect after the owner tried the phase 2 build in a test copy and changed direction. Read for it: the phase 2 code (`Source/StagePlaces.*`, `Source/StageArt.*`, `Source/StageRoom.cpp`, the band strip in `Source/StagePanel.cpp`), the catalogue (`Assets/stage/catalogue/stage.json`, `build-art/catalogue/times.json`), `Design/03-stage.md` revision P with P15 and P16, `docs/architecture.md` 4.1, and the stage-artist's study as it stood at midday (`art/stage/study.json` in the working tree, not yet committed; pictures in `build-art/study/q2`, of which I looked at `home_a`, `p_guitar1`, `p_drums` and `p_vocals` at 600 px). No code was changed and nothing was run. Every size, time and memory figure for the new shape is an estimate worked out from the measured catalogue, and is marked so.

### 8.0 What the owner decided, and what it replaces

| Decision (2026-12-09) | Consequence |
|---|---|
| Drop the wide, raised view of 14 places. A band is rarely more than 5 or 6 | The table of 14 places, its 36 spots and its catalogue (257 layers, 47 MB) are replaced. Fewer, larger places (8.1) |
| The Stage should feel intimate, like Superior Drummer: standing in the room, looking at each player's gear | Eye-height cameras, close to the gear. Gear is several times larger on screen, so each picture is several times larger on disk (8.2) |
| **Home view:** head-on at eye height, straight at the kit on its riser, the band in a horseshoe around it, every player visible | One view of the whole room, as phase 2 has, from a new camera |
| **Clicking a player moves the camera to that player.** Each player has a view of their own rig | "One camera" (2.2, section 7) is withdrawn. There are several fixed cameras: home, and one per place (8.2), and a move between them (8.3) |
| Free places show empty floor. The house kit on the riser may stay | "Gear stays at empty stations" (section 7) is withdrawn except for the kit. The house combo, the empty keys stands and the second kit's throne go |
| The room is inspired by Sound Emporium A, cleaned up and smaller | The stage-artist's study: 8.0 x 8.5 x 4.0 m at midday. The owner's photos in `build-art/reference/` are reference only: nothing from them is traced, textured from or shipped, and the room stays our own (section 7) |

**Still standing:** the method (a plate per camera, every item rendered in the spot it stands in, with its shadow and hit mask, composited by the app in 2D: 2.4, 3.1, 3.2); which item stands in which spot (1.5's table); one amp per player; fixed places with no free dragging (1.6); the one stored value and its files (1.7, 1.8); assets, licences, credits and no GPL code (2.9 to 2.11); the band strip, name tags, Stands at and "not in the room" (revision P); every engine rule in `docs/architecture.md` 4.1 except the table itself.

**Replaced by this section:** 1.3 (how many), the singer's fallback in 1.4, the orders in 1.5, 2.1's five requirements, 2.2 (one camera), 2.3's one master for everything, 2.6 (counts and sizes), 3.3 and revision P's P4 (house gear at free places), P1's size table, P2's rules for twelve tags, P5's orders and kinds in words, P14's place names.

### 8.1 The place model

**Recommended: seven places. The drum riser, and six floor places in a horseshoe that opens toward the home camera, three on each arm.** The study has six (the riser and five); the seventh mirrors its front-left place at the front right. Nothing stands on the camera's line to the kit.

| | Six (the study's) | **Seven (recommended)** | Eight |
|---|---|---|---|
| Seats | A six-piece fills the room; any move is then a swap | A six-piece with one place spare, or a seven-piece | |
| Cost | The base | One more view and 39 more layers in every view that sees it: about a fifth more catalogue and render time (8.2) | Needs a place on the camera's line to the kit, or a second row. Not recommended |

The number is the owner's to settle when he looks at the study (8.7, question 1).

**Places stop having an instrument kind.** With 14 places there were six for guitars and basses, two for keys, four for singers. With six floor places, fixed kinds would turn away ordinary bands (three guitarists and a bassist; two keyboard players). And the reason for kinds has gone: a free place now shows empty floor, so nothing in the room says what it is for. So:

- **The drum riser takes a drummer, and only a drummer.** (Today any place takes a singer. A singer on the riser would stand beside the house kit.)
- **A floor place takes anyone who is not a drummer:** a guitarist or bassist, a keyboard player, a singer.
- A floor place has every spot it may need: `standA`, `standB`, `amp`, `mic`, `keys`, `cue`. What is drawn follows from what the player has, by 1.5's table, unchanged. A keyboard player's keyboard stands where a guitarist's stands and amp would; the two are never drawn together (a keyboard player's guitar stays "not shown", as P7 has it), so their footprints may overlap.
- If the floor does not allow six full places, the stage-artist may make a place **microphone only**. So the table says, per place, which kinds of player it takes (`takes`), and `stage::accepts` becomes a lookup instead of the rule "any place takes a singer". Requirement: at least five places that take a guitar or bass rig or a keyboard.

A player's own kind (`Engine::stationKind`: a kit, else a keyboard, else a guitar or bass, else a singer) stays. It no longer decides which places they may take (beyond drummer or not); it decides which spots they use and which order of preference they follow.

**What happens to each part of phase 2's model:**

| Phase 2 | Now |
|---|---|
| 14 places: `d1 d2`, `k1 k2`, `s1..s6`, `v1..v4`; room `woodroom-a` | 7 (or 6): the riser and the floor places, in a new room with a new id (the study uses `woodroom-b`). New ids by position, not by instrument (suggested: `d1`; `l1 l2 l3` and `r1 r2 r3`, from beside the drums to the front). Names are the ux-designer's (working names: Drum riser; Back left, Left, Front left; Back right, Right, Front right) |
| Second kit, keys places, front mics, vocal booth as places | Gone. A second drummer is not in the room (question 2). The booth may stay as a door and a window in the wall; nobody stands in it |
| Five orders of preference, by instrument | Stay, as data: each is now an order over the same floor places (drums: the riser). They are the room's, set with the study. Working proposal: bass `l1 r1 l2 r2 l3 r3` (beside the drums first), keys `r1 l1 r2 l2 r3 l3`, guitar `l2 r2 l3 r3 l1 r1`, singers `l3 r3 l2 r2 l1 r1`. The owner's "bass takes Front right first" was about the old room and needs saying again for this one (question 8) |
| The singer's fallback order, and "a singer who has fallen back is not moved" | Gone as a separate list: a singer's order covers every floor place. The rule under it stays: nobody is moved off a place to make room |
| House gear at free places (P4) | Only the house kit on the riser. `house_combo`, `house_keys`, `house_throne` and the front mics' shared cue stand leave the catalogue. A cue mixer still comes with a player |
| "Something at every occupied place" (P16: a missing picture falls back to the house item) | Falls back to another model of the same kind, as built; then nothing, with a line in the log. Only an unfinished catalogue can lack a picture |
| "Not in the room" | Stays, exactly as built: the overflow. It now starts at the eighth player (or the seventh, with six places), at a second drummer, and at a player with a rig when only a microphone-only place is free. They play, hear and record as normal; Add is never refused |
| Stands at, swaps, refusals, undo of a move, the "now stands at" notice | Stay. Stands at lists every floor place in one list (no "Free places with a mic" part). The only refusals left: a drummer and a floor place, anyone else and the riser, and a rig at a microphone-only place |
| `Member::station`, `stationKnown`, `seatEveryone`, `seatingHeld`, `setStation`, `stageRoom`, scenes keeping places, saved players' wish, `/state`'s `station` | Unchanged |
| Strip order: across the picture, by tag | Across the **home** view, whatever view is showing. Around the horseshoe that is also left to right: left arm front to back, the riser, right arm back to front |

**The migration already built.** `session.xml.before-stations`, the whole-or-not-there backup, the carried `x`, `y`, `ampX` and `ampSide`, seating by the side of the room each player stood on, and the first drummer taking the riser all stay as they are.

**Must the migration rule change before any install? The rule, no. Its table, yes.** The band's own session has no `stageRoom` (nothing from the redesign is installed), so it will be migrated exactly once, straight from the old free positions into whichever table the installed build carries. That must be the new one:

1. Replace the table in `stage::makePlan` (room id, places, `takes`, sides, orders) and `stage::accepts`. The side rule works unchanged on it: the left arm is side -1, the right arm +1, the riser 0. A player who stood in the middle (old x from 0.40 to 0.60) finds no middle floor place and falls through to their order, which the code already does.
2. By the rule (not run), the band's own three land on the sides phase 2 gave them: Yash (x 0.35) at the first free left place in the guitar order, John (0.81) at the first free right place in the bass order, Mason on the riser. `Tests/stage_places.py` part 4 prints what really happens on a copy of their session; the owner should see it before any install.
3. **No build that carries the 14-place table is ever installed.** If one were, nothing would be lost (a session saved for another room is seated again, and the backup stays the oldest file), but the band would be shuffled twice.
4. One thing to tidy, not urgent: a session from *another room* is seated again by the old `x` (dropping `station` makes the player look like one from before places). That is right today, while `x` is still what the old room shows. Once the old room is gone and `x` is no longer kept current, it must seat by the order instead. Do it when `x` and `y` stop being written (4.1: one release after the redesign is installed for good).

Phase 2's rule stands: not installed before the room draws from places.

### 8.2 Views

**A view is one fixed camera: its plate and its own layers.** There is the **home** view and **one view per place**: 8 views for 7 places. A place's view exists whether or not anyone stands there; it is shown only through a player.

**What each view holds.** Exactly what the one catalogue holds today, per view:

| | Home | A place's view |
|---|---|---|
| Plate | The empty room from the home camera | The empty room from that place's camera |
| Layers (beauty, shadow, hit mask), per spot and item | Every spot of every place | **Every spot that can be seen in that view's frame:** the place's own, and those of any other place in the frame |
| Draw order | Its own: `order` depends on the camera, so it moves from the spot to the view | Its own |
| Name-tag anchors | Every place | Every *other* place in the frame. The viewed player is named by the view's heading, not a tag (8.4) |
| Floor patches | Every place (a free place is now bare floor, so the patch is its only target: the floor job is no longer optional) | None: places are offered and moved only in the home view |
| `focus` | Per place: the box of its spots in this view, where the move heads (8.3) | Per other place in the frame |
| Safe frame and master | Its own: every place's largest gear inside the safe frame | Its own: that place's largest rig whole inside the safe frame; other places may be cut by the frame |
| Truth pictures | A band of four and a full room | The same two bands, through this camera |

**How a player's gear is drawn in other players' views: truthfully, from that view's own layers.** The study shows this cannot be avoided: in the guitarist's view the singer's microphone stands in the foreground and the bass rig fills the right of the frame; the singer's view looks over the microphone at the bass rig, the kit and the keys. So Lee's bass in Yash's view is `views/<Yash's place>/layers/<Lee's place>.standA/pjbass.png`: the same spot and item ids as everywhere, rendered through Yash's camera. A free neighbour is bare floor. A spot that is outside a view's master frame is not listed in that view and is not drawn there.

Rules for the cameras (stage-artist; build checks as in 2.4):
- In a place's view, that place's largest rig is at least about 85% visible with every other place holding its largest gear. In the home view, every place's at least about 70% (2.1's figure).
- Each camera is chosen to keep other places' gear in frame *small in number*: every other place in the frame costs that view 39 layers.
- The kit from the drummer's side, looking down at it, is the cheapest drummer's view: little else is in frame. A view over the kit at the whole band costs as much as the home view.

**The catalogue's shape (format 2).** The one interface between the art and the app, as `stage.json` is today:

```
Assets/stage/catalogue/
  stage.json                   the room: read at start
  credits.json
  views/<view>/view.json       one view: read when that view is first shown
  views/<view>/plate.*
  views/<view>/layers/<spot>/<item>.png   .shadow.png   .hit.png
  views/<view>/floor/<place>.png          (home only)

stage.json:  { "format": 2, "room": "woodroom-b", "roomVersion": 1, "blender": "3.6.0",
               "stations": [ { "id": "l2", "name": "Left", "takes": ["stringed", "keys", "vocal"], "side": -1, "strip": 2 } ],
               "prefer":   { "drums": ["d1"], "keys": [...], "guitar": [...], "bass": [...], "vocals": [...] },
               "spots":    [ { "id": "l2.amp", "station": "l2", "kind": "amp", "house": null } ],
               "views":    [ { "id": "home", "dir": "views/home" }, { "id": "l2", "station": "l2", "dir": "views/l2" } ] }

view.json:   { "id": "l2", "station": "l2", "roomVersion": 1, "master": [w, h], "safe": [x, y, w, h], "plate": "plate.png",
               "spots":    { "l2.amp": { "order": 40, "anchor": [x, y] } },          only the spots this view shows
               "stations": { "l1": { "tagAnchor": [x, y], "tagFloats": false, "tagWidth": 120, "focus": [x, y, w, h], "floor": null } },
               "layers":   { "l2.amp": { "toneking_cream": { "box": [x, y, w, h], "shadowBox": [x, y, w, h], "hitScale": 4 } } },
               "truth":    { ... } }
```

- Spot ids, item ids and places are the room's and the same in every view. So `stage::layout` (the band on the spots) stays one function with no view in it; the compositor keeps the pieces whose spot the view lists and sorts them by the view's `order`.
- Build check: in every view, every spot it lists has every item its kind takes. Otherwise a guitar would be there in the home view and missing in a neighbour's.
- The app refuses a view whose `roomVersion` is not `stage.json`'s, as it refuses a catalogue whose places are not the engine's table (P16, kept). So the engine's table and the catalogue change together.
- No reading of format 1. The old catalogue is replaced, not carried.

**Size and render time.** Measured, for today's one view: 257 layers, 47 MB (plate 11.6, beauties 30.5, shadows 5.2), 787 files; 158 minutes of rendering, of which 127 are the two renders behind each shadow and 4 the plate. A beauty costs 0.7 to 1.1 bytes per pixel of its box as PNG.

Estimated, for seven places and eight views at today's master size (6000 x 3600) and settings:

| | Layers | Size as PNG | Why |
|---|---|---|---|
| A floor place's spots | 39: two stands x 6 guitars and basses, 24 amp rigs, a mic, a keyboard, a cue mixer | | The amp rigs are 24 of the 39 |
| The riser's spots | 5: three kits (blue, black, house), a mic, a cue mixer | | |
| Home view | 239 | about 60 MB | Gear about twice the pixels it has today |
| A floor place's view | 120 to 200: its own 39, plus two to four other places | about 65 to 90 MB | Its own rig is 6 to 8 times today's pixels: a guitar on its stand about 1,900 px tall, 0.5 to 1.2 MB a layer |
| The drummer's view | 45 to 240 | about 30 to 75 MB | A kit filling the frame is about 5 MB a layer |
| **All eight** | **about 1,000 to 1,700** (today 257) | **about 500 to 700 MB** (today 47) | |
| Render time | | **about 28 to 40 hours** of this Mac (today 2.6) | By pixels, at today's 3.4 minutes per megapixel of layer box. Nights, and only while the band's app is not running |

That is too much to accept as it stands. The levers, in the order I would pull them:

1. **Fewer other places in each frame** (camera choice). The largest lever and it costs nothing: a view that sees two neighbours instead of four is a third smaller.
2. **A smaller master: 4800 x 2880, safe frame 3072 x 1728** (the script's scale 0.8). Still within a few percent of pixel for pixel on a 13-inch Air, a 16-inch MacBook Pro and a 4K display at 2x; enlarged about 1.4 times on a 5K display at full screen (today's master: about 1.15). 64% of the pixels, bytes and minutes. Trade-off: softness on the largest displays.
3. **Beauties as a JPEG for colour with an 8-bit PNG for alpha, and JPEG plates.** A guess of three to five times smaller for the large, mostly opaque close-up layers; not measured. Costs a little decode time and needs the truth check run on what ships. The stage-artist's check turned a JPEG plate down for today's catalogue (1.0 to 1.3 of 255 off the PNG on average, against 0.5 allowed; noted in `stage.json`), so this lever means a looser tolerance, judged by eye. Size only: it saves no render time.
4. **Split the Nolly rigs into a cab and a head** (2.4 allowed this beyond 30 combinations): 16 rigs become 4 cabs and 4 heads, 39 layers a place become 31. Trade-off: the head's contact shadow on the cab is approximate, and that is seen more in a close-up than it was from across the room.
5. **Six places instead of seven:** about a sixth less.
6. Last resort: **two neighbouring places share one camera.** Fewer views, but no longer a view of one's own rig, which is what the owner asked for.

With levers 1 to 3 the estimate is about 100 to 200 MB in the app and 17 to 26 hours of rendering. **Recommendation: a budget of 200 MB for the catalogue in the app, and a pilot before the full render** (8.6, phase V3) that measures one home view and two place views for real. The estimates above are the weakest numbers in this plan.

**Git.** A catalogue of this size cannot go into the repository at every re-render (each one adds its whole size to the history; the 47 MB one is already in). Recommendation: the multi-view catalogue stays in `build-art/` (ignored by git) until the look is approved; test copies read it through `LIVEROOM_STAGE_ART`, as built; it is committed once, when it is to be installed, and a copy is kept on another disk meanwhile, because losing it costs the render again. This is 6.4's item 6, still open, now larger (question 5).

**Memory.** The budget stays 150 MB for the art. Today a test copy with the art is reported to have 200 to 300 MB more footprint than one without (the coordinator's figure; I did not measure it), while the art's own count of what it holds was about 37 MB at 1440 x 900 with the half-size catalogue (P16). So most of the cost is in nothing the code keeps on purpose, and it is not explained yet.

- **Views do not multiply the steady cost, if they load lazily.** Only one view is on screen. The compositor already keeps one plate at the picture's size and never two ("the old one goes before the new is made"), and a pool of finished pictures. A view's close-up layers are larger at their source size, but they are scaled once to the picture's size and the source need not be kept.
- **What views add is the peak during a move:** the picture being left, the picture being made, and the new view's plate while it is decoded (86 MB at 6000 x 3600; 55 MB at 4800 x 2880).
- **Rule: one view live.** Start-up reads `stage.json` and the home view. A view's `view.json`, plate, layers and masks are read when it is first shown. When the view changes, the view being left gives up its decoded layers, its scaled layers, its outlines and its masks before the new view's are made; its finished picture is kept until the move ends. The home view's `view.json` (not its pictures) stays in memory always: the strip's order and the moves' `focus` boxes come from it. The decoded-layer cache is keyed by view and may shrink from 64 MB: after scaling, a source layer is only needed again at a new window size.
- **Keeping home's finished picture** while a player's view is showing makes the way back instant. It is one picture (13 MB at 1440 x 900 on a Retina display, 50 MB at 2560 x 1440), and the pool already holds it. Keep it while it fits; drop it first under pressure.
- **Before any of this is multiplied by eight, find the unexplained 160 to 260 MB.** Candidates, none measured: freed blocks that malloc keeps after a large transient decode (P16 saw this with composites); ImageIO's or CoreGraphics' own caches behind the `CGImage`s; copies made when a JUCE native image is drawn. Things to try: transient buffers from `mmap`, unmapped when done, so they return to the system at once; JPEG plates, which ImageIO can decode straight to a half or a quarter; not keeping source layers after scaling. This is phase V3's first job, and a gate: no full catalogue is rendered until a view's real footprint is known.
- **How it is measured from now on:** footprint with the art minus footprint with `LIVEROOM_NO_STAGE_ART=1`, the same band, median of five runs (the footprint varies a lot between runs, P16); at 1440 x 900 and 1920 x 1080; in the home view, in a place's view, and after 60 changes of view (it must level off).

**Threads and real-time.** Unchanged: `stage::Art`'s one low-priority thread decodes and builds; the message thread draws. The audio thread reads nothing of this, and `docs/realtime-rules.md` is not touched. A change of view is a burst of about half a second on that one thread, at the moment of a click. It is allowed while a take is recorded, as a move of a player is; QA counts late blocks while stepping through the views with a full band and its plugins loaded, before it is called safe.

### 8.3 The move between views

| | What it is | Art cost | App cost | Verdict |
|---|---|---|---|---|
| **A. Crossfade** | The old picture dissolves into the new, about 180 ms | None | None beyond what a move already needs: two finished pictures. The fade exists (150 ms, for a change of band) | The floor. Honest, a little flat: no sense of moving, and for a moment two rooms show through each other |
| **B. A rendered camera move** | 12 to 15 whole frames per move, played like a film | **Cannot hold the band's gear.** The frames are of one fixed scene, and the band's gear is the app's layers. To keep the gear, every frame would need every layer: 15 frames x about 240 layers x 7 moves is about 25,000 layers, a hundred times today's catalogue. Frames of the empty room alone: about 100 frames, 7 hours, about 200 MB, and everyone's gear would vanish for the move and pop back | A frame player | **No.** The stage-artist's move frames in the study are worth looking at as a picture of what a move should feel like, not as a thing to ship |
| **C. Push, then dissolve** (2.5D) | The picture on screen is enlarged toward the clicked player's rig, as if stepping toward it, and dissolves into that player's view, which arrives a little enlarged and settles | None. The `focus` box per place comes from the layer boxes the catalogue already has | Two pictures drawn scaled, for under half a second, on the message thread. No new memory | **Recommended** |
| D. Each item slides from where it is in one view to where it is in the other | A real 2.5D tween of every layer | None | A composite of about 20 layers on every frame. Wobbles when the camera turns a lot, which here it does | Not now. Format 2 holds what it would need (every item's box in both views), so it stays possible |

**Recommended: C, built on top of A.**

- **At the click** the selection changes at once (the strip, Player settings), and the picture starts to grow toward the player's `focus` box: up to about 1.5 times over about 300 ms, eased. The new view is asked for at the same moment. So the click answers within a frame even when the view is cold.
- **When the new view is ready** (a guess of 0.2 to 0.5 s cold: one plate and a few layers to decode; to be measured) it fades in over about 180 ms, drawn from about 1.06 times down to its true size. If it is late, the old picture holds at its largest; the room is never blank and never shows a wrong picture.
- **Back to the whole room** is the same in reverse: the home picture (usually still kept) fades in drawn enlarged about the place, and settles.
- **From one player to another:** toward the other's `focus` if they are in the frame; else a plain dissolve with the settle.
- **A new click during a move** wins: the move in flight jumps to its end and the new one starts. Left or Right held down therefore cuts from view to view, without a queue of moves.
- **Reduce motion:** no push and no fade. The picture changes when the new view is ready, as everywhere else in the app.
- **Cost to check:** two scaled image draws per frame at 2560 x 1440 on a Retina display on this Mac. If it does not hold about 50 frames a second, the push is dropped and A remains. Nothing else depends on it.
- **Build order:** A first, since C needs everything A needs; C is then one transform on each picture.

A cheaper kind of view was considered and set aside: a player's "view" as a longer lens from the home camera. The move would then be an exact zoom. But the back places would be seen from across the room through the front ones, and it is not a view of the kit from the drummer's side. It stays the fallback if a camera per place proves too costly.

### 8.4 The interface

Recommendations to the ux-designer, who owns `Design/03-stage.md`; the beginner-advocate reviews before anything is built.

**One rule decides which view shows: the view follows the selected player.**

> A player is selected: the room shows their place. Nobody is selected, or the selected player is not in the room: the whole room. While a place is being chosen (the Add player sheet is open, or the Stands at menu): the whole room.

- It is worked out from state the Stage already has (`wantedView()`, one pure function to test). Nothing new is saved: not in the session, not in `stage-view.xml`, not in `/state`. The app opens on the whole room with nobody selected, as it opens with Player settings closed today.
- **So selecting a player does both: the camera goes to them and Player settings opens.** The owner asked for the first; the second is phase 2's rule, approved on 2026-12-08 (it opens whenever a player is selected). Every way of selecting moves the camera: their gear, their tag, their strip entry, Left and Right, a warning line, Add player (the camera goes to the newcomer's rig, which is a good first sight of them).
- The other design, a view that is independent of the selection, gives states that need explaining ("why am I looking at John's rig and editing Yash?") and doubles what must be tested. Not recommended. This is the central question for the owner (question 3).
- Trade-off, stated plainly: with Player settings open, the whole room is seen only while choosing a place. Someone who wants to see the band while changing a player's settings cannot. Meters, mutes and warnings for everyone are in the band strip, which never leaves.
- Player settings opening narrows the room at the same moment. Order: Player settings opens at once (the picture stretches, as on any resize), and the move runs in the room's new size.

**What stays from phase 2, and what changes:**

| | Stays | Changes |
|---|---|---|
| **Band strip** | Everything: entries, widths, scrolling, warnings, heights. It is under every view | Its order comes from the home view always. It is now also how you go from one player to another without going home: a click on an entry selects, and the camera goes there directly |
| **Name tags** | In the home view, as built. Seven tags are easy where twelve were not: the hand-set places and the back-row rules of P2 go | **In a place's view:** the viewed player has no tag on their gear. The view has a **heading** at the top left of the picture: the way back ("Whole room"), then the player's colour, name and place. Other players in the frame keep their tags, at that view's own anchors, so the amp at the edge has a name; a click on their tag or gear goes to them |
| **Stands at** | The menu, swaps, undo, the notice | One list of the floor places. While the menu is open the room shows the whole room, so the place that lights for the highlighted row (built) can be seen; after the choice the camera goes to the player at their new place. Without motion: two cuts |
| **Dragging** | In the home view, as built: press and move 4 pt on gear or a tag, the places that would take them light, drop to move or swap | **Not in a place's view**: the targets are out of frame. Stands at is the way from there. And **a drop no longer selects the player** (as built, Player settings opens on the drop): with this rule the camera would leave after every drop, in the middle of arranging the room |
| **The free-place offer** | In the home view: pointing at a free place shows its floor patch and the offer; a click opens Add player for it; while the sheet is open every free place that would take the player shows | One wording for the floor places ("Add a player here"); the riser keeps "Add a drummer here", offered through the house kit. A free place is bare floor now, so the patch is its only target. Whether its rug stays when the place is free is question 7; a rug in the plate costs nothing and gives the eye and the pointer something to find. No offers in a place's view |
| **Hit testing** | Per view, from that view's hit masks, front to back | In a place's view: the player's own gear selects that instrument (double-click: its plugin window, which is what a close-up of an amp invites); another player's gear or tag selects them |
| **Outlines** | From the view's own alphas, made per size as now. Pointing outlines as built | For the ux-designer: whether the viewed player's rig carries the selection outline all the time. The view already says who is selected; my lean is pointing only, plus the selected instrument |
| **Credits** | Unchanged: `credits.json` is the room's | |
| **Player settings** | Stands at, the "Not shown in the room" lines | "Amp shown: The room's amp" goes with the house combo: a guitar with no amp plugin stands with no amp, and the row reads None |
| **"Not being recorded"** | At the top of the room, in every view | Must not meet the heading at 1240 x 660 with Player settings at 380 (a QA check, as the riser's floating tag was) |
| **Standby** | Not shown in the room (P8) | For the ux-designer to look at again: in a close-up of one player's two guitars, which one is live may deserve a cue. Not decided here |
| **The phone** | Nothing changes. The phone shows no room | |

**Getting back to the whole room:**

| Way | Recommended | Why |
|---|---|---|
| The heading's **Whole room** control, in every place's view | Yes | The one way that can be seen. It deselects |
| **Escape** | Yes | It already means "close the menu, sheet or drag, then deselect". The view follows |
| Player settings' **×** | Yes | It already deselects |
| **The strip** | It goes to another player, not home | A click on another entry is a move sideways. No hidden "click the selected one again" |
| **A click on bare floor or wall** | **No, in a place's view** | In a close-up most of the picture is floor and wall, and gear is thin (a mic stand): a near miss would throw the user out to the whole room with a camera move. In the home view it still deselects, as built (it matters there for a selected player who is not in the room) |

**Keyboard.**

| Key | On the Stage |
|---|---|
| Left / Right | Previous / next player in strip order; the camera follows (held down: cuts, 8.3). Players not in the room: the whole room |
| Up / Down | Previous / next instrument of that player. The view does not change |
| Tab, room focused, home view | Through the places, free ones included, as built. Return or Space: select (the camera goes), or Add player for a free place |
| Tab, room focused, a place's view | Whole room first, then the other players in the frame. Return or Space activates |
| Escape | Menu, sheet or drag first; then deselect, which is the whole room |
| No key moves a player between places | As P11: Stands at is the keyboard's way |

**VoiceOver.** The room stays a group, "Room", and gains a value: "Whole room" or "Yash's place, Front left". A change of view is announced once ("Showing Yash's place, Front left." / "Showing the whole room."). In the home view: one element per place, as built. In a place's view: the Whole room button; the place itself, with the description built for P11; one button per other player in the frame ("Lee, Left. Go to Lee."). The words are checked by test as now; VoiceOver itself has still not been run.

**The empty band** shows the home view: the room, the house kit, the floor places bare (or their rugs), and "No players yet" in the strip, as built.

**Not in this revision:** clicking single drums or cymbals in the drummer's view; a small plan of the horseshoe as a way to move about (an idea for the ux-designer, not asked for); an animated band; depth of field.

### 8.5 What carries over, and what is thrown away

**Code**

| File | Carries over | Changes or goes |
|---|---|---|
| `Source/Engine.cpp/.h` (places) | All of it: `station`, `stationKnown`, `seatEveryone`, `seatingHeld`, `setStation`, `canSetStation`, `standAtIfFree`, `wouldStandAt`, undo of a move, the notice, `stageRoom`, the backup, scenes and saved players | Nothing but what follows from the table. `stationKind` and `bassFirst` stay |
| `Source/StagePlaces.h/.cpp` | `seat`, `firstFree`, `check`, `move`, the side rule, the table-test runner | `makePlan`'s table; `Station::kind` becomes `takes`; `accepts`; `singerFallback` goes; the words for kinds of place (`kindWords`, `placesTitle`) go or shrink |
| `Source/StageArt.h/.cpp` | The ImageIO decoding into our own buffers, the compositor (shadows, then beauties far to near), the plate kept per size, scaled layers, outlines, patches, masks, the picture pool, the cache, `cropFor`, `itemFor`, `ampItemFor`, `everyItemAsked`, the refusal of a catalogue that is not the engine's table | `Catalogue` splits into the room and its views; `order` comes from the view; `layout` loses the house fallbacks and the shared front-mic cue; `Art::request` takes a view; lazy loading and release per view |
| `Source/StageRoom.cpp` | Tags, pointing, hit testing, dragging, lit places for the sheet and the menu, the tag flash, keys, the VoiceOver elements, the test hooks | Each works on the current view. New: `wantedView`, the move, the heading with Whole room. A drop no longer selects |
| `Source/StagePanel.cpp` | The band strip whole. Player settings' Stands at, the "not shown" and "not in the room" lines, Add player's place line | The strip's order from the home view; Stands at's one list; wording without kinds of place; "The room's amp" goes |
| `Source/Credits.cpp`, the CMake copy of `Assets/stage/catalogue` into the bundle | Unchanged | The folder is larger and has subfolders |

**Art**

| File | Carries over | Changes or goes |
|---|---|---|
| `art/stage_catalogue.py` | The jobs: plate, layer (beauty, shadow by the with-and-without pair, hit mask), truth, floor, tags, index; the licence build check; pausing while the band's app runs; the per-layer machine log; restarts that skip finished layers | Every job takes a view (a camera); the index is format 2; the completeness check per view; `booth_patch` and the house items other than the kit go |
| `art/build_room.py`, `art/render.py`, `art/models.py`, `art/pngio.py`, `art/items.json` | All, with the room options the study added | `items.json` loses `house_combo`, `house_keys`, `house_throne` |
| `art/stage/study.json`, `art/stage_study.py` | The study becomes the new room file | |
| `art/stage/room.json` (`woodroom-a`) | The format | Its 14 stations, 36 spots, raised camera, hand-set tags and `changesFromBrief` |
| `Assets/stage/catalogue/` (47 MB, 787 files) | Nothing | Replaced whole. It stays in the tree until the new one can stand in for it (test copies build with it), and in git history after |
| `Assets/stage/credits.json` | As generated | Fewer house items |

**Design and docs**

| File | Carries over | Changes or goes |
|---|---|---|
| `Design/03-stage.md` revision P | P3 (strip), P6 (moving) mostly, P7, P8, P9, P10 (Credits), P13's lines | P1's size table, P2 for twelve tags, P4, P5's orders and kinds, P11 and P14 in part. A new revision (the ux-designer's) on this section |
| `Design/mockups/stage.html` | Frames a (four at 1440), d (dragging), e (empty band), f (details) as a base | b (eight at 1240) and c (twelve) as room pictures; new frames for a place's view and the move |
| `Design/research/studio-live-rooms.md` | Materials, lighting, dressing | Its plan of 14 stations and its camera |
| `docs/glossary.md` | place, Stands at, not in the room, name tag, band strip, Credits | Place names; house gear (now only the kit); a word for the home view ("Whole room" is the working one) |
| `docs/architecture.md` 4.1 | Every rule | The table's row and the singer's fallback paragraph, when the table is built. A note is there now |
| `docs/protocol.md` (`/state`'s `station` and `notInRoom`) | The two fields, read-only; no command | The ids listed for `station`, and `notInRoom`'s "every place of the player's kind", when the table is built |

**Tests**

| Test | Carries over | Changes or goes |
|---|---|---|
| `Tests/stage_places.py` | Its four parts and its fixtures (`Tests/fixtures/stage_old_session.xml`, `stage_old_members.xml`): the rules by table, migration by side, the backup (also when it cannot be made), scenes, saved players, another room, undo, Stands at, the real band's session | The tables are written again for seven places. Out: the singer's fallback, the second kit, the booth, refusals between kinds of floor place. In: any floor place takes any non-drummer, a second drummer and an eighth player not in the room, a microphone-only place if there is one. `plan_against_room` holds the table against the new room file |
| `Tests/strip.py` | Unchanged | |
| `Tests/stage_tab.py`, `stage_edges.py`, `one_home.py`, `stage_shots.py` | All of what they check about Player settings, the strip, selection across tabs, one home per setting. The strip with up to 12 players still matters: players not in the room have entries | Wherever they select a player with the art on, the view now changes: checks that then click in the room must be made for the view they are in. Place ids in expectations |
| `Tests/stage_photo.py` | The crop rule; tags inside the room and not touching; the strip in tag order; pointing, the offer, dragging, the refused drop; composite time; the footprint with and without the art; 60 composites levelling off | Pointed at the home view; bands of 1, 4, 6, 7 and 9 (two not in the room) in place of 1, 4, 8, 12; the check that a drop selects turns round |
| New: `Tests/stage_views.py` (qa-tester) | | Each place's view shows that place's pieces and only spots the view lists; `wantedView` for every way of selecting and deselecting; Whole room, Escape and ×; bare floor does nothing in a place's view; the sheet and the Stands at menu show the whole room; a new click during a move wins; Reduce motion; click-to-view time; footprint per view and after 60 changes of view; late blocks while stepping through views |

### 8.6 Phases and owners

| Phase | What | Who | Gate |
|---|---|---|---|
| **V0. The study** (running) | The home view, the players' views, frames of a camera move. Asked of it by this plan as well: whether six floor places fit with every rig seen from home; for each place's view, which other places are in the frame; one place's own-rig layers rendered for real at full size and at 0.8 (bytes and seconds); the same view shown at both sizes on the owner's display | stage-artist | The owner looks: the room, the cameras, six or seven places, the orders |
| **V1. Design** | A new revision of `Design/03-stage.md` and its mockup on 8.4: the home view, a guitarist's view, the drummer's view, the heading and Whole room, tags in a place's view, the move as a storyboard, Stands at and Add player showing the whole room, keys, VoiceOver, the words | ux-designer; beginner-advocate reviews; architect checks it against this section | The owner approves |
| **V2. The places** (beside V1, once the number is settled) | The new table, `takes`, `accepts`; Stands at's one list; the wording; `Tests/stage_places.py` written again; where the band's own three land, printed | ux-designer builds (as in phase 2), qa-tester tests, architect reviews | The table tests pass; the owner has seen the band's seating. Until the pilot catalogue exists, a test copy with the new table refuses the old catalogue and shows the older room: expected |
| **V3. The pilot** | Catalogue format 2 with the home view and two places' views (the riser and one floor place), a band of four, real size. App: views, lazy loading, the crossfade (8.3 A). First job: where the unexplained footprint goes (8.2) | stage-artist, ux-designer, qa-tester | Measured, not guessed: MB and minutes per view, click-to-view time, footprint per view and after 60 changes, late blocks. The owner looks. Then: render it all, or pull levers first |
| **V4. All of it** | The full catalogue (nights, never while the band's app runs); the push (8.3 C); tags per view; the heading; keys and VoiceOver; `Tests/stage_views.py` and the reworked tests | stage-artist, ux-designer, qa-tester; architect reviews the loading and release code | QA at 1240, 1440 and 1920 with 1, 4, 6, 7 and 9 players; the beginner-advocate's final pass; the owner looks |
| **Then** | The decision to install is the whole redesign's, as before (the migration runs then, once). The look (our own kit and bass, materials: 6.1's phase 3) and the polish (the "Recording" sign: phase 4) follow on this shape, and each new look is a re-render of eight views | | |

| Owner | Has |
|---|---|
| architect | This section; format 2; the table's shape and the migration answer; `docs/architecture.md` 4.1; reviews of V2 and of V4's loading code |
| stage-artist | The room, the cameras and their checks, the catalogue in format 2, the measurements of V0 and V3, `credits.json` |
| ux-designer | The design revision and mockup; `StagePlaces`' table, `StageArt`, `StageRoom`, `StagePanel` |
| qa-tester | `stage_places.py` again, `stage_views.py`, the reworked Stage tests, memory and timing by the method in 8.2 |
| beginner-advocate | The review of V1 and the final pass of V4. Things to press on: is it plain how to get back; does a click that moves the camera and opens Player settings at once read as one act or two; are bare free places findable |
| companion-sync, mobile-app | Nothing to build. `/state`'s `station` carries new ids; it is read-only and the phone page does not use it |
| audio-engine, plugin-host, studio-features | Nothing. No audio-thread code changes |

### 8.7 Open for the owner

1. **Six places or seven?** *Recommended: seven* (the riser and six floor places), about a fifth more catalogue than six. Eight is not recommended.
2. **A second drummer is not in the room** (they play and record as normal). *Recommended: accept;* a second kit does not fit an intimate room.
3. **Does clicking a player both move the camera and open Player settings?** *Recommended: yes, one act;* the view always follows the selected player, and the whole room is what you see with nobody selected or while choosing a place.
4. **Other players' gear in a player's view is drawn as it really is,** which is what makes the catalogue large. *Recommended: yes,* with cameras chosen to keep few others in frame. The alternative, empty floor around the viewed player, would show a room that is not the band's.
5. **Size:** a budget of about 200 MB more app (the unconstrained estimate is 500 to 700 MB), 17 to 40 hours of rendering over several nights, and the catalogue kept out of git until it is to be installed. Which levers in 8.2 are acceptable: the smaller master (softer on a 5K display), JPEG beauties, split Nolly rigs.
6. **The move:** *recommended: push, then dissolve.* A rendered camera move cannot carry the band's own gear.
7. **Free places:** bare floor, or the place's rug stays (*recommended: the rug stays;* it is part of the room picture and shows where a place is). The house kit on the riser: *recommended: stays.*
8. **The orders of preference in the new room:** who goes beside the drums first, where the first guitarist and the first singer stand. The working proposal is in 8.1.
9. **Getting back:** the Whole room control, Escape and Player settings' ×; a click on bare floor does nothing in a player's view. *Recommended as written.*
10. **Dragging only in the whole room, and a drop no longer opens Player settings.** *Recommended.*
11. Carried from before, still open: the Blender version and colour transform before the full catalogue (6.4, item 8).
