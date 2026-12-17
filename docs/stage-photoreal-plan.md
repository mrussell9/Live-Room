# A photoreal Stage: plan

**Revised 2026-12-10 (evening): read section 10 first.** The owner stopped the live 3D room, the camera moves and the drawn rig screens. The Stage's room is a still picture drawn from layered pictures, and a click on a player shows their real plugin window. Section 10 supersedes section 9 and section 8's views and moves (8.2 to 8.4); section 8.1's places and the 2D method of sections 2 and 3 stand again.

**Revised again 2026-12-09 (evening): read section 9 first, then section 8.** The owner decided the Stage is a live, real-time 3D room with a camera that moves, and pedals whose knobs turn. Section 9 replaces the 2D method (plates and layers composited by the app: 2.4 to 2.8, 3.1 to 3.4, 8.2, 8.3); section 8's place model and its rule that the view follows the selected player stand. Where section 9 and an older section disagree, section 9 wins.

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

**Which kind of station a player needs**, from the instrument they have live and their first one: a kit, then a keyboard, then a guitar or bass, else vocal. A spare on standby does not count (2026-12-16; see docs/architecture.md 4.1). (Yash is a singer whose first instrument is a guitar: stringed, whatever spares he has put away. Mason is a drummer with a microphone: drum.)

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
- The two files are deleted from the working tree then. They remain in git history; rewriting history is not proposed. **Done 2026-12-15** (`docs/cleanup-old-stage.md` step 2b), with the first room's unused textures.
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

**Superseded in part the same evening by section 9 (the live room):** 8.2 (views as plates and layers, format 2), 8.3 (push, then dissolve), the `StageArt` and catalogue rows of 8.5, phases V3 and V4, and questions 4 to 6 of 8.7 are no longer the plan. 8.1 and 8.4's one rule stand, with eight places (the riser and seven floor places).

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

---

## 9. The live room (2026-12-09, evening): the Stage as a real-time 3D room

**Superseded on 2026-12-10 by section 10.** The owner stopped the live room after the prototype (L0). This section is kept as the record of what was planned, built and measured; 9.11 holds the measurements the decision rests on. Nothing here is to be built. The code is listed for removal in 10.7.

Plan only, with one small measurement (9.11). Written by the architect after the owner decided, on 2026-12-09, that the Stage is a live 3D room and not pictures composited in 2D:

> "I want a live room with a camera that can move around this room. This is important to later goals like how we get from the full band view to a player."
> "I want the camera to move to the 'single member' view, not snap there."
> "I want to be able to click a pedal on the board and have it come up so that the actual knobs can be turned without entering the plugin."

Read for it: section 8, `Design/03-stage.md` revision Q, `docs/architecture.md` 4.1, `docs/realtime-rules.md`, `docs/plugin-pedals.md`, `Source/StageArt.*`, `StageRoom.cpp`, `StagePanel.cpp`, `StagePlaces.*`, `Engine::followPluginAmps`, the phone's plugin screens (`Remote::describePlugin`, the `param` command, `drawNolly`, `drawToneKing`, `drawDarkglass` in `Assets/remote.html`), `art/pedals.py`, `art/stage/study.json`, and the approved pictures `build-art/look/fix3/home/home_a.png` and `close/c_guitar1_amp.png` (both looked at). No app code was changed. No test copy was started. Nothing was downloaded or installed. The stage-artist's Eevee test and export check had produced nothing in `build-art/` when this was written, so every statement about how the approved room looks in a real-time engine is a judgement, not a result.

### 9.0 What stands, and what this replaces

| | |
|---|---|
| **Stands, from the owner** | 8 places (the drum riser and 7 floor places; the stage-artist is adding two); the band may be larger, the rest are "not in the room". The head-on home view at eye height. A floor player's view at eye height, the drummer's over the shoulder (**changed by the owner on 2026-12-10: from behind the kit, and every player's view holds the whole rig; 9.4**). Each guitarist's amp and pedalboard follow their plugin. The band is seated by the orders of preference on first open. The trade-offs accepted in revision Q |
| **Stands, from section 8** | 8.1 (the place model, with 7 floor places), 8.4's one rule (the view follows the selected player), the band strip, Player settings, Stands at, undo of a move, the migration, the phases' rule "not installed before the room draws from places" |
| **Replaced by this section** | 8.2 (views as plates and layers, catalogue format 2, its sizes and render hours), 8.3 (push, then dissolve), 8.5's rows for `StageArt` and the catalogue jobs, 8.6's phases V3 and V4, 8.7's questions 4 to 6. Sections 2.4 to 2.8 and 3.1 to 3.4 (the 2D method) no longer describe what will be built |
| **Gone as problems** | Other players' gear in a player's view (it was 39 layers per neighbour per view; now it is simply there). 28 to 40 hours of layer rendering. A late view. The 16 Nolly rigs as 16 pictures per place (now 4 heads and 4 cabs, stacked by the app) |

### 9.1 The engine

**Recommended: Google Filament, drawing with Metal, behind one small interface of our own (`stage::Live`), so that the choice can be changed after the prototype without touching the Stage.** It needs one download that the owner must approve (below). If the owner wants no download at all, the fallback is SceneKit, which is on every Mac and which the probe in 9.11 ran today; its cost is that Apple has stopped developing it.

What was compared, for a JUCE C++20 app built with CMake and Ninja, deployment target macOS 12:

| | Quality reachable | Into a JUCE window | Size in the app | Licence | To install | Risk |
|---|---|---|---|---|---|---|
| **SceneKit** (Apple) | Physically based materials, image-based light, local light and reflection probes with parallax correction, area lights, shadowed spots (soft by sampling), screen-space ambient occlusion and reflections, depth of field, HDR with a colour-grading table. All present in this Mac's SDK headers (checked). A lightmap needs a shader modifier; shadows and tone curve are only partly ours to tune | An `SCNView` is an `NSView`; the API is Objective-C, which the project already compiles (`Snapshot.mm`). The easiest of all | 0 | None | Nothing | **Soft-deprecated by Apple at WWDC 2025**: it keeps working, gets only critical fixes, and Apple names no removal date. The SDK on this Mac (Xcode 27.2) carries no deprecation marks on `SCNView` or `SCNRenderer` yet. We would be building the app's signature view on a framework with no future, and could fix nothing inside it |
| **RealityKit** on macOS (Apple) | Apple's current engine: physically based, image-based light, shadows. No lightmap slot in its standard material; little control of tone mapping and post effects | **Swift only.** The app has no Swift; CMake can build it, but every call needs a bridging layer. Drawing on demand into our own Metal texture is `RealityRenderer`, macOS 15 and later (Apple's page; not tried) | 0 | None | Nothing | Lowest platform risk, highest fit risk: aimed at AR and visionOS, the documentation for Mac use is thin, and it would raise the app's minimum macOS from 12 to 15 |
| **Our own renderer on Metal** | Whatever we write. For a baked room and a few lit objects that is a known list: PBR shader, prefiltered environment, shadow maps, lightmap, ambient occlusion, depth of field, tone map | A `CAMetalLayer` in an `NSView`. Full control of when a frame is drawn | Under 1 MB | None | Nothing | Platform risk none; **our** risk the highest. Several thousand lines that only we maintain, and every error in them is one the owner sees as "not as good as the render". Agents cannot judge a picture as well as they can judge a test |
| **Filament** (Google, Apache-2.0) | Built for exactly this: physically based materials that match Blender's Principled shader through glTF (clear coat, sheen, anisotropy), prefiltered image-based light, many lights with soft shadows, screen-space contact shadows, ambient occlusion, screen-space reflections, depth of field, bloom, vignette, temporal anti-aliasing, and a tone mapper we can replace with our own curve. Weak point: **one environment light per scene** (their documentation), so no local probes; lightmaps are done in the material (emissive on a second UV set), not by a built-in feature | C++ API. It draws into a `CAMetalLayer` we hand it, or into a texture; a frame is drawn only when we ask. It runs its own backend thread | Static libraries, **estimated 10 to 20 MB** on Apple silicon (not measured; the prototype measures it) | Apache-2.0: free for commercial use, a notice in Credits | **Yes: one download**, `filament-v1.81.1-mac.tgz`, 45.6 MB, from the project's GitHub releases (version of 2026-12-04, read from the release list today). It holds the libraries and the build tools (`matc`, `cmgen`, `mipgen`) | Open since 2018, kept alive by Google for Android, and released regularly (1.81.1 on 2026-12-04). If that stopped, the version we ship keeps working as long as Metal does, and the source is ours to patch. The dependency is real: a library to update and a build step for materials |
| **bgfx** (BSD-2), **The Forge** (Apache-2.0) | Neither is a renderer. They are layers over the graphics API for teams writing their own renderer | As Metal | 1 to 5 MB | Free | A download | All the work of our own renderer, plus a dependency, for a portability we do not need |
| **Godot** (MIT), embedded | A full engine: baked lightmaps and probes made in its own editor, reflections, depth of field, Filmic and AgX tone curves | "LibGodot" shipped in Godot 4.6 (early 2026) and lets a host own the loop. On macOS the stock library builds expose only a headless display path; drawing into a host's view is still the work of side projects (seen in their notes today; not tried). Godot also brings its own audio and input, which must be switched off | Tens of MB (estimate) | Free | The editor and a custom build of the engine | An engine inside an app that only needs a renderer. Its editor becomes part of the art pipeline. High effort, new and moving embedding code |
| **Unreal** | The highest | Not designed to live in another app's window | Hundreds of MB | 5% of revenue above $1M for games; a paid seat licence for other software | The launcher and tens of GB | No |
| **Unity** | High | "Unity as a library" is offered for phones; I know of no supported way into a Mac app's window (not checked today) | 100 MB or more | Free below $200K a year, then paid seats | The editor | No |

**Why Filament over SceneKit.** Both can draw this room. SceneKit costs nothing today and its probes are better. But the Stage is the first thing anyone sees of Live Room and is meant to last, and the one thing known about SceneKit's future is that it has none. With Filament the tone curve, the shadows and the anti-aliasing are ours to set, the path from Blender is the well-worn one (Principled shader to glTF to Filament), and a fault can be fixed in source. **Why not our own renderer:** it removes the dependency at the price of owning every pixel error. It stays the second fallback, and the `stage::Live` interface is what keeps it possible.

**To install, if this is approved** (nothing has been): the Filament release named above, unpacked under `third_party/filament` (ignored by git, like JUCE). Blender 3.6 is already here. Nothing else. Texture compression uses Filament's own `mipgen` first; if its quality is not enough, the alternative is ARM's `astcenc` (Apache-2.0, another small download, to be asked for then).

**How it sits in the JUCE window. To be settled by the prototype, in this order:**

| | How | For | Against |
|---|---|---|---|
| **B. A Metal view of its own, and one transparent overlay above it** (first choice) | The room is a native view with a `CAMetalLayer` (JUCE's `NSViewComponent`); the engine presents into it. Everything drawn over the room (tags, heading, hint, offer pills, "Not being recorded", the drag tag, **and the Add player sheet**, which today is a child of the Stage that overlaps the room) moves into one transparent JUCE component embedded above it (`addToDesktop (0, thatView)`) | No picture ever passes through the message thread or becomes a JUCE image. Moves are paced by the display | A native view covers everything JUCE paints under it, hence the overlay. Two JUCE peers in one window: key focus, command keys and VoiceOver must be shown to work. Test screenshots must be put together from the engine's frame and the overlay |
| **A. The engine draws into an IOSurface and the Stage paints it** (fallback) | As today: `paint()` draws one picture; nothing else changes | Simplest. Overlays, sheets and screenshots work as they do now | Measured (9.11): CoreGraphics takes 2.2 ms to draw a 2120 x 1200 picture when the colour spaces match and 5.5 ms when they do not, 3.6 and 9.2 ms at 2880 x 1500, on the message thread, per frame. And JUCE 9.0.5 keeps a copy of every image it draws (9.6), about 10 to 17 MB allocated per frame of a move |

A is acceptable for stills and marginal for 60 frames a second on a large window. The prototype tries B, and falls back to A only if B's focus or accessibility problems do not yield.

**The interface that hides the engine** (a proposal; names may change). The only file that includes an engine header is `Source/StageLive.mm`.

```
namespace stage
{
struct Pose        { position, target, lensMm, focusDistance, fStop };
struct Placed      { item, spot, transform, ownerId, memberId };          // what layout() gives today as Piece, plus where
struct ControlLook { node, value 0..1, lit, known };                     // a knob's turn, a lamp
struct SceneState  { items, controls, outlined owner, selected instrument, lit places, chosen place };

class Live                                    // message-thread API; owns the render thread
{
    void setScene (SceneState);               // the latest wins, as Art::request does
    void show (Pose);                         // a cut
    void moveTo (CameraPath, seconds);        // the render thread runs the clock
    Pose poseNow() const;   bool moving() const;
    std::function<void()> onSettled;          // the overlay lays its tags out again
    Stats stats() const;                      // frames drawn, last and worst frame time, tier, bytes held: for the tests
    void* nativeView();
};
}
```

Everything else is pure and has no engine in it, so it is tested by table with no window and no GPU, as `StagePlaces` is: the scene from the band (`Source/StageScene.*`), the camera's views, paths and fit (`Source/StageCamera.*`), picking against simple shapes (9.7), and the controls table (9.5).

### 9.2 Quality: staying close to the approved renders

The room does not change and its lights do not move. So almost all of its light is worked out once, in Cycles, by the same scene that made the approved pictures, and the real-time engine only adds what depends on the band.

| Part | How |
|---|---|
| **The room's own light** | **Lightmaps baked in Cycles** (diffuse, direct and indirect, no colour, 32-bit, denoised) onto a second UV set of the floor, walls, ceiling, riser, rugs, panels and traps. They hold every light's bounce and the direct light of every lamp that is not a key light (sconces, wall wash, downlights, cloud fills). This is the part that will look most like the renders, because it is the renders' own light. Baked with the room empty. A bake is hours, not days, and is redone only when the room or its lighting changes; the rule that the band's app must not be running applies to bakes as to renders |
| **The key lights** | The eight track spots (`study.json` `lights.tracks`) stay real lights in the engine, at their real places, with shadow maps. They are what throws the guitar's and the stand's shadow across the rug in `c_guitar1_amp.png`. Their direct light is left out of the lightmaps so that it is not counted twice |
| **The gear that changes** | Lit by those spots (with shadows), by one environment baked in Cycles from the middle of the empty room (ambient light and reflections), and by each model's own ambient-occlusion map, which does not depend on where it stands |
| **Contact** | Screen-space ambient occlusion, and screen-space contact shadows on the key lights, so that feet, pedals and stands sit on the floor instead of floating |
| **Reflections** | The room environment for everything; screen-space reflections on the floor if the prototype shows they help more than they shimmer |
| **Tone** | Blender's Filmic, Medium High Contrast, at the study's exposure, **measured from Blender itself** (a colour ramp sent through its view transform) and given to the engine as its tone curve. Check: a grey card and a colour chart in the engine land within 1/255 of Blender's |
| **Lens** | Depth of field from each view's focus distance and f-stop in the room file; the look test's vignette |
| **A still that sharpens** | Because frames are drawn only on a change (9.3), the frame after the last change can be followed by about 8 to 16 more that accumulate (temporal anti-aliasing with a still camera), and then drawing stops. That is what tames the thin things: strings, leads, slats, knob edges. It costs a quarter of a second of GPU once per change |
| **The measure** | The stage-artist renders **truth pictures** in Cycles (the home view and two players' views with a reference band), as the catalogue had. `Tests/stage_look.py` shows the engine's frame beside each, first for the eye, then with a number (mean difference after a small blur) whose limit is set when the owner approves the prototype |

**What will visibly fall short of Cycles.** Said plainly, so that the prototype is judged against this list and not against perfection:

1. **Reflections are of the room, not of the neighbours.** A lacquered guitar body, chrome hardware and the oak floor reflect a blurred copy of the empty room. In Cycles the floor shows a soft image of the amp standing on it.
2. **One shadow per piece of gear, from its key light.** The faint second shadows from sconces and downlights are missing; ambient occlusion stands in for them.
3. **Gear does not colour its surroundings.** A red rug's glow on a cab, a pale amp lightening the wall behind it: the lightmaps were baked with the room empty.
4. **The ambient light on gear is the same everywhere** (one environment for the room). A guitar by the wall and one in the middle get the same fill; the key lights hide most of this.
5. **Shadow edges** are softened by filtering, not by the lamp's true size, so they do not widen with distance as convincingly.
6. **During a move** the picture is plainer: lower resolution on large windows, no accumulation, some shimmer on the slat walls. It sharpens when the camera stops.
7. **Glass** (the booth window, the control-room window) shows a baked or blurred reflection that does not shift correctly as the camera moves.
8. **Brushed metal** loses its stretched highlights unless set by hand: Blender 3.6's exporter does not carry anisotropy.
9. **Procedural surfaces become textures**, so they have a finest detail. In the pedal close-up a pedal's face will be near that limit (9.6).

**What the stage-artist's real-time look test found** (commit 57e2f5d; Blender's own real-time renderer, Eevee, on the approved room with eight places; `build-art/look/eight/eevee/`, beside Cycles in `build-art/look/eight/home/`). Eevee is not the engine we will use, but it is the same kind of renderer fed by the same scene, so it is the first evidence of the gap. Mean difference from the Cycles picture about 0.02 (of 1), and about 10% darker overall. Where it falls short agrees with the list above and adds to it: cymbals and small chrome go dark (there is too little for them to reflect: item 1, and the reason the environment must be baked from inside the lit room); contact shadows are weaker (item 2); baked bounce light does not follow gear that has moved (item 3); glass (item 7); and the sconces' light on the ceiling corners comes out as hard ellipses, which a lightmap baked in Cycles avoids. Its own light bake took about four minutes a view and a frame 20 to 40 s at 128 samples, which says nothing about an engine's frame time.

The slat walls are the hardest single thing: hundreds of thin boxes that waste lightmap space and alias in motion. The stage-artist should expect to bake them as flat panels with the slats in a normal map and a few real slats near the cameras, and the prototype must include one slat wall.

### 9.3 Never disturbing the audio

The band plays through this Mac while the Stage is on screen. This Mac is a fanless MacBook Air (Mac17,4, Apple M5, 10 cores, 16 GB, a 2880 x 1864 display): heat it and the processor slows, and the plugins lose headroom. So the rule is about work done, not only about threads.

**1. The engine draws only when something changes. It never animates on its own.**

| State | Frames drawn |
|---|---|
| Nothing changes (the band plays, meters move in the strip, nobody touches the room) | **None.** The strip's meters are JUCE's and repaint as today; they must not make the room draw |
| A change: the band, a plugin's amp or board, a lamp, a knob from the phone, pointing at gear (its outline), a selection, a place lighting, a window resize | One frame, then the accumulation of 9.2, then nothing. At most about half a second of drawing |
| A camera move | At most 60 a second, for at most about 0.9 s |
| A knob being dragged | One frame per change of value, at most 60 a second, without accumulation until release |
| The Stage is not the showing tab, the window is hidden or covered | None. Changes are remembered and drawn when it shows again. After a minute hidden the engine gives up its render targets (not its models) |

No lamp flickers, no cymbal sways, no dust drifts. Anything of that kind would need an owner's decision against this rule.

**2. Threads.**

| Thread | Does | Never |
|---|---|---|
| **Audio thread** | Nothing new. No code in `docs/realtime-rules.md` section 1 changes, and nothing the engine holds is read there | |
| **Message thread** | Builds the `SceneState` from the band (pure data), reads plugin parameters (9.5), places the overlay, picks against simple shapes | Never calls the engine, never waits for a frame |
| **One render thread**, owned by `stage::Live` (it replaces `stage::Art`'s thread) | Owns every engine object. Loads models and textures, runs a move's clock, draws, presents | Never touches `Engine`, a `Member` or a plugin. Never real-time priority, never in the audio workgroup. User-initiated quality of service during a move, utility otherwise |
| The engine's own threads | Filament runs a backend thread and a few workers. Their number is to be limited to two if its configuration allows (to be confirmed in the prototype), so a frame can never occupy every performance core | |

A slow frame therefore delays only the picture. The message thread, which feeds the meters and serves the phones, is not in the path of a move at all: the render thread works the camera's position out from the clock.

**3. Budgets.** Targets for a 1440 x 900 window (a room area of about 2120 x 1200 pixels), a full band in the room. The probe (9.11) shows they are reachable in kind; the prototype replaces them with measurements on the real room.

| | Budget |
|---|---|
| GPU time for a frame of a move | 8 ms (half of a 60 Hz frame) |
| Processor time for a frame, all of the engine's threads | 4 ms |
| Message-thread time for a frame | Under 1 ms with the view of its own (B in 9.1); under 6 ms if the picture is painted (A) |
| Triangles on screen, worst case | 1.5 million |
| Memory | 9.6 |
| On a larger room area | The move is drawn at three quarters or half size and scaled up; the still that follows is full size |

**4. Under pressure.** `NSProcessInfo.thermalState`, Low Power Mode and the audio engine's own counters decide a tier; the render thread reads it per frame.

| Condition | What the Stage does |
|---|---|
| Normal | As above |
| Thermal state "fair", Low Power Mode, **or a take is being recorded** | Moves at half size, shorter accumulation. Nothing else changes |
| Thermal state "serious" | No moves: the camera cuts, as with Reduce Motion. Stills without accumulation |
| Thermal state "critical" | The room keeps its last picture and redraws only for a change of band or view, at half size |
| The audio engine counts a late block during a move (`Timeline::lateBlocks`, an atomic the message thread may read) | That move ends as a cut, and the tier drops one step for the rest of the session. Audio first, without asking |

The room is never blank and never shows a wrong band: a tier changes how a picture is made, not whether.

**The rule for moves while players' sound is running (built 2026-12-10, from L0's finding).** Held at the full tier while the camera moved, six plugins' slowest audio block was higher in three pairs of three (up to 10,422 against 6,751 us; no late block, no xrun). So: **while there is any player in the band, a move is drawn at tier 1 whatever tier the view has chosen, and the full tier is used only for the still the move ends on** (`Live::setMovesCheaply`, set by the Stage from the band; the view's own choice still lowers it further for a take, a warm Mac or late audio). The still does not arrive in one jump: on the frame the camera stops, the picture takes its full size and its anti-aliasing (edges go from slightly rough to clean, thin things like strings become whole), and occlusion, bloom and the depth of field come up over the next 18 frames (0.3 s). Looked at on the move to guitar 1, frame by frame and beside a tier 1 still from the same place: no patch of eight changes by more than 1.2 in 255 on the frame of the change, nor by more than 0.5 in 255 between any two frames of the fade; shadows' edges do not move. What it costs: 18 to 20 full-tier frames after each move. **Not yet shown:** that the full-tier still leaves the slowest block alone. The six-plugin test was run for it and is void, because a Blender export was running on the same Mac (784 late blocks at rest); it is to be repeated in a quiet window. **Tested on 2026-12-10 in the afternoon and not passed (9.11): with the full tier held for the stills, the six-plugin test had 21 late blocks in three minutes of moving and none at rest, on a Mac that was not idle. Whether the cause is the full tier's frames or the change of tier at each end of a move was not found. Until it is, the full tier is not safe to use while players' sound is running; the view's own choice on a warm Mac (tier 1 throughout) passed cleanly once.**

**5. The measurable rule, and its test.** `Tests/stage_live_audio.py` (qa-tester), in a `build-drums` test copy with its own data folder, output muted, six players with their plugins loaded and the test signal through each (`studio` `signal`), at the band's own device settings:

- **At rest, 60 s:** `stats().framesDrawn` does not advance, and the process's CPU is within half a percentage point of the same band with the live room switched off.
- **Ten minutes with a camera move every 2 s** (far more than anyone will do), against ten minutes with the camera still: `lateBlocks` and `underruns` no higher (expected: zero in both), `CaptureSink::dropped` zero while a take is recorded across it, and `slowestBlockMicros` no more than 20% above the still run's.
- **Twenty minutes of the same:** the thermal state stays nominal.
- **Sixty changes of view and of plugin:** the footprint levels off (method in 9.6).
- Frame time: median and 95th percentile per tier, from `stats()`. GPU share from `ioreg` (`IOAccelerator` performance statistics) and energy from `top`, since `powermetrics` needs an administrator.

If the first two cannot be met, the live room does not ship, whatever it looks like.

### 9.4 The camera

**Views are data, not pictures.** A view is a camera position, where it looks, its lens, its focus and f-stop (`study.json` already holds these for `home_a`, `p_guitar1`, `p_drums` and the others), plus the list of things that must stay in frame. There is the whole room, one view per place, and one per pedal (9.5). P1's rule of cropping a master picture goes: the room area is always filled, and the camera widens its field of view, from the designed lens, only as far as needed to keep the view's list in frame at that shape of window. The fit is a pure function with a table test.

**The view rule (owner, 2026-12-10: "make sure when we move to the close up view we get the entire rig in the image and the drums should move to behind the kit").**

- **A player's view contains the whole rig**: the instrument, the amp, the complete board and the mic, inside the view's **safe area**, at every size and shape of window. The safe area is the part of the room area that the interface never covers (heading, tags, Player settings when open); the ux-designer sets it in Revision R, as fractions of the room area, and the engine takes it as data.
- **The drummer's view is from behind the kit**, looking over it into the room. It replaces "over the shoulder" in 9.0's table and wherever section 8 says so.
- **The stage-artist** makes each view's camera so that this holds at the reference shape (16 : 10), lists in the view what must stay in frame (the rig's bounding boxes, by name), and adds a check to the export that fails when a listed thing falls outside the safe area in the reference picture.
- **The engine widens, never crops.** A view's camera is designed for one shape of picture. When the room area has another shape, or the safe area is smaller than the picture, the engine widens the field of view (from the same position, towards the same point) until every listed box is inside the safe area, and never narrows it below the designed lens. It does not move the camera to do this (the position was chosen clear of gear), and it never cuts the picture. Where the safe area is not in the middle of the room area (Player settings open over one side), the point looked at is put in the middle of the safe area by a lens shift, so the lens widens only for what the shape takes away. If a rig cannot be held even at the widest lens allowed (14 mm on the 36 mm frame), the engine uses the widest and says so in `stats()`; the export's check is what keeps that from happening. The fit is the pure function of the paragraph above, with a table test over window shapes from 4 : 3 to 21 : 9 and with Player settings open.

**The move** is a real camera travelling through the room.

| | |
|---|---|
| Path | Along a small **camera graph** in the room file: the views, a few waypoints in the open middle of the horseshoe and round the sides of the riser, and the straight runs between them that are clear. The art build checks every run against every place holding its largest gear, with 30 cm to spare, as it checks leads and boards today. So the camera never passes through a cymbal, whatever the band |
| Whole room to a player, and back | One run, or two round a corner, smoothed. 0.45 to 0.9 s by distance, eased in and out. Position, aim point, lens and focus all travel together. The horizon stays level |
| **Player to player: directly** | **Recommended**, replacing revision Q's "by way of the whole room" for players out of frame: the camera travels the graph from one view to the other in one move, backing off a little in the middle so the eye catches the room. With a live camera this shows where the other player stands better than a stop at the whole room, and in half the time. The drummer's view, from behind the kit, is reached round the side of the riser |
| **Never through anything** (owner's rule of 2026-12-10, for the drummer's view and for every move from one player to the next) | **A move is an orbit about the subject** (`Source/StageLivePath.h`, built and tested in L0). Every view has a subject, the point it looks at. During a move the direction of looking turns from the old view's to the new one's, the distance to the subject goes from the old to the new, and the camera is wherever that puts it. Going in to a closer view, the middle of the picture goes over to the new subject in the first third of the move and stays on it; going out, the same played backwards. So the subject is in the picture all the way, the picture never swings to the floor or a wall, and a view from the far side of something (behind the kit; down on a pedal from the player's side) is reached by going round it. Which way round (the short way or the long), how high (looking down up to 40 degrees more steeply in the middle, which carries the camera up and over) and how far out is chosen when the move starts: the plainest way whose whole path stays out of every **keep-out box** (each placed piece of gear's box grown by 30 cm, the riser with its kit and stands as one box, the walls and ceiling moved in by 30 cm, the track lights' height). The path checked is the path flown: both are one function. A box that holds the start may be left once and one that holds the end entered once, since a view stands within the margin of its own gear. **If no way is clear the camera cuts**; the one case found is from a pedal straight to a view on the far side of the kit, which the Stage is to take by way of the player's own view (L3). The camera graph of the first row is not needed for this and is dropped unless a room turns up that the rule cannot serve |
| A new click during a move | The camera turns for the new target from where it is. Left or Right held down still cuts from view to view |
| Reduce Motion | A cut: one frame from the new view. No dissolve, as revision Q has it |
| While Player settings opens | The room takes its new width at once and the move runs in it; a live camera does not mind a resize in the middle |

**Looking around freely: not in the first version, and never without limits.** Recommended: the first version has the fixed views and the moves between them, and nothing else moves the camera. A later phase may add a **bounded look**: a drag on bare floor turns the camera a little (about 15 degrees to either side, 8 up and down) and a scroll steps in or back a little, on a leash the stage-artist sets per view, springing back on Escape or the next move. The camera machinery above already allows it; it is input and limits, no new engine work. A free camera is not recommended at any stage: people get lost in it, it needs collision, and every angle of the room and the back of every amp would have to be finished art. This is the owner's call (9.10, question 4).

**Frame time.** The target is 60 frames a second for the length of a move. A move is driven by the clock, so a slow frame means fewer frames, never a longer or a jerky move. Two frames in a row over 25 ms: the rest of that move, and the next, are drawn one size step lower. One frame over 100 ms (a model arriving cold): the move ends as a cut. A model that is not loaded when the camera arrives fades in when it is; the camera does not wait for it.

### 9.5 The pedal close-up, and turning the real knobs

**What happens.** In a player's own view, a click on a pedal takes the camera down to that pedal: looking almost straight down from the player's side, the pedal filling a little over half the height, its neighbours in frame to either side, the floor soft behind. Its knobs turn, its footswitch and toggles click, and they set the plugin's real parameters. Left and Right step along the board in signal order. Escape, or the heading, goes back one step: pedal, player, whole room.

**Recommended: the camera goes to the pedal; the pedal does not rise to the camera.** The room stays one real place, the board stays lit by the room's own light, the neighbours are in sight for stepping along, and it is the same camera machinery as every other view. A pedal lifted into the air would need its own lighting and would hide the board it came from. The cost: a pedal on the floor is lit by a spot from above and may sit in the guitar's shadow, so the close-up adds a soft light that travels with the camera, like looking down with a lamp. The owner's words were "have it come up"; if that meant the pedal itself lifting, this is the place to say so (9.10, question 2).

**The close-up's light and sharpness, as built in L0 (2026-12-10).** The owner found the close-up too dark and soft to use, and then that the pedals did not look like the plugin's (the stage-artist is rebuilding them: pale silver plates, bright rims, printed words). So:

- **The lamp is near white, the room stays warm.** A soft box travels with the camera: five lamps without shadows, at the middle and corners of a square 0.4 m wide, placed where a plate lying flat mirrors it to the camera, so a metal plate has something broad and neutral to reflect. Under the room's amber spots alone a silver plate reads brown, because a metal shows only what it reflects. The lamp is dark in the whole room and in a player's view and comes up with the move down (`Pose::closeUp`, 0 to 1, blended along the move), so the two lights cross over on the way.
- **All of it is data**: watts, colour, where it is from the camera, how far it reaches, how broad it is (`closeUp` in the export's `lights.json`, or `closeUpLight` in `live.json`; a test sets it with `closelight`). The figures are **not settled**: they were tried on the old pedal materials only to see that the means works (silver reads R 181 G 178 B 174 under it, against R 103 G 88 B 76 without), and are to be settled on the new board.
- **No depth of field in a close-up.** The engine's depth of field is worked out at half size and softens what is in focus too: at 0.54 m and f/5.6 no knob's pointer was readable, and the same picture without it is crisp. A view focused nearer than 1 m is drawn without it (`depthOfFieldNearest`). This is a place where the live room departs from the Cycles picture on purpose: a close-up is a view to work in.
- **Printed words.** Not yet tried: there is no lettering in the present export. What is known: pictures go to the GPU as ASTC 4 x 4 at the finest (macOS's encoder offers 4 x 4 and 8 x 8 only), a picture with no compressed copy is decoded and sent uncompressed, and the gear's pictures are sampled as the model says, without anisotropic filtering, which matters most in a player's view where the board lies at a low angle. To be checked on the new board at the smallest window: 4 x 4 against uncompressed for the lettering map, and the filtering.

**Labels.** The pedals carry no names and no lettering, and that stays (the makers' artwork is not ours to copy). So in the close-up each control gets a plain label of our own beside it, drawn by the overlay and anchored to the control in 3D: the words the phone already uses ("Drive", "Level", "Tone"). While a knob is turned, its value shows in the plugin's own words (`getText`: "4.5", "-12 dB").

**The map.** One table, `Assets/stage/controls.json`, shared by the art and the app: for each pedal, its controls, each with the model's node, its kind, the plugin's parameter name, and how the node moves. **Confirmed by plugin-host on 2026-12-09 with the three plugins loaded** (`Tests/plugin_pedals.py`; every name below was right as first written). The knobs are now listed in the order they sit on the pedal's face: the top row left to right, a semicolon, then the lower row left to right. `docs/plugin-pedals.md` section 8.3 has the full table: each control's place, range, steps, words and direction.

*Archetype Nolly X.* Section switches: `Active Pre FX Section`, `Active Post FX Section`.

| Pedal | Knobs, in face order | Other controls | Footswitch |
|---|---|---|---|
| Compressor | `Compressor Compression`, `Compressor Level` | Toggle below the knobs: `Compressor Attack` (`Smooth` 0 left, `Snappy` 1 right) | `Compressor Active` |
| Overdrive 1 | `Overdrive-1 Drive`, `Overdrive-1 Level`; `Overdrive-1 Tone` | Toggle between the top knobs: `Overdrive-1 Bright` (`Off` 0 down, `On` 1 up) | `Overdrive-1 Active` |
| Delay 1 | `Delay-1 Mix`, `Delay-1 Feedback`; `Delay-1 Time`, `Delay-1 Tone` | Toggle in the middle: `Delay-1 Sync` (`Ms` 0 down, `Note` 1 up). While it reads `Note` the Time knob sets `Delay-1 SyncNote` (21 steps, `1/64T` to `1/1D`) instead, and the read-out shows whichever is in use | `Delay-1 Active` |
| Overdrive 2 | `Overdrive-2 Gain`, `Overdrive-2 Level`; `Overdrive-2 Bass`, `Overdrive-2 Treble` | | `Overdrive-2 Active` |
| Delay 2 (after the amp) | `Delay-2 Mix`, `Delay-2 Feedback` (either side of the read-out); `Delay-2 Low Cut`, `Delay-2 Time`, `Delay-2 Mod`, `Delay-2 High Cut` | Toggles above the read-out: `Delay-2 Sync` (`Free` 0 left, `Daw` 0.5, `Tap` 1 right), `Delay-2 Ping Pong` (`Off` 0 left, `On` 1 right). While Sync is not `Free` the Time knob sets `Delay-2 Note` (21 steps). Read-out only, no knob: `Delay-2 Tempo` (40 to 240 BPM) | Left: `Delay-2 Active`. Right: tap tempo, **not a parameter** (answer 4) |
| Reverb (after the amp) | `Reverb Mix`, `Reverb Decay`; `Reverb Low Cut`, `Reverb High Cut` | | `Reverb Active` |

*Tone King Imperial MKII X.* Section switches: `Wah Section Active`, `Pre FX Section Active`, `Post FX Section Active`.

| Pedal | Knobs, in face order | Other controls | Footswitch |
|---|---|---|---|
| Wah | None on the pedal | The treadle: `Wah Position` (0 % heel down, 100 % toe down). Beside it in the plugin, not on the pedal: `Auto-Wah Active`, `Auto-Wah Attack`, `Auto-Wah Release`, `Auto-Wah Sensitivity` | `Wah Section Active` is its on and off (a switch beside the pedal in the plugin) |
| Compressor | `Compressor Compression`, `Compressor Volume`; `Compressor Blend` | Toggle between the top knobs: `Compressor Speed` (`Slow` 0 down, `Fast` 1 up) | `Compressor Active` |
| Overdrive 1, Overdrive 2 | `Overdrive N Drive`, `Overdrive N Level`; `Overdrive N Treble`, `Overdrive N Bass` | | `Overdrive N Active` |
| Chorus (after the amp) | `Chorus Mix`, `Chorus Rate`; `Chorus Depth` | | `Chorus Active` |
| Delay (after the amp) | `Delay Mix`, `Delay Feedback` (either side of the read-out); `Delay HPF`, `Delay Time L`, `Delay Time R`, `Delay LPF` | Toggles above the read-out: `Delay Sync` (`Free` 0 left, `DAW` 0.5, `Tap` 1 right), `Delay Stereo Mode` (`Single` 0 left, `Dual` 1 right). While Sync is not `Free` the two Time knobs set `Delay Sync Note L` and `Delay Sync Note R` (21 steps). The Time R knob is dark and dead while Mode reads `Single`. Read-out only, no knob: `Delay Tempo` (40 to 240 BPM) | Left: `Delay Active`. Right: tap tempo, **not a parameter**; the plugin draws it black while Sync is not `Tap` |
| Reverb (after the amp) | `Reverb Mix`, `Reverb Pre-Delay`, `Reverb Decay`; `Reverb Low Cut`, `Reverb High Cut` | | `Reverb Active` |

*Darkglass Ultimate.* Section switches: `Pre-FX Section Active`, `Preamp Section Active`, `Post FX Section Active`.

| Pedal | Knobs, in face order | Other controls | Footswitch |
|---|---|---|---|
| Compressor | `Compressor Compression`, `Compressor Level`; `Compressor Blend` | | `Compressor Active` |
| Auto-wah | `Auto-Wah Sensitivity`, `Auto-Wah Range`; `Auto-Wah Attack`, `Auto-Wah Decay` | | `Auto-Wah Active` |
| Octaver | `Octaver Octave 1`, `Octaver Octave 2`; `Octaver Level` (the dry level) | | `Octaver Active` |
| Fuzz | `Fuzz Gain`, `Fuzz Level`; `Fuzz Tone`, `Fuzz Mix` | | `Fuzz Active` |
| The preamp pedal (`Preamp Model` chooses which of the two, `B7K` 0, `VDU` 1; already followed; both have the same controls in the same places) | `Preamp Master`, `Preamp Blend`, `Preamp Level`, `Preamp Drive`; `Preamp Bass`, `Preamp Low-Mids`, `Preamp High-Mids`, `Preamp Treble` | Toggles, three positions each, 0 down, 0.5 middle, 1 up: in the left half `Preamp Attack` above `Preamp Low-Mid Frequency`, in the right half `Preamp Grunt` above `Preamp High-Mid Frequency`. Not on the pedal: `Preamp EQ Link`, and with the link off and distortion off the four tone knobs are the plugin's second set (`Preamp Unlinked Bass` and so on, names confirmed), as the phone shows | Left, with its own lamp: `Preamp Distortion`. Right, with its own lamp: `Preamp Section Active` (bypass); off, the plugin dims the whole pedal |
| Chorus (after the cab) | `Chorus Rate`, `Chorus Depth`; `Chorus Mix` | Toggle between the top knobs: `Chorus Stereo` (`Off` 0 down, `On` 1 up) | `Chorus Active` |
| Delay (after the cab) | `Delay Mix`, `Delay Feedback` (either side of the read-out); `Delay Tone`, `Delay Time`, `Delay Tape Saturation`, `Delay Modulation` | Toggles above the read-out: `Delay Sync` (`Free` 0 left, `App` 0.5, `Tap` 1 right), `Delay Ping Pong` (`Off` 0 left, `On` 1 right). While Sync is not `Free` the Time knob sets `Delay Sync Note` (21 steps). Read-out only, no knob: `Delay Tempo` (40 to 240 BPM) | Left: `Delay Active`. Right: tap tempo, **not a parameter** |

**Asked of plugin-host before any of this is built, and answered** (2026-12-09, plugins loaded in a muted test copy; detail and what stays unconfirmed in `docs/plugin-pedals.md` section 8):

1. *Confirm every name above against the three loaded plugins, and which parameter each knob position on each pedal's face is.* **Every name was right** and every one may be set by Live Room. The face order is now in the tables above.
2. *Each switch's direction.* **Every on/off switch, the section switches included, is `Off` at 0 and `On` at 1**, and the plugin's own window lights the lamp at 1. None runs backwards. (Nolly reports only the "active" parameters; the "bypass" names in its binary are not parameters.)
3. *For each toggle and read-out: how many steps, and their words.* In the tables: two-position toggles are 0 and 1, three-position ones 0, 0.5 and 1, the note choices 21 steps. The bass preamp's words for Attack (`Cut`, `Boost`, `Neutral`) and Grunt (`Neutral`, `Cut`, `Boost`) do not follow one order: the close-up shows the plugin's own word (`getText`), never one of ours.
4. *Whether any tap-tempo footswitch is a parameter.* **None is**, automatable or not. But the tempo it sets is: `Delay-2 Tempo` (Nolly), `Delay Tempo` (the other two), 40 to 240 BPM, linear. The plugin's own tap footswitch, pressed in its window, writes that parameter while the delay's Sync reads `Tap` (seen in all three). With Sync elsewhere it left the tempo alone on Nolly, and Tone King draws the footswitch black; Darkglass was not tried. So there are two honest choices, for the architect: (a) as written, the footswitch is part of the picture and does nothing; (b) the engine backs it: the Stage times the presses and writes the tempo, the footswitch answering only while Sync reads `Tap` and dead otherwise (as Tone King's own window draws it). Either keeps the rule that no control is drawn that the engine cannot back. **Decided for now (architect, 2026-12-09): (a).** The tap footswitch is a dead part of the picture in L0 to L4: it is not a control, takes no click and has no label. Backing it, (b), is a later item for the owner (9.10, question 13): the Stage would time the presses on the message thread and write the Tempo parameter in one gesture, only while Sync reads `Tap`.
5. *Whether a knob set from the host moves in the plugin's own open window.* **Yes, seen in all three:** lamps, toggles, knobs, the delays' read-outs, the wah's treadle and the bass preamp pedal all follow a `setValueNotifyingHost` at once, and the plugin marks its preset as edited.

Three more things the loaded plugins showed, which the close-up has to allow for: the delays' Time knobs turn one of two parameters depending on Sync (above); Tone King's and Darkglass's compressors have a row of gain-reduction dots that are meters, not parameters, so they stay dark; and with a section switched off, the plugin's own window leaves that page (the Stage's help line for a switched-off section, in the table below, is the right place to say so).

**Reading and writing, on the message thread only**, exactly as `followPluginAmps` does:

- The parameters are found by name when the plugin instance changes, never at a read (each of the three plugins lists more than 2,100 parameters), and the pointers are dropped in the same place `followPluginAmps` drops its own. A name that is not found leaves that control still and unclickable, and is logged once: a plugin update can then cost a knob, never a crash.
- **Reading** is `getValue()` and `getText()`, JUCE's cached copies: no audio-thread work, no lock. Lamps for every board in the room are read with the amps, a few times a second (`Engine::followPluginPedals`, beside `followPluginAmps`). The pedal in close-up is read 30 times a second while the close-up is open. **No parameter listener is used:** a hosted plugin may call a listener from the audio thread, and polling a dozen cached values costs nothing and cannot break a real-time rule.
- **Writing** is `setValueNotifyingHost`, the call the phone's `param` command already makes. At most one write per control per frame while dragging. The wrapper carries it to the plugin's audio side by its own means; Live Room adds no audio-thread code and `docs/realtime-rules.md` section 1 does not change.
- A drag is one **gesture**: `beginChangeGesture`, the writes, `endChangeGesture`, and one `Engine::touch()` at the end, not at every step (the phone's path calls it at every step; at the rate of a drag that would mark the band changed sixty times a second).
- A control being dragged on the Stage ignores what it reads back until a moment after release, as the phone page does (protocol 7), so it does not fight its own hand.

Proposed engine surface for it (plugin-host builds it; the Stage and the tests are its only callers):

```
struct ControlValue { bool known; float value; String text; };
ControlValue Engine::controlValue (int memberId, const String& parameterName) const;
void Engine::beginControl (int memberId, const String& parameterName);
void Engine::setControl   (int memberId, const String& parameterName, float value01);
void Engine::endControl   (int memberId, const String& parameterName);
bool Engine::canUndoControl() const;   String Engine::undoControlName() const;   bool Engine::undoControl();
void Engine::followPluginPedals();     // lamps: the pedal's switch and its section's switch
```

| Question | Answer |
|---|---|
| **Undo** | Cmd Z on the Stage takes back the last gesture ("Undo Drive"), by the same rule as a move: only the most recent Stage action, and only while the parameter still reads what the gesture left it at. If the phone or the plugin's window has changed it since, the undo is no longer offered. Moves and gestures share the one list. Changes made on a phone or in the plugin's window are not undone from the Stage, as today |
| **The phones** | No new command and no change to `/state`. The Stage and the phone write the same parameter; a phone on that plugin's screen reads the new value at its next `/values` poll (a quarter of a second), and the Stage reads a phone's change at its own next read. Two hands on one knob: the last write stays (protocol 7). For companion-sync: confirm this with a test, and write the Stage into protocol sections 7 and 9 as one more place a plugin's settings are changed from |
| **The plugin's own window, if open** | Follows, because the write goes through the plugin's parameter (item 5 above, to be watched). A change made in that window moves the Stage's knob and lamp at the next read |
| **The lamp** | Lit when the pedal's own switch **and** its section's switch are on, read from the real parameters. This is now backed by the engine, so it is drawn: in the close-up, in the player's view and in the whole room. A click on the footswitch lights it at once and the next read confirms it. Changes from a preset, a scene or a saved band arrive by the same read |
| **The plugin is loading, or failed to load** | There is no parameter to read. The chosen plugin's board is still drawn (revision Q7), every lamp dark and every knob at its rest position, and **no close-up opens**: a click on a pedal does what a click on the board does today in that state (Player settings' Plugin menu, where the failure is explained). The heading's red dot already says something is wrong. "Not known" is thus never shown as "off" in a place where off would be believed |
| **The section is switched off** | The pedals' lamps are dark and the close-up says so in its help line ("The pedals before the amp are switched off in the plugin"), with the section switch offered there. For the ux-designer |
| **A plugin with no pedals** (Mantra, Superior Drummer) | No board, no close-up. Unchanged |
| **The amp's own knobs, later** | **The design allows it and should.** A control is a node on a model bound to a parameter; an amp's face is one more surface in `controls.json` (Tone King: `Rhythm Channel Volume`, `Lead Channel Tone`, `Amp Reverb`, `Amp Tremolo Speed` and the rest; each Nolly head has its own set), with one more view to stand in. Nothing in the engine, the protocol or the camera changes. Not in the first version: the amps' faces need modelling to that standard first |

### 9.6 The asset pipeline

**From Blender to the app.** One script, `art/stage_export.py` (stage-artist), replaces the catalogue's jobs. For each thing it writes a glTF binary with compressed textures, and for the room it also bakes the light.

| Step | What |
|---|---|
| Geometry | The same scenes that made the approved look (`stage_study.py`, `lookdev.py`, `amps.py`, `pedals.py`). **Each item once, at its own origin**, not once per place: the app puts it on a spot with the spot's position and turn from the room file |
| Procedural materials | Baked to textures per item: base colour, normal, and one packed map for occlusion, roughness and metal. Scanned maps (Poly Haven) pass through. Box-projected room materials are baked onto real UVs |
| The room's light | Lightmaps and the environment, as 9.2 |
| Controls | Every knob, toggle, footswitch, treadle and lamp is its own node, named as `controls.json` names it, with its pivot on its axis. `pedals.py` already builds each knob as a group with a turn |
| Picking shapes | For each item, a few boxes, cylinders and capsules that stand for it (9.7), written beside the model |
| Leads | Still laid by `pedals.py`'s rules and checks, exported per place and combination of instrument and amp jack: on the order of 70 small tubes, since a lead's path depends on where its two ends are |
| The room file | Places, spots, views, the camera graph, tag anchors and floor patches as 3D shapes, the key lights. One file, `stage.json` format 3, the single interface between art and app as before; the app still refuses a room whose places are not the engine's table |
| Build checks, kept | Boards and gear clear of each other, leads sound, gear on one rug or none, no view hides a place. **New:** every camera run clear of the largest gear; in every view, at the smallest room area, the heading's corner clear and each pedal at least 20 pt wide; every item within its triangle and texture budget; every control in `controls.json` present as a node |

**Budgets** (set here as targets; all sizes are estimates until the prototype and the first full export. The stage-artist's export check, `art/export_probe.py`, was being written as this was: it counts the real triangles and materials of every piece and lists which materials are procedural, and its numbers replace these where they differ).

| | Triangles | Textures |
|---|---|---|
| The room, with slat walls and dressing | 250,000 | Floor 4096, other surfaces 2048; four lightmaps at 4096 |
| A drum kit | 150,000 | 2048 |
| A guitar or bass | 40,000 | 2048: in a player's view it stands about 1,900 pixels tall |
| An amp, a head or a cab | 30,000 | 2048 |
| A pedalboard with its pedals | 60,000 | 4096 for colour: a pedal in close-up is about 1,000 pixels wide, the limit named in 9.2 |
| Keyboard; microphone and stand; cue mixer | 30,000; 15,000; 10,000 | 2048; 1024; 1024 |
| **On screen, eight players** | **about 1.5 million** | |

**Measured by the stage-artist's export check** (commit 57e2f5d; `art/export_probe.py`, `build-art/export_test/export_report.json`; Blender 3.6's own glTF and USD exporters, nothing installed):

- **Procedural materials do not survive the export.** Tolex, grille cloth, brushed metal and the box-projected wood come out as flat colour: each must be baked to image maps first. That is 17 of the room's 32 materials, 4 to 8 on each amp and 1 to 7 on each board. So "procedural materials baked to textures" in the table above is most of the export's work, not a detail.
- **Triangles, as modelled:** the room 163,000; the kit 89,000; the leads 80,000 together; a board 44,000 to 68,000; an amp 20,000 to 41,000; the Strat 62,000; the Les Paul 24,000; the microphone 11,000. **The P-J bass is 341,000** and must be reduced or swapped. A band of six comes to about 1.07 million in all, inside the 1.5 million budget once the bass is dealt with. The budget table's per-item figures stand as limits; the room and the kit are well under theirs, the boards at theirs.
- **Objects:** a board is 200 to 250 separate objects, an amp 100 to 270, the kit 200. Drawn as they are, a band would be some thousands of draw calls. **Each model is merged per material before export**, except the nodes `controls.json` names (knobs, toggles, footswitches, lamps, the treadle), which stay separate so they can move.
- An amp exported whole is a 10 MB file with its 2048 maps as JPEG; a pedal 0.3 MB.

**Eight places** are in `art/stage/study.json` `stations`, with ids, names and `takes` (commit 57e2f5d): Drum riser (`d1`), Back left (`b1`), Front left (`g1`), Front middle left (`v1`), Front middle right (`v2`), Front right (`g2`), Middle right (`m1`), Back right (`k1`). Each floor place has a stand, an amp, a microphone and a keys spot. **The build's silhouette check** (no place's gear hides more than 3% of another's in the home view) passes for a band of eight and of six and fails only for the fullest room, every floor place holding an amp, a stand and a board: the two front middle places, 2.5 m from the camera, must then cover something behind them. In a live room that matters only for picking, and the pick takes the nearest shape along the ray (9.7), so what is in front is what is clicked; anything hidden in the whole room is reached through its player's own view or the band strip. Accepted, and noted here so the check's failure for that band is not read as a fault.

**Loaded on demand.** At start: the room, and the models of the band as it is. A plugin's amp and board are read when a player first has that plugin (a fraction of a second, on the render thread; the old gear stays until the new is ready, then the swap). Gear nobody has is not in memory. A player's gear is held at half resolution unless theirs is the view being shown, which is what keeps a full room affordable. Until the engine has drawn its first frame after launch, the Stage shows a small stored picture of the empty room, so it is never black.

**Size of the app.**

| | Estimate |
|---|---|
| The room: geometry, surfaces, lightmaps, environment | 110 MB |
| Six guitars and basses, three kits, keyboard, microphone, cue mixer | 85 MB |
| Tone King (one model, four colours), Nolly (four heads, four cabs), Darkglass (two cabs, two preamp pedals) | 55 MB |
| Three pedalboards | 45 MB |
| The engine's libraries | 10 to 20 MB |
| **Total** | **about 300 MB, against 47 MB for today's catalogue** and section 8's 500 to 700 MB. **Budget: 250 MB**, to be met by supercompressed textures and by not giving every surface its largest size |

It stays out of git until it is to be installed, as section 8.2 said of the catalogue, with a copy on another disk.

**Memory.** The earlier budget of 150 MB for the art cannot be kept by a live room and was not kept by phase 2 either (below). **New budget: 350 MB of footprint above the same band with the art switched off, at 1440 x 900, with eight players in the room.** Estimated: the room 110, the viewed player's gear 40, seven others at half resolution 70, render targets and the layer's drawables 60 to 100, the engine 20. This is a real cost of the owner's decision and is stated as one (9.10, question 6). **Measured on the trial room (9.11): 1,946 MB with PNG pictures held uncompressed, and 227 to 302 MB for the engine with nothing in it. The budget does not stand as estimated; compressed textures come first in L1 and the figure is taken again then.** **Taken again with the room's pictures compressed (9.11, night): 350 MB cannot be met. What can be reached is about 600 to 800 MB, or about 500 with the room drawn at three quarters size and the maps cut hard. For the owner.** **Measured in the app after the cuts (9.11, late night), trial room and one amp: 680 MB over the app without the live room with 4 x 4 blocks, 453 MB with 8 x 8. Not 500 with eight players.** **Decided by the owner on 2026-12-10 (relayed by the coordinator), after seeing L0's pictures and figures: the limit is 600 MB of footprint over the app without the live room, with eight players. The owner's words: "Yes, 600 MB". This replaces the 350 MB above, which stays here only as the record of what was first accepted. Where L0 stands against it (9.11, the afternoon of 2026-12-10): after use, with one guitar rig in the room, the app settles at 388 MB over the app without the live room (one run), and holds about 140 MB more while the camera moves. The 796 MB first reported "after use" was the test's own picture buffers. Eight players are not measured; the estimate is 490 to 560 MB over at rest and over the limit while moving, with a list of what could go in 9.11.**

**What phase 2's memory taught, measured by the other architect run on 2026-12-09** (recorded here because nothing else in the repo holds it; its experiment patch, with the test aids `size <w> <h>` and `room picture <file>`, was left outside the repo at `/private/tmp/claude-501/s/031819990123/scratchpad/stage-memory-experiments.patch` and may not survive a restart):

- At 1440 x 900 on a Retina display the art added about **383 MB** of footprint (644 MB against 261 MB), 384 to 400 MB with the amp plugins loaded. Runs differed by about 100 MB either way.
- **249 MB of that was memory already freed but still counted:** the 6000 x 3600 plate went through three full-size buffers (the file, CoreGraphics' copy of the pixels, our own 82 MB copy). They are freed within 0.2 s, but malloc keeps large freed blocks dirty and they stay in the footprint. Asking malloc to give them back (`malloc_zone_pressure_relief`) freed nothing.
- Decoding the plate straight from ImageIO into the picture it was for saved 125 to 205 MB at rest and about 200 MB at the peak, with a composite identical byte for byte.
- What the art itself held on purpose was 70 to 77 MB.
- **JUCE 9.0.5 keeps a copy of every image it draws** (`CoreGraphicsPixelData::createCGImage` holds a `CFData` copy until the image is next written): 15 MB for each composite on screen.
- **The window costs about 20 MB for each drawable** at 2880 x 1800, up to three of them, and GPU allocations count in the footprint too.

**Rules for the live room that follow:**

1. **Textures go from the file to the GPU with no full-size buffer in between.** Compressed textures are read (or memory-mapped) in blocks and handed to Metal as they are; nothing is decoded to RGBA on the processor. Where a decode cannot be avoided, its buffer is mapped and unmapped by us (`mmap`), never taken from malloc.
2. **No large picture is ever a JUCE `Image`.** The room's frames stay in the engine's layer (B in 9.1). Only small things (a tag, a label) are JUCE images.
3. **Drawables and render targets are counted in the budget**: the engine's three, the window's own, and the multisample and HDR targets, which must be memoryless where Metal allows it. Given up when the Stage is hidden for a minute.
4. **Footprint is measured by region type** (`vmmap --summary`: malloc large, IOSurface, IOAccelerator, mapped files), the live room on against off, the same band, **median of five runs**, at 1440 x 900 and 1920 x 1080, in the whole room, in a player's view, in a pedal's close-up, and after 60 changes of view and of plugin (it must level off). A single run's number is not evidence.

The probe confirms the first rule from the other side: its stand-in scene, a few hundred uncompressed pictures made on the processor and handed to SceneKit, stood at 269 MB before a frame was drawn and 665 MB after (9.11).

**Licences.** The method changes what is shipped: **the models themselves are now inside the app**, not pictures of them.

- CC0 (Poly Haven maps, the Met's carpets) and CC BY 4.0 (the instrument models) both allow a changed model to be passed on inside an app. CC BY needs the credit, which the Credits window already gives, **and a note of what was changed**: `credits.json`'s `changed` field is empty today and must be filled (reduced, re-textured, parts separated).
- The stage-artist checks every source again for this one question, "may the model itself be redistributed", before the full export. Anything that allowed pictures but not the files is replaced.
- The two non-commercial models (2.10) still never ship.
- Filament's Apache-2.0 notice, and those of the libraries inside it, go into Credits.
- The pedals keep their rule: no name, no logo, none of the makers' line art. They now also work like the plugin's pedals; they stay our own models in our own colours with our own labels.
- No GPL code (2.11): Blender stays a build tool.

### 9.7 Picking and the interface

**Picking is arithmetic on the message thread, not a mask and not a GPU read.** Each item has a few simple shapes (boxes, cylinders, capsules). A click or a move of the pointer becomes a ray from the camera, and the nearest shape it meets is the answer. This is a pure function of the scene and the camera, tested by table; it needs no frame to be drawn, so pointing costs nothing until the outline it causes; and the shapes can be made generous, which pixel masks could not: a microphone stand gets a capsule a hand wide. Knobs and switches are picked the same way in the close-up. The outline of what is pointed at or selected is drawn by the engine, one frame per change.

**What revision Q keeps, and what needs revising.** The one rule (Q2), the states (Q3), the band strip (Q6), Stands at, the offers, the words, and Q12's inventory all stand. What changes:

| Revision Q | Change |
|---|---|
| Q2, "what a view is"; fitting by P1's safe frame | A view is a camera with a list of what must be in frame (9.4). No cropping, no margins: the room fills its area |
| Q2, "the board is a picture of what is in the plugin, not a control" | It is a control now, through the close-up. The 20 pt minimum per pedal stays, as a target large enough to click |
| Q4, a single click on the pedalboard opens the plugin window | **A click on a pedal opens its close-up.** The plugin window stays on double-click, Cmd Return, the command menu and Player settings, and should be offered in the close-up itself. In the whole room a click on the board still goes to the player |
| Q4, clicks in a player's view | A new level under it: the pedal close-up, with its own table of clicks (knob, toggle, footswitch, treadle, a neighbour pedal, bare floor) |
| Q5, tag anchors per view from the stage-artist | One 3D point per place; the tag is wherever that point lands in the current view. The build check for the heading's corner becomes a check by projection |
| Q5, the heading | Gains a level: in a close-up it must say whose pedal, and its back control goes to the player's view, not the whole room |
| Q7, "no pedal is ever drawn as on"; the help line saying so | Lamps follow the plugin (9.5). The help line is rewritten |
| Q7, a 150 ms crossfade when gear changes | The new model is swapped in when loaded; whether it dissolves or cuts is the ux-designer's choice (the engine can blend the last frame into the new one) |
| Q8, push then dissolve; the late view and "Loading Yash's place..."; the fallback to a plain crossfade; "nothing is resized during the push" | A real move (9.4). There is no late view. The frame-time rules of 9.4 replace the fallback |
| Q8, player to player out of frame by way of the whole room | Directly (9.4), if the owner agrees |
| Q4 and P6, dragging a player onto a lit place | Unchanged for the user, in the whole room only. The lit places are flat shapes on the floor drawn by the engine; the drop is the ray meeting the floor inside one. The floating tag stays in the overlay |
| Q4, the free-place offer pills | Unchanged; anchored to each place's 3D point |
| Q9, keys | The close-up: Tab through the pedal's controls; Up and Down (and the scroll wheel) turn the focused knob, Shift for fine steps; Space or Return presses a switch; a double-click or Backspace returns a knob to the plugin's default; Left and Right go to the neighbour pedals; Escape goes back one level |
| Q10, VoiceOver | The close-up's controls as sliders and switches, with the label and the plugin's value text: "Drive, 4.5", "Overdrive, on". A change of level is announced as a change of view is |
| Q11, Q12, Q13 | The words for all of the above; Q13's "pedals are never drawn on" is withdrawn |
| Q14, what the stage-artist owes | 9.6's list in place of plates, layers, masks and per-view anchors |

**For the ux-designer to redo** (a revision R of `Design/03-stage.md`, phase L1):

1. The move as it now is: timings, the path between players, what the tags and the heading do while the camera travels (recommended: as Q8 has it, tags out at the click and in at the settle).
2. **The pedal close-up, whole:** framing, the labels and the value read-out, how a knob is dragged (recommended: up and down, as the established DAWs do, with Shift for fine), toggles and read-outs, the treadle, the lamp, the section-off state, the tap-tempo switch that is not a control, the way back, the plugin-window button, help lines.
3. The heading with three levels.
4. The close-up when the plugin is loading or failed (no close-up: what the click does and says).
5. Keys and VoiceOver for the close-up.
6. Undo's menu words ("Undo Drive").
7. The mockup: (c) the move as a storyboard is redrawn; new frames for the close-up, its labels, a lamp on and off, and the failed plugin.
8. Everything over the room re-housed in the overlay (9.1 B), the Add player sheet included: no visible change is intended, and the design should say so.

The beginner-advocate reviews it before anything is built. Things to press on: is a pedal's close-up found without being told; are unlabelled pedals with floating labels read as the real thing or as a puzzle; is three levels of "back" one too many; does a knob turned here feel the same as on the phone.

### 9.8 What carries over and what goes, by file

**Code**

| File | Carries over | Changes or goes |
|---|---|---|
| `Source/Engine.cpp/.h` (places) | All of it, as 8.5: `station`, `seatEveryone`, `seatingHeld`, `setStation`, `canSetStation`, `standAtIfFree`, `wouldStandAt`, undo of a move, the notice, `stageRoom`, the backup, scenes, saved players | The table becomes the riser and seven floor places (8.1, with the owner's eight). **New (plugin-host):** the control calls of 9.5, `followPluginPedals`, gestures in the Stage's undo list |
| `Source/StagePlaces.h/.cpp` | `seat`, `firstFree`, `check`, `move`, the table tests | As 8.5: `makePlan`'s table, `takes`, `accepts`; migration by the orders (revision Q1) |
| `Source/StageArt.h/.cpp` | `layout` (the band on the spots), `Piece`, `itemFor`, `ampItemFor`, `everyItemAsked`, `artFolder`, `footprint`, the refusal of a room that is not the engine's table | **Goes:** `Art` (the decoder, the compositor, the plate kept per size, scaled layers, the picture pool, the cache), `cropFor`, outlines from alphas, floor patches and hit masks as pictures, `Catalogue`'s boxes and layers. What stays moves to `StageScene` |
| `Source/StageRoom.cpp` | Tags, pointing, dragging and its rules, lit places for the sheet and the menu, the tag flash, keys, the VoiceOver elements, the test hooks, `placesInOrder`, `placeDescription` | Positions come from projecting 3D points; `hitAt` becomes the ray pick; `artPaint` goes (the engine draws the room; the overlay draws the rest). New: the view rule, the heading, the close-up |
| `Source/StagePanel.cpp` | The band strip and Player settings, whole | The Add player sheet is housed in the overlay. Stands at's one list (8.5) |
| `Source/Remote.cpp`, `Assets/remote.html` | Everything. The phone is not changed | Nothing |
| New: `Source/StageScene.*`, `StageCamera.*`, `StageControls.*` (pure), `StageLive.h/.mm` (the engine) | | 9.1 |
| `CMakeLists.txt`, `Source/Credits.cpp` | | The engine's libraries and the material build step; the assets folder; the new notices |

**Art**

| File | Carries over | Changes or goes |
|---|---|---|
| `art/build_room.py`, `stage_study.py`, `lookdev.py`, `amps.py`, `pedals.py`, `models.py`, `items.json`, `art/stage/study.json` | All: they are the scene | The study becomes the room file; knobs and lamps become named nodes |
| `art/stage_catalogue.py` | The licence check, pausing while the band's app runs, the machine log, restarts that skip finished work, the **truth** job | **Goes:** the plate, layer, shadow-pair, hit-mask, floor and tags jobs and the index. Replaced by `art/stage_export.py` |
| `art/stage_composite.py`, `art/render_stage.py`'s layer runs | | Go |
| `Assets/stage/catalogue/` (47 MB, 787 files) | Nothing | Goes when the live room can stand in for it; it stays in the tree until then because test copies build with it |
| `Assets/stage/credits.json` | As generated | `changed` filled; the engine's notices |

**Tests**

| Test | Carries over | Changes or goes |
|---|---|---|
| `Tests/stage_places.py`, `strip.py` | As 8.5 | The eight-place table |
| `Tests/stage_tab.py`, `stage_edges.py`, `one_home.py`, `stage_shots.py` | What they check of Player settings, the strip, selection, one home per setting | Screenshots of the room are put together from the engine's frame and the overlay |
| `Tests/stage_photo.py` | Tags inside the room and apart, the strip's order, pointing, the offer, dragging, the refused drop, footprint with and without, levelling off | **Goes:** the crop rule, the layer and composite checks, composite time |
| Section 8's planned `stage_views.py` | Its list of view checks | Becomes `Tests/stage_live.py`: the view rule for every way of selecting, the heading and the ways back, Reduce Motion, a click during a move, frames drawn at rest |
| New (qa-tester) | | `--test-stage-scene` tables (scene from band, camera fit, every graph run clear, picking, projection); `Tests/stage_live_audio.py` (9.3); `Tests/stage_look.py` (9.2); `Tests/stage_pedals.py` (each knob and switch sets its parameter; the phone reads it; a phone's change moves the Stage; lamps with pedal and section; undo and when it is no longer offered; a plugin that failed; a plugin swapped in the close-up) |
| `Tests/stage_live_probe.mm` | The probe of 9.11 | A measurement, not a test of the app |

**Docs and design:** `Design/03-stage.md` gets revision R (9.7); `Design/mockups/stage-views.html` new frames; `docs/glossary.md` gains the close-up's words; `docs/architecture.md` 4.1, `docs/realtime-rules.md` 3.3 and `docs/protocol.md` 7 and 9 carry a note now and are rewritten when each part is built.

### 9.9 Phases and owners

Nothing is installed for the band until the whole redesign is, as before. Every phase runs in `build-drums` test copies with their own data folder, the live room behind `LIVEROOM_STAGE_LIVE=<folder>`, output muted.

| Phase | What | Who | Gate |
|---|---|---|---|
| **L0. The prototype** | The owner approves the one download (9.1). **stage-artist:** the room with its lightmaps and environment, the cream Tone King combo, the Tone King board and a Strat, exported; one slat wall as it will really be; truth pictures of the home view and guitar 1's view with exactly that gear. **architect:** `stage::Live` on Filament in a test copy's Stage, embedded as 9.1 B, one move from the whole room to guitar 1 and back, the tiers, `stats()`. No picking, no tags, no pedals. **qa-tester:** frame time, GPU share, energy, footprint by region and audio counters while six players' plugins run (9.3's method), and the size the libraries add | stage-artist, architect, qa-tester | **The owner looks at it beside the Cycles pictures** and at the list in 9.2. The numbers meet 9.3. Settled here, by measurement: the engine (or the fallback), B or A, whether shadow maps can be kept between frames, the real sizes. If the look is not accepted, the owner chooses between SceneKit, our own renderer, and going back to section 8. **Passed on 2026-12-10:** the owner saw L0's pictures beside the Cycles pictures and said to go ahead (relayed by the coordinator), and set the memory limit at 600 MB (9.6). Three things from this gate are still open and are carried forward: the audio test at the band's interface and buffer (so far only the MacBook's own output), the full tier's slower audio blocks while the camera moves (9.3's rule, below the table in point 4, is the answer and has its own test), and the live room seen on a real screen by a person (the test's pictures are assembled by the app) |
| **L1. Design** (beside L0) | Revision R of `Design/03-stage.md` and the mockup, on 9.4, 9.5 and 9.7 | ux-designer; beginner-advocate reviews; architect checks it against this section | The owner approves |
| **L2. The whole room** | **stage-artist:** `art/stage_export.py`, every item, eight places, picking shapes, views, the camera graph, the checks, the licence review, credits. **ux-designer:** the eight-place table (section 8's V2), `StageScene`, the Stage in the whole-room view on the live room: overlay, tags, picking, outlines, offers, dragging, lit places, the Add player sheet, keys, VoiceOver. **qa-tester:** the scene tables, `stage_live_audio.py`, `stage_look.py`, memory, the reworked Stage tests | stage-artist, ux-designer, qa-tester; architect reviews `StageLive` and the loading | Everything phase 2's Stage did in the whole room works. Budgets met with eight players (memory: 600 MB over the app without the live room, 9.6) |
| **L3. The camera** | Players' views, the moves and the graph, the heading, the ways back, Reduce Motion, the tiers and thermal rules, keys and VoiceOver for views; `Tests/stage_live.py` | ux-designer, qa-tester; architect reviews threads; beginner-advocate tries it | The owner looks. The audio rule holds while stepping through every view |
| **L4. The pedals** | **plugin-host:** the five questions of 9.5 answered on the real plugins, `controls.json`'s parameter side, the engine's control calls, `followPluginPedals`, undo. **stage-artist:** control nodes and lamps, the close-up's texture detail, each pedal's view. **ux-designer:** the close-up. **companion-sync:** the phone and the Stage on one parameter, tested; protocol 7 and 9. **qa-tester:** `Tests/stage_pedals.py`. **beginner-advocate:** the close-up, before and after | plugin-host, stage-artist, ux-designer, companion-sync, qa-tester, beginner-advocate | Every knob and switch of the three plugins sets what it says, from the Stage and from a phone, with the plugin's window open and closed. Late blocks unchanged while knobs are dragged |
| **L5. Finish** | The still that sharpens, if not already in. The compositor, the catalogue and their tests removed. If approved: the bounded look, the amps' knobs. QA at 1240, 1440 and 1920 with 1, 4, 8 and 10 players (two not in the room). The beginner-advocate's final pass | ux-designer, stage-artist, qa-tester, beginner-advocate; architect rewrites 4.1, realtime-rules 3.3 and the protocol notes as built | The owner looks. The decision to install is the whole redesign's |

| Owner | Has |
|---|---|
| architect | This section; `stage::Live` in L0 and its review after; the room file's format 3; the docs; the real-time review of every phase |
| stage-artist | The export, the bakes, the cameras and the graph, the picking shapes, control nodes, truth pictures, licences, credits |
| ux-designer | Revision R and the mockup; `StageScene`, `StageCamera`, `StageRoom`, the overlay, the close-up |
| plugin-host | The parameter table verified; the engine's control calls, following, undo |
| companion-sync | The phone and Stage on one parameter; the protocol's text. No new command is expected |
| qa-tester | The tests named in 9.8, and every measurement by the methods in 9.3 and 9.6 |
| beginner-advocate | Reviews of L1 and L4's design; trying L3; the final pass |
| audio-engine | No code. Reads L0's audio numbers and confirms the rule in 9.3 is the right one |
| mobile-app, studio-features | Nothing |

### 9.10 Open for the owner

**Answered on 2026-12-09 (relayed by the coordinator).** (1) Filament is approved, with its one download, exactly `filament-v1.81.1-mac.tgz` from the google/filament releases, into `third_party/filament/`, out of git, no script or installer from the archive to be run. (2) The camera moves down to the pedal. (3) Our own plain labels beside each knob; the pedals stay unlettered. (4) Set views and smooth moves only in the first version; a bounded look later; never a free camera. (6) About 250 MB more app and a 350 MB memory budget are accepted. Questions 5 and 7 to 12 are taken as accepted as recommended unless the owner says otherwise: player to player directly; the prototype judged by eye beside the Cycles pictures; a click opens the close-up and a double-click or a button the plugin window; Cmd Z undoes a knob turn; the camera moves while a take is recorded, drawn more cheaply; the amps' knobs later; the old compositor goes at L5. **L0 is started.** The list below is kept as asked.

**Answered on 2026-12-10 (relayed by the coordinator).** The owner saw L0's pictures and said to go ahead: **L0's gate is passed** (9.9), with three things open: the audio test on the band's interface, the full tier's slower blocks, and the live room seen on a real screen. (6) is answered again: the memory limit is **600 MB** over the app without the live room, with eight players, in the owner's words "Yes, 600 MB"; the 350 MB of 2026-12-09 is replaced. Also from the owner, the same day: "make sure when we move to the close up view we get the entire rig in the image and the drums should move to behind the kit" (9.4, the view rule).

1. **The engine: Filament, with one download to approve** (`filament-v1.81.1-mac.tgz`, 45.6 MB, Apache-2.0, from the project's GitHub releases), adding an estimated 10 to 20 MB to the app. *Recommended.* With no download: SceneKit, free and on every Mac, but ended by Apple. The prototype is judged before anything else is built either way.
2. **The pedal close-up: the camera goes down to the pedal** (it stays on the board, neighbours in sight, a soft light with the camera), or the pedal lifts up to the camera. *Recommended: the camera goes to the pedal.*
3. **Labels in the close-up:** our own plain words beside each knob ("Drive", "Level"), and the value while turning; the pedals themselves stay unlettered. *Recommended.*
4. **Looking around:** the first version has the fixed views and moves only. Later, a bounded look (a small turn and step, springing back). Never a free camera. *Recommended as written;* say if a bounded look should be in the first version.
5. **From one player to another, the camera goes directly** through the open middle of the room, not back through the whole-room view. *Recommended;* it changes revision Q8.
6. **The cost in size and memory:** about 250 MB more app (today's catalogue is 47 MB) and a budget of 350 MB of memory for the Stage (phase 2 measured about 380 MB, of which most was avoidable waste; a live room's is mostly real). *Recommended: accept, with the measuring in 9.6.* *Accepted at 350 MB on 2026-12-09; measured in L0 as not reachable (9.11); set at 600 MB by the owner on 2026-12-10.*
7. **What will fall short of the Cycles pictures** (9.2's list: reflections of the room and not of the neighbours, one shadow per piece of gear, plainer pictures while the camera moves). *Recommended: accept the list in principle and judge the prototype by eye beside the approved pictures.*
8. **A click on a pedal now opens its close-up; the plugin window moves to double-click and a button in the close-up.** This replaces revision Q's single click on the board (Q17, question 2). *Recommended.*
9. **Undo for a knob turned on the Stage:** Cmd Z takes back the last turn, by the same rule as a move. *Recommended.*
10. **While a take is recorded,** the camera still moves, drawn more cheaply (9.3). *Recommended.* The alternative is cuts only while recording.
11. **The amps' own knobs** in a later phase, by the same means as the pedals. *Recommended: yes, later;* the design allows it at no cost now.
12. **The old method is removed only at L5,** when the live room does everything it did. Until then test copies can show either. *Recommended.*
13. *(added 2026-12-09, from plugin-host's findings)* **The delays' tap-tempo footswitch.** No plugin offers it as a parameter, but each offers the tempo it sets. For now it is a dead part of the pedal's picture. Later the Stage could back it: time the presses and write the tempo, only while the delay's Sync reads `Tap`. *Recommended: later, after the knobs work (L4); it is small, and without it one footswitch on three pedals does nothing.*

### 9.11 The probe, and what was not checked

**What was run.** `Tests/stage_live_probe.mm`: a separate small program using only SceneKit and Metal, which are part of macOS. No JUCE, no audio, no window, no network; the band's app was not running. It draws a **stand-in** room off screen (the study's dimensions, a slat wall of about 130 boxes on each side, eight places of tori, boxes and pedalboards with knobs, a few hundred textures made on the processor, the study's eight track spots) and moves the camera from the whole-room view to guitar 1's view and back, 190 frames a run. Physically based materials, HDR, 4x multisampling, ambient occlusion, 2048-pixel shadow maps with 16 samples. The stage-artist's Blender renders were running on and off on the same GPU; runs that overlapped one are marked.

| Run | GPU per frame, median (95th) | Asked-to-picture, median | CoreGraphics draw of the picture: same colour space / sRGB into Display P3 |
|---|---|---|---|
| 2120 x 1200, 1.17 million triangles, 4 of 8 spots shadowed | **7.6 ms** (8.3) | 9.3 ms | 2.1 / 5.4 ms |
| The same, again | 7.7 ms (8.4) | 9.4 ms | 2.2 / 5.5 ms |
| 2880 x 1500, the same scene | 11.3 ms (20.8) | 13.1 ms | 3.6 / 9.2 ms |
| 2120 x 1200, 0.72 million triangles | 6.6 ms (6.9) | 8.3 ms | 2.2 / 5.5 ms |
| 2120 x 1200, no shadows, no multisampling | 2.4 ms (8.5) | 3.8 ms | 2.2 / 5.5 ms |
| 2120 x 1200, all 8 spots shadowed (Blender started during it) | 14.9 ms (17.4) | 17.5 ms | 2.4 / 6.0 ms |
| 1060 x 600 (a move at half size; Blender started during it) | 3.3 ms (5.2) | 4.9 ms | 0.6 / 1.5 ms |

The first frame took 50 to 500 ms (shaders and textures being made). SceneKit's own processor time was about 1.5 ms a frame. Footprint: 269 MB with the scene built, 530 to 750 MB after the frames, nearly all of it the stand-in's uncompressed textures.

**What it shows.** (1) A scene of this size with four shadowed lights fits a 60 Hz frame twice over at the 1440 x 900 window's room size on this Mac, and does not fit with room to spare at the full screen: moves on large windows need the reduced size of 9.3. (2) Shadows are most of the cost (2.4 against 7.6 ms): which lights cast them, and whether their maps can be kept while nothing moves, matters more than triangle count. (3) Painting each frame as an image costs the message thread 2 to 9 ms, which is why 9.1 prefers a view of the engine's own. (4) Textures made on the processor and uploaded uncompressed cost hundreds of MB: 9.6's first rule.

**What it does not show.** How the approved room looks in any real-time engine. Anything about Filament. Anything about audio: nothing was playing. The cost inside a JUCE window. Power or heat: the runs were a few seconds each.

**Not verified, and marked so above:** Filament's feature list (from its documentation as I remember it; only the single environment light per scene and the release's name and size were read today); its library size in the app; whether it can keep shadow maps between frames, limit its worker threads, and use memoryless targets (from memory of its API, not from use); that a transparent JUCE overlay over a Metal view behaves for focus, keys and VoiceOver; Godot's, Unity's and Unreal's embedding and terms beyond what a short search today returned; every size in 9.6; the parameter names against the real plugins (read from the phone page only); that a parameter set by the host moves in a plugin's open window.

**L0, first part (2026-12-09; the engine on stand-ins, before any room had arrived; the trial room is further down).** `stage::Live` on Filament 1.81.1 is built into the test build behind CMake's `LIVEROOM_STAGE_LIVE` and shows in a test copy started with `LIVEROOM_STAGE_LIVE=<folder>` (commit c2027fc). The stage-artist's export (`build-art/live/`) had not arrived when this was written, so everything below was measured on stand-ins: the export check's one amp and one pedal (60,000 triangles), and a hand-written floor of two triangles with a lightmap (`Tests/stage_live_fixture.py`). **Nothing has been put beside a Cycles picture yet.**

What was seen to work, on those stand-ins: the engine inside the JUCE window; no frame drawn at rest (0 in 10 s, each run); a move at the display's 60 frames a second (306 to 316 frames in 4.8 s of moving); the room's own material, colour times baked light on the second texture coordinates (the floor came out chequered and lit as its lightmap says); the three tiers; Blender's Filmic read from Blender's own tables.

**Memory is the finding, and it is over budget before any room is loaded.** Footprint by `vmmap --summary`, this Mac, drawn at 2880 x 1428, no band, three readings each (they agreed to 0.1 MB):

| Test copy | Footprint |
|---|---|
| without the live room | 96 MB |
| live room, the two-triangle floor | 398 MB |
| live room, one amp and one pedal, no shadow maps | 511 MB |

So the engine, its render targets and the window's layers cost **227 to 302 MB with nothing in the room**, against the 350 MB accepted for the whole live room in 9.6: 302 MB in the pairing above (398 against 96), 227 MB in the same pairing with six amp plugins loaded (720 against 493, later 717). The two differ by 75 MB and the reason is not known; "about 300" was one reading, not a settled figure. One amp with its 2048 maps uncompressed adds over 100 MB more (graphics 165 MB against 71; and 45 MB of freed decode buffers that stay counted, the same effect 9.6 records for the old compositor, here from the engine's own picture loader). Ten 2048 shadow maps would add about 160 MB by arithmetic; not measured cleanly. What was tried and did not help: 4x anti-aliasing off (no change), occlusion off (a few MB), drawing at 0.75 size (about 16 MB). Those three were read after the test had taken pictures, so their own totals are too high by about 90 MB; only the differences between them are meant. Building the room's material at run time accounts for at most 30 MB. **Where the 227 to 302 MB goes has not been found.** Until it is, 9.6's memory budget does not stand, and the size steps in 9.3 are not the lever they were taken to be.

A correction to figures quoted while working: 446, 506 and 639 MB were read after the test's own pictures (each picture's read-back buffer is 16 MB, and freed large blocks stay in the footprint). They are not the engine's cost. `Tests/stage_live.py` now reads memory before any picture and again after.

**Not done, not checked:**

- The real room: see "the trial room drawn" below. A trial has been drawn and looked at beside its Cycles pictures; its baked light is missing, so the look is still unjudged.
- Embedding B: JUCE reports the overlay on the window at the right bounds, but it has not been seen over the Metal view. The window server gave a blank picture (no Screen Recording permission, or the display asleep). B against A is open.
- The audio rule of 9.3: the comparison ran 4 to 6 s, with no players, on the MacBook's own speakers at a 50 ms buffer, while a Blender bake was using the GPU. It showed no late block and says nothing about the rule (600 s, six plugins, the interface at its real buffer).
- One gap of 83 ms between two frames in the first stand-in run; not explained, not seen in six later runs.
- The knob: run with the plugin, not with the picture. In a test copy with Tone King Imperial MKII X on a player, "Overdrive 1 Drive" was found by name, set to 0.2, 0.8 and 0.5 each in one gesture and read back as "20 %", "80 %", "50 %". No board model had arrived, so no knob has been seen to turn, and the angle convention (7 o'clock at 0, clockwise to 5 o'clock at 1; `fromDeg`, `toDeg`, `restDeg` in controls.json) is unchecked.
- The environment's orientation was worked out on paper as mirrored and turned +90 degrees, and that was **wrong** (left and right swapped). Drawn as the background from the home view with the trial export's 512 x 256 picture, the setting that lies as the room does is not mirrored, turned -90: the back wall ahead, its door to the right of the diffuser, as in the Cycles picture. Judged by eye, one view, a small blurred picture; to be looked at again with the full-size one.
- GPU share and power figures were taken while Blender was baking and are not quoted.
- Switching tier raised the footprint further (681 MB after pictures and both tiers, on the amp stand-in); how much of that is the engine's cache of old render targets is not separated out.

**L0, the trial room drawn (2026-12-09, evening).** The stage-artist's delivery to `build-art/live/` had still not arrived. Their trial export in the shared scratch folder had got as far as the room, the Tone King combo, the lights, cameras, placements and controls, with 128-pixel lightmaps and a 512 x 256 environment; the board, the guitar and the microphone stand were not yet written. That trial was drawn from the home view and from guitar 1's view, with the look test (`Tests/stage_live_shot.mm`) and in a muted test copy, and **both pictures were looked at beside the trial's own Cycles pictures** (`check/home_original.png`, `check/guitar1_original.png`). The room read as written: 47 meshes, all with baked light and a second set of coordinates, 51 pictures, 199,248 triangles with the amp, 10 spots, loaded in 2.4 s.

*What matches.* The framing of both views; the amp's place, turn and size (in guitar 1's view it stands 45% across and 64% down and is 13% of the picture's width, in both); where the spots' pools fall on the floor, the riser's rug and the two plain rugs.

*What does not: the picture is far too dark, for two reasons, one of them the engine's.*

1. **The engine's spots were pi times too dim.** 9.11's first part took a Blender spot of P watts as P / (4 pi^2) per steradian. That is what Cycles draws on a matt surface per unit of its colour at one metre, not the intensity; the intensity is P / (4 pi). Corrected in `Source/StageLive.mm`. The default exposure was also -1.5 against the -1.0 the artist's pictures are made at; now -1.0. The export does not carry its exposure or its look; it should (a line in `lights.json`), so the engine never has to guess.
2. **The trial's baked light is missing where it matters.** `lightmap_0.exr` (the floor and the rugs: 147,468 of the room's 178,628 triangles) and `lightmap_1.exr` (the walls) are black, 3.4 KB each, mean 0; `lightmap_2.exr` has mean 0.003 and `lightmap_3.exr` 0.049. So the engine shows only what its ten live spots reach. For the stage-artist.

Measured with `Tests/stage_live_patches.py` (mean of a patch in linear light, after the tone curve, so not strictly in proportion to light), home view:

| Patch | Cycles | Engine as first written | Exposure -1.0 | and the spots corrected (now the default) |
|---|---|---|---|---|
| The riser's rug, under a spot | 0.230 | 0.039 | 0.055 | 0.159 |
| Floor pool, right | 0.113 | 0.006 | 0.009 | 0.026 |
| Floor pool, left | 0.108 | 0.007 | 0.010 | 0.030 |
| Floor, front | 0.141 | 0.008 | 0.012 | 0.045 |
| Back wall | 0.017 | 0.001 | 0.001 | 0.001 |
| Left wall | 0.015 | 0.001 | 0.001 | 0.001 |

The corrected engine is still under Cycles everywhere. Where a spot dominates (the rug) it is at 70%; on the floor at a quarter to a third; on the walls there is nothing. The floor and walls are what the black lightmaps would have lit, so **neither the exposure nor the spots can be settled, and the look cannot be judged, until a bake with light in it arrives.** One gap will remain by design and should be decided before the full bake: the bake leaves the track spots out and the engine has no bounced light, so the spots' own bounce off the floor onto the walls is in neither. Recommended: bake the track spots' *indirect* light into the lightmaps (Cycles bakes indirect without direct), which holds as long as the spots do not move; the engine keeps their direct light and shadows.

*Memory with a real room: the budget fails by five times, and the reason is known.* Footprint before any picture **1,946 MB** (graphics 990 MB; 634 MB of freed picture-decoding buffers still counted; against 96 MB for the test copy without the live room). `room.glb` holds 51 PNG pictures (3 at 4096, 21 at 2048, 24 at 1024, 3 at 256), which the engine holds as 8-bit RGBA with mip levels: 873 MB by arithmetic, and the amp's three 2048 maps 67 MB, which is the 990 measured. 9.6 named supercompressed textures as the way to meet the *download* budget; they are in fact the only way to meet the *memory* budget: the same pictures in ASTC 6x6 (Apple silicon) are about 100 MB, in BC7 (Intel Macs, which deployment target 12 still covers) about 220 MB, and neither is decoded at load, which removes the 634 MB as well. **This moves to the front of L1: the export writes KTX2, the engine reads it, and the memory test is run again before any more of the room is built.** With that and the unexplained 227 to 302 MB of the empty engine, 350 MB is not reachable for a room of this trial's texture sizes; the sizes (three 4096 maps, 21 at 2048) or the budget have to give, and that is a question for the owner once the compressed figure is measured, not before.

*Frames, with the trial room in a test copy, drawn at 2880 x 1428.* The Mac reported itself warm throughout (thermal level 1; a Blender bake was running), so the view chose tier 1 for the whole run and **tier 0 has not been measured on a real room.** At tier 1: no frame in 10 s and in 20 s at rest; the move drew 314 frames in 4.8 s, between frames median 16.67 ms, worst 18.66 ms, none over 25 ms; GPU time per frame median 6.35 ms, 95th percentile 9.37 ms, and one frame of 139.65 ms (not explained; the first frame to use the room's pictures is the guess). Tier 2: GPU median 3.85 ms.

*Audio.* No players, 20 s at rest and 20 s moving: no late block and no device xrun in either; mean block 59 against 61 microseconds; **slowest block 1,184 microseconds moving against 418 at rest, which fails the test's 20% check.** In the two six-plugin runs on the two-triangle floor (60 s each way) it went the other way (7,073 against 10,386, and 7,772 against 10,157 microseconds; no late block, no xrun). One slowest block out of a short run is a noisy figure and the machine was baking, but this was the first run with a real scene on the GPU and it is not waved away: 9.3's test has to be run at length, in alternating halves, with the band on the interface, before L1 is called safe.

*Two frames drawn at rest in each six-plugin run.* The second run printed the state: the rest half began at tier 2 with the late-audio hold still counting down (late blocks while the six plugins loaded) and ended at tier 1. Leaving the hold is a change and is drawn. That is the likely whole of it, not shown beyond doubt. The test now waits for the hold to end before it measures; the check itself treated a counter set back to zero as a late block (`!=` for `>`), fixed in `StageLiveView.cpp`.

*A third six-plugin run, with the test waiting out the hold: the first late block while moving.* At rest 60 s: no frame drawn, no late block, slowest block 5,909 microseconds, no xrun, tier 1 throughout. Moving 60 s: **1 late block, 1 device xrun, slowest block 13,773 microseconds**, after which the view went to tier 2 as designed. Three of the test's audio checks failed. The stage-artist's Blender bake was running on the same GPU and CPU during the run, the output was the MacBook's speakers at a 50 ms buffer and the floor was the two-triangle fixture, so this is not yet evidence that drawing costs the audio a block, and it is not evidence that it does not. It is to be repeated with no Blender process running, in alternating halves. (The run's 10-second rest check also drew 2 frames: that check sits before the wait for the hold and has the same cause as above.)

**L0, the texture memory and the empty engine (2026-12-09, night).** Everything in this part was measured with the look test (`Tests/stage_live_shot.mm`: the engine's own code, no app, no audio), which now prints its footprint, its peak and Metal's own count of what the process holds on the GPU. It was not measured in a test copy, because another session's test copy was running the whole time and two may not run at once; the app's 1,946 MB has therefore **not** been taken again. All figures are at 2880 x 1428 (the Stage of a 1440 x 900 window on a Retina screen), read after a short move and two seconds at rest, so that buffers used only while loading have gone. Footprints from one run to the next differ by up to about 140 MB with the same GPU figure (freed blocks that stay counted); the GPU figures repeat.

*The compression step.* `Tests/stage_live_compress.m` writes, for each picture inside a model, `compressed/<model>.image<n>.ktx`: ASTC 4 x 4 (8 bits a pixel) with every smaller size, in a KTX 1 file. The engine reads these for the room's pictures (`compressedTexture` in `StageLive.mm`) and sends each size to the GPU as it is, from the mapped file; where there is no such file it decodes the PNG as before. The encoder is macOS's own (ImageIO, which also writes KTX 2), not `basisu` from the Filament release: no program from that archive's `bin/` has been run, because the owner's word covers the download and "no scripts or installers", and whether it covers running the archive's programs is the owner's to say, not an agent's. It also happens to be the better format here: Basis in KTX 2 reaches the GPU as ASTC 4 x 4 and nothing smaller, while ASTC written directly can be 6 x 6 or 8 x 8 where a map can take it. One thing found by looking: macOS's encoder writes the bottom row first, and the first compressed room had a black mirror for a floor; the step now turns each picture over, and the two views then agree with the PNG room to within 0.3 in 255 on ten patches (one of them looked at).

| The trial room (51 pictures) and its amp, tier 0 | Footprint | Highest | On the GPU | Loaded in |
|---|---|---|---|---|
| Pictures from PNG, as before | 2,442 MB | 3,182 MB | 1,374 MB | 2.2 s |
| The room's pictures compressed | 1,232 to 1,375 MB | 1,695 MB | 742 MB | 1.4 s |
| and tier 1 | 1,111 MB | 1,422 MB | 501 MB | |

The room's pictures themselves went from 873 MB to 218 MB, as the arithmetic said. On disk they went the other way, from 59 MB of PNG to 218 MB: the download budget needs the files packed again (LZFSE or zstd; these maps are mostly flat), which is not done.

*What is left, by taking things out one at a time (GPU figures, tier 0):*

| | On the GPU |
|---|---|
| The engine with a two-triangle floor | 125 MB |
| The room, compressed, no shadow maps | 362 MB (so the room is about 237) |
| Ten shadow maps of 2048 | 81 MB more (1024: 20) |
| **The one amp** | **299 MB more** with 4x anti-aliasing on, 123 without. Its three 2048 maps should be 64 MB decoded and 16 compressed. It is loaded by the engine's own glTF reader, not by ours; the likely cause is one copy of a picture for each of its 13 materials. Not established. |
| 4x anti-aliasing with the room and amp on screen | 176 MB (742 against 566). On the near-empty floor it cost nothing, which is why the first part of 9.11 said it made no difference: the GPU only backs the samples a scene covers. |

*The empty engine: where the 227 to 302 MB goes.* With the two-triangle floor the look test's footprint is 164 MB drawn at 64 x 64 (9 MB on the GPU), 202 MB at 1440 x 714, and 298 to 325 MB at 2880 x 1428 (125 MB on the GPU); tier 1 266 MB, tier 2 241 MB. So it is two things:

- **About 135 to 160 MB grows with the size drawn.** Render targets and the buffers behind them, at a Retina window. This is real and is the price of drawing at 2x.
- **About 155 to 165 MB is there at any size.** Ordinary memory about 70 MB (of which the run-time material builder is at most 30, and goes when the material is built ahead of time), and 85 to 95 MB that macOS counts as graphics but Metal does not count as this process's textures or buffers. That last part is **not identified**; compiled shaders and pipelines are the guess.

*The budget.* **350 MB cannot be met, and this goes back to the owner.** Adding up what is measured with what L1 can do by known means, for eight players at a Retina 1440 x 900 window: the engine 165, its render targets without 4x anti-aliasing about 150, the room's pictures 110 to 218 (the lower if the maps that are never seen close are halved or go to 8 x 8), the lightmaps 16 to 64 (the real ones are 2048 to 4096, not the trial's 128, and need a compressed float format of their own), shadow maps 20 to 81, shapes 20, eight players' gear compressed about 110 (9.6's estimate; not measured): **about 600 to 800 MB over the app without the live room, and about 500 if the room is drawn at three quarters size and the maps are cut hard.** The freed blocks left from reading an 80 MB model file whole (three copies during loading) are on top of that today and go when the model no longer carries its pictures. None of this is measured in the app yet.

*What follows for L1, in order.* (1) The export writes the room as shapes only, with every picture a compressed file beside it; the engine maps the files. (2) The gear's pictures go the same way, through our loader or a provider of ours in the engine's reader, one copy of each. (3) No 4x anti-aliasing on a Retina screen; FXAA alone there, 4x only at 1x. (4) Shadow maps of 2048 only for the spots over the viewed player. (5) The room's material built ahead of time (needs the owner's word on running `matc` from the archive, or the material's source compiled by our own build of that tool). (6) The memory test again, in the app.

*The audio test, prepared and not run.* `Tests/stage_live.py --band --seconds 60 --rounds 5` alternates the at-rest and moving halves, adds up late blocks and xruns over the rounds, compares the middle slowest block of the moving halves with the middle one at rest, and fails if a Blender process was running at any point. It has not been run: another session's test copy was up, and a Blender process started during this part.

**L0, the memory cuts made and measured (2026-12-09, late night).** On the trial room and its one amp, at 2880 x 1428, ten spots with shadows. "Engine alone" is the look test (GPU by Metal's count, steady state); "in the app" is a muted test copy's footprint before any picture (`Tests/stage_live.py --seconds 0`).

| Step | Engine alone | What it costs in looks |
|---|---|---|
| Start: every picture a PNG | footprint 2,442 MB, GPU 1,374 MB | |
| The room's 51 pictures as ASTC 4 x 4 | GPU 742 MB | Nothing seen; within 0.3 in 255 on ten patches |
| **The amp's cost found:** two glTF extensions, not its pictures | GPU 510 MB (232 less) | See below |
| The amp's three pictures compressed, through a supplier of ours | GPU 461 MB | Nothing seen close up; within 0.4 in 255 |
| Shadow maps 1024 for all ten | GPU 400 MB | The amp's shadow from guitar 1's view looks the same as at 2048 |
| The room's file without its pictures (80 MB to 20) | footprint 907 to 655 MB | None (the same picture to 0.1 in 255) |
| ASTC 8 x 8 for every picture, in place of 4 x 4 | GPU 232 MB, footprint 742 before the file step | Close up, the amp's grille cloth and covering lose their fine grain and go slightly blotchy; outlines, panel and knobs unchanged; means within 1.2 in 255. Not looked at on the floor close up |

**In the app: 1,946 MB at the start; 788 MB with every cut and 4 x 4 blocks; 561 MB with 8 x 8 blocks. The same copy without the live room is 108 MB, so the live room costs 680 MB, or 453 MB with 8 x 8, with one amp and no other gear.** 500 MB with eight players is therefore not reached: the room alone is at 453 with the coarsest pictures. Of the 788: graphics 356, freed blocks still counted 115, the window's surfaces 88 (20 without the live room), ordinary memory about 130.

*Why the amp cost 299 MB.* Not one copy of a picture per material: the model has three pictures, three textures, and nine materials of which one is textured. Two small materials (the pilot jewel and the leather handle) carry `KHR_materials_ior` and `KHR_materials_specular`. With either present the engine's glTF reader picks its refracting material, the engine then draws the screen in two passes and keeps a copy of it, and 4x anti-aliasing's samples can no longer live only inside the GPU's pass. Taking the two extensions off those two materials (a copy of the file, nothing else changed) took GPU memory from 742 to 510 MB, and 4x anti-aliasing then cost nothing (510 with it, 509 without). The engine now leaves out ior, specular, transmission and volume on gear when it loads a model and says which materials had them; the export should not write them. *In looks:* in guitar 1's view the amp's body read 13 to 18% darker in linear light afterwards (0.039 to 0.032, 0.058 to 0.051), though the body's own material has neither extension; the picture decoding was checked and is not the cause (a round trip of the base colour map returns its numbers). Which of the engine's two ways of drawing is nearer to Cycles is not known until there is a lit room to compare.

*4x anti-aliasing.* On Apple GPUs it costs no memory once nothing forces a second pass, so there is no memory reason to drop it and it stays at tier 0 (tier 1 already goes without). Beside FXAA alone, close on the amp at 1200 x 720: with FXAA alone the handle and the cabinet's long top edge are slightly rougher; everything else the same. **Thin things proper (strings, cables, stands) could not be looked at: the trial has no guitar, stand or cable.** Temporal anti-aliasing was not tried: the view draws nothing at rest, and a method that needs several frames to settle works against that.

*Shadow maps.* "2048 only for the viewed player" gains nothing with this engine: two at 2048 with eight at 1024 cost what ten at 2048 cost (GPU 444 against 445 MB), because every map is kept at the largest one's size. Ten at 1024 are 49 MB less, and are now the default. The code that picks the nearest spots stays (`sharpenShadowsFor`) and does nothing unless `live.json` asks.

*The 85 to 95 MB that macOS counts as graphics and Metal does not.* Not identified. With the two-triangle floor drawn at 64 x 64 the engine alone is 159 MB with 6 MB on the GPU, and 157 MB at tier 2, which uses far fewer of the engine's own shaders: so it is not a cost per shader in use. With the trial room the same gap is about 66 MB. Left there, as asked.

*Frames, and a new failure.* Both app runs above drew the move too slowly: 248 and 221 frames in 4.8 s where 288 are due, gaps of 50 ms, GPU time per frame median 7.6 and 26.8 ms (tier 1; before the cuts, also at tier 1, it was 6.35 ms and 314 frames). A Blender process using the GPU ran through both. Nothing in the cuts should cost GPU time, and each of them removes work, but that is reasoning, not a measurement: **the frame checks failed and have to be run again with no Blender process.** The long audio test has still not been run for the same reason: there was no gap.

*New steps, all in `Tests/`, all L0 stand-ins for what the export should write:* `stage_live_compress` (now also `--block8 <words>` for 8 x 8; macOS's encoder has 4 x 4 and 8 x 8 only, and a BC encoder that Intel Macs would need), `stage_live_shapes.py` (a model without its pictures), `stage_live_patches.py --sheet` (the same part of several pictures side by side).

**L0 on the delivered room (2026-12-09 to 10, night).** `build-art/live/` as the stage-artist delivered it (commit 36fb0de): room, combo, board, guitar on its stand, microphone stand, leads; every picture once in `maps/`, named by the models. No Blender process ran during anything in this part. The compression step has `--maps` for this layout (32 pictures, 196 MB as RGBA, 49 MB as ASTC 4 x 4), the engine finds `compressed/<picture>.ktx` for the room and, through its own supplier, for the gear, and takes exposure and the lightmaps' scale from `lights.json`. All 36 moving parts of `controls.json` were found in the board by name.

*Audio, the long test (six amp plugins, muted, 60 s halves alternating; the MacBook's own output, not the interface).*

| Tier while moving | Rounds | Late blocks | Device xruns | Slowest block at rest | Slowest block moving | Mean block, rest and moving |
|---|---|---|---|---|---|---|
| 1 (what the view chose itself: the Mac reports itself warm with six plugins running) | 5 | 0 and 0 | 0 and 0 | 6,437 to 6,507 us | 6,359 to 6,525 us | 5,803 and 5,821 us |
| 0, held by the test | 3 | 0 and 0 | 0 and 0 | 6,656 to 6,751 us | **6,963, 8,340 and 10,422 us** | 5,981 and 6,006 us |

At tier 1 moving cannot be told from rest, and every check passed. **At the full tier no block was late and nothing was dropped, but the slowest block was higher while moving in all three pairs, by 3, 25 and 56%, and the test's two "within 20%" checks failed.** Not a late block, so not the failure 9.3 names; but a block that takes half as long again now and then is exactly what becomes a dropout at the interface's small buffer, which this run did not have. The cause was not looked for further than this: it comes with the full tier's work (4x anti-aliasing, occlusion, bloom, soft shadows, full size) and goes at tier 1. **Rule proposed for 9.3, not yet built: while any player's sound is running, a move is drawn at tier 1 and the full tier is used only for the still picture a move ends on.** The cost is that occlusion, bloom and the soft edge of shadows arrive a moment after the camera stops. Still to do before L1 is called safe: the same test on the interface at the band's buffer.

*Frames, 2880 x 1428, no players.* At rest: none drawn, in every run. Moving at the full tier: 308 frames in 4.8 s of moves; GPU per frame median 6.9 to 8.3 ms, 95th percentile 13 to 15 ms, worst 21 to 28 ms; **one frame late in each of five runs (a gap of 31.4 to 31.7 ms, always in the first move after loading), which fails the 25 ms check.** Tier 1: GPU median 5.2 to 5.8 ms, worst gap 18.6 ms, none late. Tier 2: 3.6 to 4.2 ms. The slow frames reported two parts ago (248 and 221 of 288) did not come back without Blender: tier 1 drew every frame.

*Memory in the app, delivered room, ASTC 4 x 4:* **697 to 702 MB, which is 590 MB over the same copy without the live room (108 MB).** Graphics 219 MB, blocks freed after loading and still counted 155 MB (the four lightmaps and the surroundings decoded from EXR, and the PNG files the glTF reader still reads before our supplier hands it the compressed copy), the window's surfaces 63, ordinary memory about 120. 8 x 8 blocks were not run here: all 32 pictures are 49 MB at 4 x 4, so they could save 37 MB at most, and only six of them are marked never seen close. **Eight players, estimate:** measured is one player's gear (590 MB over). Seven more players' gear at 10 to 25 MB each is a guess from this player's files, not a measurement: 660 to 770 MB. If L1 removes the 155 MB of freed loading buffers (lightmaps stored ready for the GPU, pictures never read as PNG), 500 to 620 MB. **500 MB is not reached as measured.** `KHR_materials_clearcoat` on the combo and board was not measured apart.

*The look, beside Cycles (same size, same framing; all six pictures looked at).* Exposure is the export's -1.0, untrimmed. Home view, mean of a patch in linear light, Cycles then engine: back wall 0.018 and 0.016; left wall 0.015 and 0.014; right wall high 0.014 and 0.013; floor pools 0.113 and 0.104, 0.110 and 0.097; floor in front 0.141 and 0.111; the rug under its spot 0.233 and 0.166. Where the engine's picture is worse:

- **Gear away from a spot is too dark and too flat.** The amp in guitar 1's view is tan where Cycles has it cream; in the pedal view the left pedal reads 0.033 against 0.111 and the right 0.057 against 0.109. The wall lamps and ceiling lamps light the gear in Cycles; in the engine they reach it only through one picture of the surroundings taken from the middle of the room. Fix for L1: a small probe of the surroundings for each of the eight places.
- **The pedal close-up is soft.** In focus, but less crisp than Cycles all over, and the brushed metal has less life. (As first drawn it was a blur: the engine was at f/1. Fixed.)
- **Shadows are harder and darker** than Cycles' (the microphone stand's and the guitar stand's on the floor).
- **The rug on the riser and the floor in front are 20 to 30% under**, the pools' edges less soft.
- **The ceiling's recessed lamps do not glow** (dark rings where Cycles has white discs), and the control-room window has no reflection.
- Not the engine's: the two overhead microphone stands at the riser are in the Cycles picture and not in the export.

The jagged shadow under the amp's top edge seen on the trial amp was looked for on the delivered amp from 0.6 m with 1024 maps, 2048 maps, a larger bias and plain filtering: it is not there in any of the four. Nothing was changed for it.

*The move.* Home to guitar 1 and down to the Overdrive 1 pedal, six frames looked at. Three faults found in the frames and fixed: half way down the whole picture was a blur (the two focus distances were blended; the focus now stays on the pedal all the way and the aperture opens as the camera arrives); the camera looked at the floor beside the microphone stand, then, at a second try, at the drum riser (the two directions were blended; now the point looked at moves from one view's to the other's, and the heading leans to the end view's only once the camera looks steeply down); the gear went dark for the first frames (the engine holds its shutter to 60 s; the exposure is now kept by the sensitivity). The frames as they are now: guitar and amp in view and lit all the way down, the pedals upright and sharp at the end.

*The knob.* "Overdrive 1 Drive" on Tone King Imperial MKII X, set from the Stage in one gesture and pictured at the pedal: the plugin read back "20 %", "50 %", "80 %", and the pedal's top left knob points to about 9 o'clock, 12 o'clock and 3 o'clock; the other three knobs do not move. Lamps are still not lit and the Tap lamp is left dark.

*Not done.* The interface at the band's buffer. The full tier's slow blocks explained. The one late frame after loading explained. The live room over the Metal view seen on a screen. Lamps. Clearcoat's cost. Probes for the gear's light.

**After the gate (2026-12-10, morning).** The owner saw L0's pictures and said to go ahead; the memory limit is 600 MB (9.6), the view rule is 9.4's. What was built and looked at since, and what failed:

*The spots' edges were wrong, and that was most of "gear away from a spot is too dark".* Blender's blend is a band of the cosine inside the edge, not a fraction of the angle. A 30 degree spot with blend 0.5 is at full strength out to 10.6 degrees; the engine had it falling from 7.5. Corrected (`light()` in `StageLive.mm`). Beside Cycles at the home view, linear means of twelve patches: the pools' middles 0.0976 and 0.0945 against 0.0988 and 0.0998 (before: 0.0826 and 0.0871), the front floor 0.1615 against 0.1626 (0.147), the pools' edges 5 to 18% over. At guitar 1's view: the amp's top 0.050 against 0.038 (before 0.036), its grille 0.027 against 0.035 (0.022), the guitar's body 0.063 against 0.053 (0.035), its pickguard 0.146 against 0.122 (0.103). So the gear is now within about a third of Cycles either way, where it was up to 40% under. **A probe for each place was not built**: the engine takes one picture of the surroundings for the whole scene, changing it by view would make the gear's light jump, and with the edges right the need is much smaller. It stays open, to be judged on the full room.

*The loading buffers.* The engine's model reader read every `maps/*.png` whole before asking who decodes it, and the lightmaps and surroundings were decoded from .exr on the heap. Now the reader is given the model with each such picture's entry replaced by twelve bytes that say its number, so it opens no file; and `Tests/stage_live_compress.m --lights` writes each .exr once as the GPU keeps it (11, 11, 10 bit floats, every size, `compressed/<name>.ktx`, 84 MB on disk for the five), which the engine maps and sends as it is. In the app, before any picture, delivered room and one player's gear: **545 MB in one run (539, 545, 593) and 593 MB in a second (593, 593, 593), against 697 to 702 before: 437 to 485 MB over the app without the live room, where it was 590.** Freed-but-counted blocks 52 to 53 MB (was 155); graphics 163 MB in the first run and 208 in the second (was 219): the 45 MB between the runs is not explained. **After use it is more:** at the end of the same test, after pictures at three tiers and the moves, the app held 796 MB, of which 90 MB are the test's own freed picture buffers. The engine keeps each tier's render targets once it has drawn at that tier, so the figure "before any picture" is the floor and not what a session settles at; what it settles at without the test's pictures is not measured.

*The ceiling's lamps.* They were dark because the room's glowing materials were given a picture reference meant for the lightmapped ones, which multiplied their glow by a picture that is never loaded. Left as modelled now: the six downlights, the track heads' lenses and the sconces glow (looked at in the home view).

*The close-up.* See 9.5: depth of field was the whole of the softness (side by side, with and without); a near-white soft box comes up with the move down. On the old pedals: every pointer readable, silver reads as silver (R 181 G 178 B 174 on the middle plate, R 225 G 224 B 223 on its neighbours, which is too bright and is left for the new board), teal as teal.

*The move and the lens.* `Source/StageLivePath.h` and its table (`Tests/stage_live_path.py`, 80 checks, all pass). Looked at, engine alone at 1440 x 900: six pictures from guitar 1 down to the pedal (the board is in the picture from the second on and whole to the end; the picture turns through 158 degrees on the way, because the export's pedal camera stands on the player's side of the board); eight from the whole room to behind the riser with a box standing in for the kit (round its right side, the riser in the middle of the picture all the way, no floor, no wall); guitar 1's view with its rig kept whole in a tall window (lens 15.8 mm) and with a third of the window covered (the rig moved into the clear part). **Found by the table, and not hidden:** from a pedal straight to behind the kit there is no way round in one turn; the engine cuts, and the Stage is to go by way of the player's view. **Found by the fit:** the export's present guitar 1 camera cannot hold its own board at any lens down to 14 mm (it would take 12.8): it is aimed past the rig. The stage-artist's new cameras are to hold the rig at 16 : 10 by themselves.

*The tier rule.* 9.3. Built and looked at frame by frame; its audio proof is void (Blender was running) and owed.

*The late first frame.* A warm-up was built (the room drawn once round, black, at both tiers before the first frame: 12 frames, 110 to 275 ms) and is **switched off**: it leaves 150 to 180 MB behind (723 MB against 545 in the app), mostly render targets and shadow maps the engine then keeps, and whether it removes the late frame could not be measured beside Blender. A trim that counts off empty frames so the engine drops unused targets gave back 112 MB of GPU memory in the engine alone (381 to 269 MB by Metal's count) and little in the app (692 against 723), and its empty frames have not been seen on a real screen: also off. Both are one switch each (`LIVEROOM_STAGE_LIVE_WARM=1`, `LIVEROOM_STAGE_LIVE_TRIM=1`). With the tier rule the first move is drawn at tier 1, where no late frame was ever measured; so this may need nothing more. To be settled in a quiet window.

*Owed, in a quiet window:* the six-plugin audio test with the tier rule (at the view's own tier and with the full tier held), the first move's frame times with and without the warm-up, memory in the app again. *Owed otherwise:* the three things left open at the gate (9.9).

**Memory after use, the late gaps, and the audio test that did not pass (2026-12-10, afternoon).** Work on the engine stopped here: the owner is weighing a still room with each rig as its own screen (9.10), and nothing further is to be built on the engine until that is decided. What is known at the stop:

*What a session settles at.* `Tests/stage_live.py --session <seconds>` (the app: load, ten moves through every view and tier, the rest, no picture taken) and `Tests/stage_live_memory.py` (the same with the engine alone, with the footprint by kind). In the app, 2880 x 1428, one guitar rig and a microphone in the room, nobody in the band: **496 MB after ten moves and 60 s at rest, which is 388 MB over the app without the live room** (one run; with the cuts below and the new boards' export). Before the cuts, on the morning's export: 535 MB after 120 s, 427 over. **The 796 MB reported in the morning was the test's own:** its pictures at three tiers are read back into buffers the allocator then keeps counted. While the camera moves the app holds more: 632 to 641 MB a second after the fourth move (about 140 MB over the settled figure), most of it gone a second after the frames stop and the rest within the minute. Not measured: eight players, a recording, the plugins' own windows.

*Where the difference between two runs came from (the morning's 545 against 593, and the "45 MB of graphics").* The engine keeps the buffers each picture went to the GPU through until ten more frames have been drawn (110 MB by Metal's own count, watched frame by frame with the engine alone: 378 MB until the twelfth frame, 268 after), and a second lot of about 110 MB goes by the clock about 1.3 s after loading. A reading taken "before any picture" caught these at different moments. At rest no frame is drawn, so the first lot stayed until the first move.

*The cuts, each measured alone with the engine alone.* Kept: (1) ten more frames of the first still are drawn after loading: 110 MB less from then until the first move, nothing after it. (2) No reader for KTX2 pictures is made (no export has one): 13.5 MB of tables less, by `heap`. (3) The surroundings' cube is let go once the two filtered from it exist: 2 MB by Metal's count. (4) The tone curve's tables are freed once the engine has its own: 3 MB by `heap`. Tried and left out: the engine's table of handles at 3 MB (nothing in the footprint: its 8 MB are never touched); asking the allocator for the freed blocks (`malloc_zone_pressure_relief` gave back nothing; 40 to 53 MB of freed blocks stay counted in the app); renewing the engine's renderer at rest, with and without its view, to drop the last frame's render targets (16 and 38 MB by Metal's count, nothing in the footprint that could be told from the 25 MB the footprint moves by itself between runs, and it would make the next move's first frame build its targets again); two window pictures in turn in place of three (16 MB, measured in the app: 481 against 496 MB; off, behind `LIVEROOM_STAGE_LIVE_DRAWABLES=2`, because the frame test did not show it free: one gap in eight runs with two, none in eight with three). The moving tier and the still's tier cannot share targets (they differ in size), and need not: the engine drops a tier's targets a frame or two after it stops using them. `CONFIG_READABLE` can be switched off (`LIVEROOM_STAGE_LIVE_SHOTS=0`); what it costs was not measured.

*What the settled figure is made of (engine alone, 390 to 415 MB).* Pictures as stored 127 MB (the lightmaps 69, the surroundings 11, the room's 27, one guitar rig's 20). About 100 MB that depend on the picture's size: the same session at a quarter of the pixels settles at 299 MB and at a sixteenth at 287, and the cause was not found (it is not the renderer's kept targets: see above). Freed blocks still counted, 42 to 56 MB; starting the test with the allocator's large-block cache off (`MallocLargeCache=0`) settled 50 MB lower, which is an app-wide switch and was not tried in the app. Live heap 66 MB before the cuts.

*Eight players: not measured, and the estimate is rough.* Measured parts: 388 MB over with one guitar rig; a guitar rig's pictures 20 MB and its models 11 MB on disk; a board 5 to 6 MB; the rebuilt amps' pictures 9.3 MB for all of them together and 6,000 to 27,000 triangles each (the stage-artist's figures). Not measured: the kit, keys, and what each costs once on the GPU. With gear shared where two players have the same, seven more players come to something like 100 to 170 MB: **490 to 560 MB over at rest, and about 140 MB more while the camera moves, which is over the limit.** What could go, least missed first: the window's third picture (16 MB); the other players' gear pictures at half size (the viewed player's at full; 40 to 60 MB); the allocator's large-block cache (about 50 MB, app-wide, the audio engine's owner to agree); the lightmaps at half size (52 MB, softer baked shadows); the room drawn at three quarters size on a Retina screen (not measured; at half size 40 to 50 MB).

*The gaps.* The line that read "0 over 25 ms" beside a 30.4 ms gap counted two different things under one name. The first is frames the render thread took over 25 ms to hand to the engine: there has never been one (worst 1.0 ms). The second is the time from one frame of a move to the next. The engine now says what came before each gap over 25 ms (`LiveStats::gaps`), and every one seen had the same cause: **the engine itself skipped a frame because its GPU work was behind** (one tick of 16.7 ms lost, so 30 to 34 ms between frames), never a late wake of the thread. When: in the first real move after loading, once in three runs, with the warm-up and without it (GPU frames of up to 15 to 19 ms there, against 4 to 5 ms later: the warm-up does not cure it and stays off); in ten further runs of four moves each, none in 2,160 frames; and **at the third frame of every move when the full tier is held for the stills**, which is the change from the still's tier to the move's.

*The audio test.* Six players with their plugins, muted, 3 rounds of 60 s at rest and 60 s moving. (a) 11:10, Blender stopped, the view's own tier (the Mac was warm, so tier 1 throughout and no full-tier still): **0 late blocks at rest and moving; slowest block 6,515 us at rest, 6,583 us moving.** (b) 15:11, the state committed, the same: 5 late blocks moving, 0 at rest; but one at-rest half had its slowest block at 10,160 us with the GPU 12% busy and no frame drawn by the room, so something else on the Mac was at work, and the third pair was clean (6,435 and 6,611 us). (c) 15:20, the full tier held (`--tier 0`: moves at tier 1, each still at the full tier with its extras fading in): **21 late blocks moving (3, 3 and 15), none at rest; slowest block 21,067, 13,082 and 42,709 us moving against 6,538, 10,193 and 6,572 at rest.** The Mac was not idle for (b) and (c) (a browser and system services were busy), so (c) is not a clean measurement; but moving was far worse than rest in all three pairs. **So the tier rule of 9.3 is not shown to protect the audio, and (c) says it does not: the long audio proof was not obtained.** Not found: whether it is the full tier's frames or the change of tier twice in each move (the targets of each tier are made again each time). Had the work gone on, the next step was to hold the still at the move's tier and only raise anti-aliasing, which changes no target's size.

*The new pedals (the export of 11:07), first look only.* `Tests/stage_live_boards.py` puts all four boards in the room and takes each pedal's close-up from boards.json. Looked at, engine alone, 1440 x 900: Tone King's Overdrive 1, Nolly's Overdrive-1, Darkglass's preamp (B7K board). All load; every printed word is the right way round and sharp (the words are geometry, not pictures, so no picture's compression or filtering touches them); no picture is missing. The lamp was 25 W, white, at the camera (no offset): no glare in the middle of a plate, neighbours as bright as the chosen pedal and not brighter. The Tone King plates read as pale cream rather than as metal. **The lamp is not settled**, and nothing was looked at in the app.

*Not done, of what was asked:* the way by the player's view in place of a cut and the count of cuts (3 of the session's 10 moves were cuts); one lens rule; the end camera at a move's start and `onSettled`; the safe area in points; outlines and floor patches; fading named pieces; alpha kept in compressed pictures for the amps' cloth; `setScene`. None was started.

*Still not done.* The move down to a pedal and a knob seen turning with its parameter (no board model yet). Tier 0 on a real room. Embedding B on screen (the "window" pictures the test writes are put together by the app from its own painting and the engine's frame; they show the layout, not the screen). Lamps are not lit. The engine reads `controls.json`'s 36 moving parts and finds none of them in the trial, because the board is not there; that the names match the board's nodes is unchecked.

---

## 10. The still room (2026-12-10, evening): one picture as the home screen, and the real plugin window

Plan only. Nothing in this section was built, rendered or run; every figure is marked measured (and where) or estimated. Written by the architect after the owner decided on 2026-12-10:

- **The live 3D room, the camera moves and the drawn rig screens stop.** Section 9 is superseded, and with it section 8's views, moves and place-view cameras (8.2 to 8.4).
- **The room is a still picture, the home screen.** One fixed camera, eight places, each player's real gear in their place, free places empty.
- **Clicking a player shows their real plugin window inside the Stage** (plugin-host's trial, 216844a; its plan for the real embedding comes separately and is reviewed against this section).

Still standing: section 8.1's place model with the owner's eight places (`stage::eightPlaces()`, `Design/03-stage.md` R1), sections 1.4 to 1.8 (who stands where, "not in the room", the migration), and the 2D method of sections 2.4, 2.5, 2.7 and 3.1 to 3.4, which this section returns to. `PluginPedals` goes with the live room (10.7): it was written for knobs turned in the room, and the phone page never used it (corrected 2026-12-10; plugin-host's finding).

Why this is the cheaper and safer choice, from what L0 measured (9.11): the engine cost 388 MB over the app after use with one rig in the room (eight players estimated at 490 to 560, more while moving), 18 MB of binary, and its full-quality frames were not shown to leave the audio alone (21 late blocks in three minutes of moving). A still room is drawn by the same code as the rest of the interface, on a change and not per frame.

### 10.1 What `Source/StageArt` already does

It is the right base and most of the work is done. Built and tested in test copies (`Tests/stage_photo.py`, on the 14-place room `woodroom-a`):

| Asked for | Today |
|---|---|
| One fixed camera, gear per place | `stage.json` lists places, spots and, per spot, a picture of every item that can stand there. `stage::layout` puts the band on the spots |
| Correct shadows | Each item has its own shadow picture, rendered in the room at that spot (contact shadow, rug or wood, that place's lamp). All shadows are drawn onto the room before any gear |
| Correct overlaps | Gear is drawn far to near by each spot's `order`. The art build checks by depth that the order holds for the largest items |
| Gear follows the plugin | `ampItemFor` reads Tone King's colour, Nolly's head and cab, Darkglass's cab and pedal (`Engine::followPluginAmps`); a change asks for a new composite |
| Free places empty | A free place draws nothing unless the spot has a room-owned item |
| Unknown gear | Another model of the same kind, then the room's own item, then nothing |
| Clicks and outlines | Hit masks and outlines from each picture's alpha; floor patches for free places |
| No load on the interface | One low-priority thread decodes and builds one composite at the window's exact pixels; `paint()` draws one image. 50 to 68 ms a composite (measured, proof) |
| Truth | Composite against a full render: mean difference 1.8 and 2.5 of 255 (measured, proof) |

**What it needs** (owner of each in 10.6):

1. **The new room.** A catalogue for the small room (`woodroom-b`) from the home camera, and the eight-place table put in use (`plan()` returning `eightPlaces()`, with the engine's part). `Station::art` already maps the app's place ids to the art's (`l2` to `g1`).
2. **Pedalboards.** A spot kind `board` per floor place, and `boardItemFor (Member)` beside `ampItemFor`. The Darkglass pedal moves from the top of the cab to the board, so the amp item becomes the cab alone (`darkglass_2x10`, `darkglass_8x10`).
3. **Fallbacks as data, not code.** `stage.json` gains `"standIn": { "<item>": ["<item>", ...] }` and `"plain": { "amp": "plain_combo", "bassAmp": "plain_basscab" }`; `sameKind()` in the code goes. See 10.4.
4. **The memory fixes already found** (9.6, measured by the other architect run on 2026-12-09; the patch is at `/private/tmp/claude-501/s/031819990123/scratchpad/stage-memory-experiments.patch` and is not in the repo): the plate decoded straight into the picture it is for. See 10.3.
5. **Out of test-only.** The room is read from the bundle without `LIVEROOM_STAGE_ART`; the older drawn room goes when the still room is approved.
6. Dropped from the model, to keep the catalogue small: the second stand per place, the cue mixers, the room's own amps and keys. One instrument on a stand per player; a player's second instrument is not shown (as 1.5 has a keyboard player's guitar).

Not needed: views, a camera, a catalogue "format 2", any 3D code.

### 10.2 Per-place layers against simpler ways

| Way | Pictures | Why not |
|---|---|---|
| **A. A picture of each item in each spot, with its shadow (today's)** | about 255 | Recommended |
| B. One picture of each item, placed and scaled by the app, with a drawn shadow (the first Stage's way) | about 35 | Wrong for this camera: at 17 mm the same amp is seen from a different side at every place, lit by a different lamp, on rug or on wood. Shadows and overlaps would be guessed. This is what the photoreal work replaced |
| C. One picture of each place, whole, per combination of gear | 6 x 24 x 5 x 2 per place: thousands | Too many |
| D. Whole-room pictures per band | without limit | Not possible |
| E. Pictures made when needed | none shipped | The renderer cannot ship (GPL, 2.11) and takes minutes |

A's one known limit: an item's shadow falling **on another item** (the amp's on the board, a microphone stand's across an amp) and light bounced between items are not drawn, because shadows go onto the room only. Phase 2 kept spots about 0.4 m apart for this; the small room is tighter. It is measured, not assumed: the truth pictures of 10.5 compare the composite with a real render of the fullest band. If it shows, the remedy is the stage-artist moving a spot a few centimetres, not a second mechanism.

Nolly's sixteen head-and-cab pairs stay whole rigs (the head's contact on the cab is right). Splitting them would save about 55 pictures and under 10 MB; not worth the seam.

### 10.3 Pictures, size and memory

**Pictures** (10.5 has the list): 252 for the seven floor places (36 each), 3 for the riser: **255 items in place, each three files, plus 8 floor patches, two plates and two JSON files: 777 files.** Today's catalogue for the old room is 257 and 787.

**App size: about 45 to 60 MB for the catalogue** (estimated from the old room's measured 47 MB for 257 layers at a similar size of gear in the frame: plate 11.6, beauties 30.5, shadows 5.2). It replaces the 47 MB one already in the repo, so the redesign's app stays about as large as its test builds are now; the installed app, which has no catalogue, grows by that much. The program itself stays at about 30 MB (the engine would have added 18.4, measured).

**Render time: about 3 to 4 hours of this Mac, one night** (estimated from 158 minutes measured for the old catalogue). Never while the band's app is running; the script already refuses.

**Memory**, over the same band with the art off. One full picture of the room area is 12.4 MB at 1440 x 900 on a Retina screen (2280 x 1364 pixels), 22.3 MB at 1920 x 1080 Retina, 44.2 MB at 2560 x 1440 Retina (a 5K screen, full window), 11 MB at 2560 x 1440 not Retina.

| | 1440 x 900 Retina | 5K, full window |
|---|---|---|
| The composite on screen | 12 | 44 |
| JUCE's own copy of an image it draws (9.6) | 12 | 44 |
| The room at this size, kept so a change of band only redraws gear | 12 | 44 |
| A spare composite (the one being built) | 12 | 44 |
| Gear at this size, outlines, masks, patches | 10 | 30 |
| Decoded source pictures kept (limit lowered from 64) | 24 | 24 |
| **Held on purpose, estimated** | **about 85** | **about 230** |

- **Measured on the old room, as built today: 383 MB over** at 1440 x 900 Retina, of which 249 MB was memory already freed but still counted (the 6000 x 3600 plate passing through three full-size buffers) and 70 to 77 MB held on purpose. With the plate decoded straight into its picture: 125 to 205 MB less. So today's code with that one fix is at about 180 to 260 MB, and the table above is where it should settle once the rest is done.
- **To do, in this order:** (1) the plate fix; (2) every large buffer that lives for one composite taken with `mmap` and given back, never from malloc, which keeps freed large blocks counted (measured again in L0); (3) a second plate at 70% (4200 x 2520; first written here as 60%, which measuring showed too small) used whenever the window needs no more: 42 MB decoded in place of 86; (4) the decoded-source limit down to 24 MB; (5) on screens over 3000 pixels across, no spare composite.
- **Budget: 150 MB at 1440 x 900 Retina (170 MB since 2026-12-11 for the two rooms together, see "The budget at 2880" below), 250 MB on a 5K screen at full window**, by the method of 9.6 (footprint by kind, art on against off, median of five runs, and after 60 changes of band it must level off). The live room measured 388 MB with one rig.
- The plugin window shown over the room is the plugin's own memory and is there today whenever a player opens it.

**Measured on the old room, 2026-12-10 (`Tests/stage_still.py`; commit 6b739c2 and the one after).** Twelve players, four amp plugins, a window of 1440 x 900 on this Mac's Retina screen (the room's picture is 2880 x 1398), footprint by `vmmap`, the middle of three runs, against the same band and the same steps with the art off (469 MB with the band in, 483 after use):

| The art adds | Before | After |
|---|---|---|
| With the band just in the room | 313 MB | **141 MB** |
| After use (20 composites, Player settings opened and closed, the window made larger and smaller) and 5 s of rest | 155 MB | **111 MB** |
| At the highest point of the run | 445 MB | 304 MB |

- What changed: the plate is drawn by ImageIO straight into the picture it is for (to-do 1), that picture is mapped memory and not malloc's (to-do 2, for the one large buffer that is ours), the decoded-source limit is 24 MB (to-do 4). Freed-but-counted large blocks fell from 93 to 108 MB to 40 (the app without the art has 48).
- The picture is the same wherever the same gear stands: outside the two columns where the runs' guitars were different models, 7,984 pixels of 4 million differed, by 4 of 255 at most, all beside one of those guitars; none anywhere else.
- **Under the budget of 150 MB at this size.** Not measured: any larger screen, the new room, eight players (fewer pictures than twelve, so no worse).
- A smaller plate (to-do 3) was tried on a copy of the catalogue: at this window the room needs the plate at 65%, so a 60% one is never used; a **70% one (4200 x 2520)** is, and lowered the highest point by about 60 MB (808 against 884) and nothing else. The app reads `"plate": { "smaller": [ { "png": "plate@70.png", "scale": 0.7 } ] }` when a catalogue has it. Worth one more file; the render list now says 70%. Where no gear stands the room drawn from it differs from the full plate's by 0.42 of 255 on average.
- To-do 5 (no spare composite on large screens) is not done: with nothing larger than this screen to measure on, it would be a guess.
- `Tests/stage_photo.py` after the change: 409 checks passed (pointing 45, a foreign catalogue refused 6, three sizes 351, sixty composites at two sizes 7: the footprint moved by 0 MB from the 20th to the 60th).

**Two rooms (2026-12-10, late; `Design/03-stage.md` revision T; `Tests/stage_rooms.py`).** The equipment room is a second catalogue and a second `stage::Art`; only one room's pictures are decoded at a time, and a picture is never made larger than the art (a 5K room is composited at 3840 wide and enlarged by the view, as 2.3 had accepted). Measured without a window on stand-in catalogues of the right sizes, a band of eight, over the app with neither room: at most 128 MB at 2880 x 1398 and 204 MB at a 5K screen's size with one room at work and the other resting, level over twenty more visits to each (+2 and +5 MB). The figures, what they leave out and where the rest could come from are in `docs/architecture.md` 4.2. Before the cap a 5K room grew by 48 MB a visit (768 MB over after thirteen builds). To-do 5 above is not needed at these figures and stays undone.

**The same on the real pictures (2026-12-11, `Assets/stage/catalogue` and `Assets/stage/equipment` as committed in `3798b8f`, binary of `dd8095c`): it FAILS, and the stand-in figures above do not hold.** `Tests/stage_rooms.py`, two runs a size, a band of eight, no window:

| Picture asked | One room at work, the other resting | Twenty more visits to each added | Budget |
|---|---|---|---|
| 2880 x 1398 (a 1440 x 900 Retina window) | 161 MB (runs 153, 169) | -3 MB: level | 150: over by 11 |
| 5120 x 2478 (a 5K screen; made at 3840 x 1858 and 3099 x 1500) | 235 MB after the first change of room, 368 after five more visits, **568 after twenty-five** (runs 566, 571; four more single runs 560 to 589) | **+198 MB: not level**, about 10 MB a visit to each | 250 |

What is left behind at the 5K size, read from the test copy after both rooms were closed (`heap`, `vmmap`, `malloc_history`, `leaks --trace`): fifteen blocks the size of the two rooms' composite pictures (eight of 27.2 MB, seven of 17.8 MB), every one of them made in `Art::pictureFor` (a JUCE native image's pixels), still counted as allocated although only one JUCE image object was left in the whole process, and referred to from CoreGraphics' own image cache (`ripc_AcquireRIPImageData`, in an `NSCache`); beside them sixteen purged plate caches of 42.6 MB that cost nothing. So the pictures the art thread lets go of are not given back: about one in four at this size, none at 15 MB a picture. **Who keeps them is not established.** The 2026-12-10 finding ("CoreGraphics kept a buffer for every plate it scaled up", the reason for the cap in `Art::request`) named the wrong owner: those blocks were composite pictures too, and the cap only made them smaller. Nothing is mended yet. The next step is the architect's: composite pictures in memory of the art's own that is mapped and unmapped (as the plate's is), handed to JUCE as an image type of our own, so that letting go of a picture returns it whatever malloc and CoreGraphics do; then this table again. A real 5K screen, a window, and audio while the rooms change are still not measured.

**The cause, found outside the app, and the fix as written (2026-12-11, evening; not yet built or measured in the app).** `Tests/stage_picture_memory_model.mm` is the two rooms taking turns with nothing of Live Room or JUCE in it: the two real plates drawn by ImageIO and CoreGraphics into a mapped base, and a picture per room made at each visit and let go at the next. Thirty visits to each room at the 5K sizes, footprint over the start:

| The picture | After thirty visits | After both rooms close |
|---|---|---|
| from malloc, as a JUCE native image's pixels are | +454 MB (level from about the twentieth visit) | +453 MB |
| none: the plate draw alone | +4 MB | +4 MB |
| mapped and unmapped by us | +49 MB, the two pictures (27.2 and 17.7) | +4 MB |
| from malloc, and painted as JUCE paints its own image (it copies the pixels once more, through malloc, for CoreGraphics) | +530 MB | +530 MB |
| mapped, and painted through a CGImage over its own bytes | +97 MB (the pictures and the 50 MB window the model paints into) | +52 MB (that window) |

At the 2880 sizes: +50 MB from malloc, +35 MB mapped. A thread per room and JUCE's second bitmap context on the picture change nothing. So the growth needs both things together: a block of the picture's size from malloc made and freed at each visit, and CoreGraphics drawing the plate in between. Read with what `vmmap` and `leaks` showed in the test copy, this is what happens: CoreGraphics keeps the buffers it draws an image through, in the allocator's zone for memory the system may empty, and marks them so (the sixteen 42.6 MB blocks, which cost nothing); a buffer that the allocator places in an address range it first made for a picture from malloc cannot be emptied, and stays counted for as long as CoreGraphics' cache keeps it. That also corrects the paragraph above: the `malloc_history` stack was of the address range's first use, not of the block in it, so the blocks left behind are CoreGraphics' buffers lying where pictures had been, not pictures that were never freed; and the growth has a ceiling in the model (about 450 MB at these sizes), which the app had not reached at 568 MB.

The fix follows from the third row: a finished picture is no longer JUCE's native image but `MappedPixels` in `Source/StageArt.cpp`, pixel data of our own over memory mapped and unmapped by the art (as the plate's has been since 2026-12-10), which the views draw as they drew the old one (`g.drawImage`, nothing changed in `StageRoom.cpp` or `GearRoom.cpp`). JUCE's CoreGraphics drawing is given a CGImage over those bytes, so it no longer copies a picture through malloc the first time a frame is painted; the mapping goes when the last of the pixel data and any CGImage over it has gone. It reaches into two JUCE headers that JUCE does not hand out to plain C++ (`juce_ImagePixelDataNativeExtensions.h`, `juce_CFHelpers_mac.h`), which is what lets our own pixel data answer JUCE's request for a CGImage; they are of the JUCE in `third_party/` (9.0.5) and are to be looked at again when JUCE is updated. `Tests/stage_rooms.py` now also measures a MacBook Air at its largest setting (3420 x 1822; no budget of its own, it must be level).

**Measured in the app with the fix (2026-12-11, 17:05; binary of `2ca4702`; `Tests/stage_rooms.py` on the real pictures, two runs a size, a band of eight, no window; the middle of the two runs, over the app with neither room):**

| Picture asked | Highest with one room at work, the other resting | After five more visits to each | After twenty-five more | Twenty more visits added | Both resting | Both closed | Budget |
|---|---|---|---|---|---|---|---|
| 2880 x 1398 | 159 MB (runs 166, 151), at the first return to the live room | 146 (138, 154) | 137 (125, 149) | -9 MB: level | 122 | 75 | 150 then: **over by 9 at its highest**, under it once settled. 170 now: within |
| 3420 x 1822 (the live room made at that size, 23.8 MB; the equipment room at 16.1 MB, capped at its crop's width) | 205 MB (205, 204), at the first return | 187 (192, 182) | 177 (177, 178) | -10 MB: level | 154 | 90 | none |
| 5120 x 2478 (made at 3840 x 1858 and 3099 x 1500) | 236 MB (234, 239) | 236 | 218 (203, 232) | -19 MB: level, where it was +198 | 190 | 118 | 250: within |

Level at every size, and the 5K size is within its budget where it stood at 568 MB and rising. The check that still fails is the 2880 budget, by 9 MB at one step: the first time the live room is built again after the equipment room, before anything has settled; from the fifth visit on it is under 150. Before the fix the same size stood at 160, 161 and 158 MB at those three steps, so the fix takes about 15 to 20 MB off the settled figure and nothing off that first peak, and two launches differ by about 15 MB (166 and 151 here). What is still counted is, as before, mostly memory already given back: 75 MB with both rooms closed. It is what the pieces pass through malloc at each visit to the live room (the decoded pictures 21 MB, the layers at the picture's size 17 MB, the outlines 14.5 MB, the masks 3.7 MB). Bringing 2880 under 150 at every step means taking those from mapped memory too, as the plate and now the pictures are (to-do 2 above); that is not done. Not measured by this: a window. The views now draw a picture through a CGImage over our own bytes, which nothing here exercises; qa-tester's `stage_gear_pictures`, `stage_journey` and `stage_screen` on this binary are the first check of that. A real 5K screen and audio while the rooms change on the real pictures are still not measured.

**The budget at 2880 is 170 MB at the highest point, from 2026-12-11 (the coordinator's decision); it was 150.** Why it changed: 150 was set for one room, before there were two, and the two rooms on the real pictures peak at 159 MB (runs 166 and 151) the first time the live room is built again, then settle at 137 to 146. What holds it there is the 53 MB the live room's pieces pass through malloc at each visit (decoded pictures 21, layers at the picture's size 17, outlines 14.5), which malloc goes on counting after they are freed. 170 is that peak with the 15 MB two launches differ by, not room for more: the rule that matters, unchanged, is that every size is **level after twenty more visits to each room** (15 MB allowed), and growth fails the test whatever the budget. The way back under 150, if it is ever needed: the pieces' decoded pictures, layers and outlines in mapped memory, as the plate and the finished pictures are (to-do 2). The 5K budget stays 250 MB (236 measured). `Tests/stage_rooms.py` carries 170 and, on the figures above, passes: 8 checks, none failed (worked out from the run of 17:05, not run again).

**Later on 2026-12-11 the budget at 2880 became 180 MB (the coordinator's decision).** The equipment room went from 58 to 131 pieces (every instrument in a place of its own), and on the committed pictures of 85f0d14 the two rooms peak at 173 MB at 2880 (both resting 158, both closed 111), 216 at 3420 and 238 at 5K (within 250), level at every size after twenty more visits (+0.5 to +1.2 MB). 180 is that peak with room for the difference between launches; the level rule is unchanged and still the one that matters. The way back under is still the pieces in mapped memory (to-do 2).

**Audio, measured the same day.** While composites were built and the window resized, against the same seconds at rest, in a muted test copy with no inputs on the device the copy found (not the band's interface): four amp plugins, three runs of 12 s: **no late block, no underrun, no device xrun**; slowest block 843 to 927 us in use against 751 to 770 at rest, and 766 to 829 against 770 to 809 with the art off, so the room's pictures cost the audio thread nothing that ordinary use of the window does not. Six amp plugins, two runs of 13 s: none again; slowest block 1,955 and 1,772 us in use, 2,137 and 1,127 at rest. Not measured: the band's interface and buffer size, Superior Drummer loaded, a take being recorded.

**Audio, by design.** Nothing is drawn per frame and no thread here reads the engine or a plugin. A composite is a burst of well under a second on one low-priority thread at a click. That is the same risk as phase 2 had, and it was planned to be measured but the docs record no result: qa-tester counts late blocks with six plugins loaded while the band is changed and the window resized, before the still room is called safe (10.6). `docs/realtime-rules.md` 3.3 is superseded with section 9.

### 10.4 Gear that follows the plugin, and gear nobody drew

| The player has | Stand | Amp | Board |
|---|---|---|---|
| Tone King | their guitar | `toneking_<colour>` | `board_toneking` |
| Nolly | their guitar | `nolly_<head>_<cab>`, the tall cab | `board_nolly` |
| Darkglass | their bass | `darkglass_2x10` or `darkglass_8x10` | `board_darkglass_b7k` or `_vdu` |
| A plugin the app does not know, on a guitar | their guitar | `plain_combo` | none |
| The same, on a bass | their bass | `plain_basscab` | none |
| No plugin | their instrument | none | none |
| Keys, a singer, a drummer | keyboard; microphone; kit | none | none |

- An unknown plugin gets a plain black amp with no name on it and **no board**: a board would show pedals the plugin may not have.
- **The rig is one thing: amp, board and the leads between them and the instrument** (agreed with the stage-artist, 2026-12-10; `stage::layout`, `Source/StageArt.h`). The board and the leads are all or nothing and never without their amp: a board is shown only when the amp of the same plugin is drawn at that place (not a plain one), an instrument is drawn on the stand, the board's picture is there, and `stage.json`'s `leads` names a picture of the leads for that amp which is there too. So no lead runs to something that is not drawn and no board lies there without its leads, whatever the catalogue lacks. Hiding a player's amp hides the board and the leads with it. One picture holds both leads (board to amp, board to instrument); it depends on the amp drawn, because each amp's socket is elsewhere, and its other end goes up behind the instrument's lower body, which is drawn over it (the artist's script holds every lead against all six instruments at every place). `Tests/stage_leads.py` holds the rule on a catalogue with gaps.
- **A place shows a keyboard or a guitar's rig, never both**: in this room the keyboard stands where the stand, the amp and the board do. The live instrument decides; with nothing live, the player's first instrument that is one of them. The one stand holds the live guitar or bass, else the one the amp belongs to, else the first. (Visible behaviour, for `Design/03-stage.md`: the ux-designer to write it in.)
- Every lead in any picture ends in something drawn in that picture or in the plate (a microphone's inside `mic`, the keyboard's inside `keys`, the kit's microphones inside the kit); one that cannot is left out. No headphones are drawn, so no headphone leads.
- An instrument model with no picture takes the next of its kind from `standIn` (a guitar for a guitar, a bass for a bass), as today. A kind of instrument the app gains later, before it has a picture, stands as a microphone if it comes in through one, else as nothing but its name tag; the tag and Player settings always work, picture or not.
- A missing picture never breaks the room: stand-in, then nothing, with a line in the log. `everyItemAsked()` is held against the catalogue by a test, as today.
- **Adding gear later** (2.7 stands): a model in `art/`, a line in `art/items.json`, 7 pictures (one per floor place, minutes of rendering), the index. Where the plugin's name alone decides, no app change beyond one line in `ampItemFor` or `boardItemFor`; where a setting decides (a colour, a cab), plugin-host adds the reading as it did for the three we have.

Lamps, knob positions and which pedal is on are **not** shown in the room: a board is about 85 points wide at 1440 x 900. The real plugin window shows them.

### 10.5 The render list (stage-artist)

**Camera, one, fixed: `home`.** The study's `views.home_a` in `art/stage/study.json`. Two versions exist and the owner picks one before anything is rendered, because every picture depends on it:

| | Position (m) | Heading | Pitch | Lens across the safe frame |
|---|---|---|---|---|
| Committed (approved 2026-12-09) | 0.00, 0.45, 1.50 | 0 (at the kit) | -7° | 18 mm on 36 mm |
| Candidate (2026-12-10, uncommitted: "so the front amps clear the edges") | 0.00, 0.30, 1.50 | 0 | -9° | 17 mm on 36 mm |

No depth of field. Room `woodroom-b`, 8.0 x 8.5 x 4.0 m, `roomVersion` 1.

**Sizes.** Master 6000 x 3600, safe frame **3840 x 1820** inside it (the stage-artist's finding, agreed 2026-12-10: with 2160 high a window of 1440 x 900 shows about 4,500 master pixels across and the gear about 16% smaller than in the picture the owner approved; with 1820 it shows the safe frame's full width. `cropFor` is unchanged; the room is then drawn at 75% of the master on that screen, not 65%, which the memory figures above do not include). The safe frame is the approved view exactly, so the camera that renders the master has the same position and direction and a lens of 17 x 3840 / 6000 = **10.88 mm** (11.52 mm for the 18 mm version). The safe frame's place in the master is the artist's, set so that the `crops` job passes for every room area in `art/stage_views.py`'s `AREAS`. Colour as approved (the look of `build-art/look`), 8-bit, written after the colour transform.

**Files**, in `Assets/stage/catalogue/` (kept in `build-art/catalogue` until approved, as 8.2's git rule says):

| File | What | Count |
|---|---|---|
| `plate.png`, `plate@75.png` | The empty room, 6000 x 3600 RGB, and the same picture scaled once to 4500 x 2700 (75%, not the 70% tried on the old room: the lower safe frame needs 75% at 1440 x 900 Retina), named in `stage.json` as `"plate": { "png": "plate.png", "smaller": [ { "png": "plate@75.png", "scale": 0.75 } ] }` | 2 |
| `layers/<spot>/<item>.png` | Beauty: the item alone, lit by the room, with alpha, cropped to its box; nearer room objects as holdouts | 255 |
| `layers/<spot>/<item>.shadow.png` | Shadow: one channel, how much the item darkens the room, in its own larger box | 255 |
| `layers/<spot>/<item>.hit.png` | Hit mask: the alpha grown 6 px, holes filled, quarter size | 255 |
| `floor/<place>.png` | Floor patch, one channel, all eight places | 8 |
| `stage.json`, `credits.json` | The index (2.5's shape, plus `standIn`, `plain` and the `board` spots) and the credits. `standIn` and `plain` are read by the app since 6b739c2; `art/stage_catalogue.py`'s index job does not write them yet (the old catalogue's `standIn` was added by hand) | 2 |

**Places and spots.** `stage.json`'s `stations` carry the **app's** place ids, names and order (`Source/StagePlaces.cpp`: the strip's order, `d1` and `l1 l2 l3 r1 r2 r3 r4`, names as R1), each with `"art": "<the study's id>"`; the app refuses a catalogue whose ids and names are not its own, in order. Each spot's `station` is the app's id too. Spot ids and their folders are only names to the app and may keep the study's (`g1.amp` for Front left's amp). Spots, by the study's ids (`d1`, `b1`, `g1`, `v1`, `v2`, `g2`, `m1`, `k1`): `d1.kit`, `d1.mic`; for each of the seven floor places `<p>.stand`, `<p>.amp`, `<p>.board`, `<p>.mic`, `<p>.keys`. Positions as in the study; the board by `art/pedals.py` `board_pose`.

**Items.**

| Spot kind | Items | Each place |
|---|---|---|
| `stand` | `strat`, `lespaul`, `es335`, `acoustic`, `pjbass`, `pbass` | 6 |
| `amp` | `toneking_turquoise`, `_red`, `_brown`, `_cream`; `nolly_<head>_<cab>` for clean, crunch, rhythm, lead each way (16), with the tall cab (`CAB["tall"]` 0.74 m in `art/amp_shapes.py`, the head on it: about 1.0 m, and the spot's footprint must hold it); `darkglass_2x10`, `darkglass_8x10`; `plain_combo`, `plain_basscab` (new, unbranded, no words) | 24 |
| `board` | `board_toneking`, `board_nolly`, `board_darkglass_b7k`, `board_darkglass_vdu` (the four of `boards.json`, from `art/pedal_shapes.py`) | 4 |
| `mic` | `mic` | 1 |
| `keys` | `keys` | 1 |
| `kit` (riser) | `drums_blue`, `drums_black`; and `mic` in `d1.mic` | 3 |

The amps and pedals are the rebuilt ones (`art/amp_shapes.py`, `art/pedal_shapes.py`); the amps are still "off until approved" and need the owner's yes before the night's render. The kit's overhead microphones belong in the kit's pictures, not the plate, so a free riser is bare. Leads: a spot of kind `lead` per floor place, between its amp and its stand in `order`, with one picture per kind of amp socket (the artist's names), and `"leads": { "<amp item>": "<lead item>" }` at the top of `stage.json`; a key `"<amp>+<board>"` is looked for first, for an amp whose two boards hold the plug in different places (10.4). The app draws by `order` alone. `stage.json` also carries `prefer` (the five orders of preference), which the reader holds against the app's table with the ids and names.

**Checks the build must pass** (2.4's, on the new room): every spot has every item of its kind; the largest item in every spot is inside the safe frame; no shadow is cut by its box; the draw order holds by depth for every pair of spots whose boxes overlap, with the largest items; every item in `everyItemAsked()` and in `standIn` exists.

**Truth pictures** (build only, in `build-art/`): the study's bands `eight`, `full8` and `fullest`, really in the room, each beside its composite, with the difference. These are what the owner and the artist look at for "correct shadows and overlaps".

### 10.6 Order of work, to a Stage the owner can try

| Step | Who | What | Done when |
|---|---|---|---|
| **0. Decisions** | owner | The home camera (10.5); the rebuilt amps; riser bare when free; the tag (10.7) | Said |
| **1. The pilot** | stage-artist | The plate, the floor patches, the layers of the band `eight` and of `fullest` (about 45 items), `stage.json` with the board spots, the three truth pictures. About an hour of rendering | Truth pictures within phase 2's difference, looked at |
| | ux-designer | `Design/03-stage.md` revision S: the still room as home, a click on a player opening their plugin window in the Stage, tags, free places, Add player; what of R and Q goes. beginner-advocate reviews | Reviewed |
| | plugin-host | The plan for the real embedding (architect reviews); `boardItemFor`; `ampItemFor`'s new Darkglass ids | Reviewed |
| **2. The room in a test copy** | ux-designer | The eight-place table in use with the engine's part (audio-engine reviews the engine change); `board` spots in `layout`; `standIn` from `stage.json`; the pilot catalogue shown | **The owner can try it here:** his band in the still room, in a test copy |
| | architect | Reviews the memory change (10.3, steps 1 to 4) before it is built by ux-designer | |
| **3. The full catalogue** | stage-artist | All 255, one night, the build checks | Checks pass |
| **4. The plugin window** | plugin-host, ux-designer | The real embedding in place of the trial | The owner can click a player and use their plugin |
| **5. Proof** | qa-tester | `Tests/stage_photo.py` on the new room (that test was removed on 2026-12-15, 10.7: `Tests/stage_still.py`, `stage_rooms.py` and `stage_plain.py` are the still room's); memory by 9.6's method at 1440 x 900 and the largest screen to hand; late blocks with six plugins while the band changes and the window is resized; `Tests/stage_places.py` part 4 on a copy of the band's session | Figures in this plan |
| | beginner-advocate | Final pass | |
| **6. Taking out** | 10.7 | May start as soon as step 0's tag is made; it blocks nothing | |
| **7. Install** | owner | Only on the owner's yes to `./deploy.sh`. 8.1's rule stands: no build with the 14-place table is ever installed | |

### 10.7 What to take out, and how

**Keep it as a tag, not a branch.** `git tag -a live-room-prototype` on the last commit that still has everything, before the first removal. A tag cannot drift and nobody will work on it; `git checkout live-room-prototype` brings every file back. Local unless the owner asks for it pushed. What a tag does **not** keep, because neither is in git: `third_party/filament` (174 MB; the same `filament-v1.81.1-mac.tgz` would be a new download needing the owner's yes) and `build-art/live` (262 MB; hours of export). Recommended: leave those two folders on the disk until the still room is installed, then delete them with the owner's yes.

**Nothing is deleted before the coordinator agrees.** The list, by owner, is below as it was written on 2026-12-10.

**Where it stands (2026-12-15).** The owner asked for all of the old Stage to go, the first room included; the fuller plan, with its own steps, is `docs/cleanup-old-stage.md`. Against this section's table:

| Row | State |
|---|---|
| The tag | **Done.** `live-room-prototype`, an annotated tag on `5d69478`, the last commit with everything in it. Local |
| The live room's engine and its tests | **Done, `85c396e`.** `build-drums` was configured with the option OFF and built first. The six-plugin late-block count moved into `Tests/stage_still.py` (`--amps`, counted with `--sound`) before `Tests/stage_live.py` went |
| The camera and scene code | **Done, `85c396e`:** `StageCamera.*`, `StageScene.*`, `StageSceneTest.cpp`, `StageLabels.*`, `Tests/stage_scene.py`, `Tests/fixtures/stage_pedal_words.json`. `eightPlaces()` went too (this table said it stays; it was only another name for `plan()`, kept for them) |
| The pedals in the room | **Done, `762ffcf`.** `clearPlugin` has no `dropPedals` line; `editors.release` is still first and `graph.removeNode` after. The phone's `param` was checked on the three plugins' pages before and after. Reviewed by the architect by reading: `docs/realtime-rules.md` 3.3 |
| "Stays": `Tests/stage_photo.py` | **Went, `85c396e`.** It had printed "skipped" since the eight places; what it alone checked of the still room (a set for other places is refused, and the log says why) is in `Tests/stage_plain.py`. The rest of that row stays |
| Not in this table: the first room | **Done, `666f758` and `29d940f`:** the plain room in its place, `Source/Art.h`, `SpriteMetrics.h` and the 27 pictures out of the program (`docs/architecture.md` 4.2) |
| The art export | **Removed** (stage-artist, 2026-12-15; `docs/cleanup-old-stage.md` section 0, "3, the art scripts"): `art/live_export.py`, `room_file.py`, `export_probe.py`, `eevee.py`, `stage_views.py`, `rig_pictures.py`, `stage/gear_shapes.json`, `stage_study.py`'s hooks, and with them `render_stage.py`, `stage_composite.py` and `render.py`'s first room. Checked before and after by rendering: no difference beyond render-to-render noise. `third_party/filament`, `build-art/live`, `build-art/live-test` and `build-art/rig-mockup` are no longer on this Mac's disk (looked for on 2026-12-15; none was in git) |
| The embed trial | **Not yet done.** The real embedding (`Source/PluginScreen.*`) has replaced it; the trial and the old Stage it keeps reachable go in `docs/cleanup-old-stage.md` step 6, after `windows` is next merged into `devel` |
| Design | Not checked here (ux-designer's) |
| Docs | **Done 2026-12-15:** `docs/architecture.md` 4.1, 4.2, 9 and 10, `docs/realtime-rules.md` 3.3, and the others `docs/cleanup-old-stage.md` section 8 lists |

The table as written:

| What | Files | How |
|---|---|---|
| The live room's engine (architect) | `Source/StageLive.h`, `StageLive.mm`, `StageLivePath.h`, `StageLiveView.h`, `StageLiveView.cpp`; the `LIVEROOM_STAGE_LIVE` option and its block in `CMakeLists.txt`; the lines in `Source/StagePanel.cpp/.h` and `StageCamera.h` that name them | First `cmake -S . -B build-drums -DLIVEROOM_STAGE_LIVE=OFF` and a build, which shows what else leans on it (`build-drums` is configured ON today; removing the files first would break it). Then one commit |
| Its tests (architect) | `Tests/stage_live.py`, `stage_live_boards.py`, `stage_live_build.sh`, `stage_live_compress.m`, `stage_live_fixture.py`, `stage_live_libs.txt`, `stage_live_memory.py`, `stage_live_patches.py`, `stage_live_path.cpp`, `stage_live_path.py`, `stage_live_probe.mm`, `stage_live_shapes.py`, `stage_live_shot.mm` | Same commit. The six-plugin late-block count in `stage_live.py` is worth keeping: qa-tester moves it into the still room's test first |
| The camera and scene code (ux-designer) | `Source/StageCamera.*`, `StageScene.*`, `StageSceneTest.cpp`, `Tests/stage_scene.py`; `StageLabels.*` if the still room's tags do not use it | ux-designer's call, file by file. I have not read them. `eightPlaces()` is in `StagePlaces` and stays |
| The art export (stage-artist) | `art/live_export.py`, `art/room_file.py`, `art/export_probe.py`, `art/stage_views.py` (players' views), `art/rig_pictures.py` (the drawn rig screens); `build-art/live`, `build-art/live-test`, `build-art/rig-mockup` (not in git) | stage-artist's call. `amp_shapes.py`, `pedal_shapes.py`, `pedals.py`, the study and `stage_catalogue.py` stay: they make the still room |
| Design (ux-designer) | `Design/03-stage.md` revision R and the views of Q; `Design/mockups/stage-views.html`, `rig-screen.html` | Marked superseded by revision S, not deleted: they record what was tried |
| The embed trial (plugin-host) | `Source/PluginEmbedTrial.h/.cpp/.mm`, its two `CMakeLists.txt` lines, every line marked `EMBED TRIAL` in `Engine.cpp/.h` and `MainComponent.cpp/.h`, `Tests/plugin_embed.py` | **Only when the real embedding replaces it**, in the commit that adds the real one |
| The pedals in the room (plugin-host) | `Source/PluginPedals.*`; in the engine `followPluginPedals`, `dropPedals`, the pedal book and the pedal half of `canUndoOnStage` and `undoOnStage` (Undo of a move to another place stays); the lamp timer's line in `MainComponent.cpp`; the test aid in `Remote::apply`; `Tests/plugin_pedals.py`, `Tests/stage_pedals.py` | **Corrected 2026-12-10: it goes, after the tag.** An earlier version of this table kept it "for the phones". The phone page does not use it: it draws its own pedals and sets the plugin with `param` (plugin-host checked: only Edit > Undo, the lamp timer, two test aids and the old Stage call it). With no knob to turn in the room, nothing a person sees needs it. One commit, after the tag, with the phone's `param` command and one plugin page checked before and after. `clearPlugin` then has no `dropPedals` line; `editors.release` stays before `graph.removeNode` |
| Stays | `docs/plugin-pedals.md` (what was learned about the three plugins' parameters, the tempo finding included: the phone's pages lean on it); `Source/StageArt.*`, `StagePlaces.*`, `StageRoom.cpp`, `StagePanel.*`; `Tests/stage_photo.py`, `stage_still.py`, `stage_places.py` | |
| Docs (architect) | Section 9 here and `docs/realtime-rules.md` 3.3 stay as the record, marked superseded; `docs/architecture.md` 4.1 is rewritten for the still room when step 2 is built | With the removal commit |

After the removal: `Tests/stage_photo.py`, `stage_places.py` and `stage_tab.py` pass on a `build-drums` configured without the option, and `git grep -i "stagelive\|filament"` finds only docs and credits. (As run for `85c396e`: the build, `stage_places` 129 of 129, `stage_tab` 169 ok with 1 failure known from before, the sidebar's amp wording. `stage_photo.py` is gone. The `git grep`, with `stage::scene` added, run at `762ffcf` on 2026-12-15: docs, `art/live_export.py` (the art export, not yet removed) and a font's licence text; nothing in `Source`, `Tests` or `CMakeLists.txt`.)

### 10.8 Not checked

Nothing was run for this section. Not known until measured: the new catalogue's real size and render time; the still room's footprint on the new room and on any screen larger than this Mac's; whether item-on-item shadows show in the small room; late blocks during composites with a full band. I did not read `StageCamera`, `StageScene`, `StageLabels`, `StageRoom.cpp` or the embed trial's code for this plan, only where they are named.
