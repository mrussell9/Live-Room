# A photoreal Stage: plan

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
- **One camera** (2.2).
- **A `stage-artist` agent** owns the art (6.2); it exists in `.claude/agents/stage-artist.md`.
- **Renders run only when the installed app is not running** (6.4, item 11). `art/render_stage.py` checks before every render and stops if it is.
- **Brands are stripped before the app is shared**: logos and names off instruments and amps (2.9, item 9).
- **The room is our own**, built after the Sound Emporium A kind of room in the brief, not a replica of a named studio (section 0, item 10).
- **Gear stays at empty stations.** This changes 3.3, where an empty station shows nothing until it is offered. Which gear an empty station shows, and how it reads as nobody's, is for phase 1's design.
- **The control-room desk is seen only as a reflection** in the control-room glass, never as a model in view.

Still open: the app's extra size and keeping the catalogue in git (6.4, item 6), and the Blender version and colour transform before the full catalogue (item 8). The proof's measurements feed both.
