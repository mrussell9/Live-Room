# Three rooms, a room picker and a storage area: the plan

Architect, 2026-12-15, from the owner's decisions of that day. **Plan only.** Nothing in `Source/`, `Assets/`, `Tests/`, `art/` or any other doc was changed, nothing was built or rendered, no test copy was started, nothing was committed. Section 24 says what was read and what was not checked.

The art is not settled: the stage-artist is still making mock-ups of the solo room (`build-art/handoff/solo-room/`, `art/stage/solo.json`, `art/solo_room.py`, uncommitted), the small room is about 4.6 by 5.8 m today and may change, and the owner has since said the guitars on the mock-up's rack do not sit as a real rack holds them and that the headphone box goes. So this plan fixes **rules, ids and interfaces** and leaves every position, count of rack slots and camera to the art. Where the art must answer something, it says so.

Words used here: a **room** is one of the three pictures the band can play in (not the phones' "room", section 3.3). A **place** is where one player stands (`station` in code). The **limit** is how many players a room holds. The **storage area** is the one part of a room where the band's instruments that are not live are kept. A **stored** instrument is one drawn there.

## 1. The decisions on one page

The owner's (2026-12-15):

1. A start-up screen where the band picks its room. Three rooms: today's big live room, a small room for up to 4 players, a room for one player (one player only; everything else in the app as ever).
2. People pick; the app marks the room that fits the band as suggested; nothing switches by itself. A full room says so plainly when a player is added and offers a one-click move to the bigger room, everyone keeping instruments and sound. The room can be changed later from the Stage.
3. In every room, the big one too, the band's instruments that are not live stand in one shared storage area, filled player by player: guitars and basses on a floor rack, a keyboard against a wall, a kit as drum cases with a cymbal bag. The small and solo rooms hold nothing the band does not own. In those two a guitar or bass at its place also gets a stool. Gear (the equipment room) stays as it is.
4. "More than one room or band" in `docs/product-direction.md` meant physical rehearsal spaces. Section 20 says how to reword it.

Proposed here, each with its reason in its section:

| | Proposed | Section |
|---|---|---|
| Names | **Solo room**, **Small room**, **Big room** (two other names for the big one offered) | 3 |
| Where the choice is kept | In the band's file: `stageRoom` on the root of `session.xml`, the attribute that is already there. Not an app setting, not per song, not per scene | 4 |
| Older files | Every band saved until now opens in the Big room, exactly as today, and is not asked anything | 4, 10 |
| Places | One table of places per room (1, 4 and 8), in code, each held against its own catalogue. Place ids are never shared between rooms | 5 |
| The small room's kit place | Takes a drummer first and anyone when there is no drummer, so any four players are all in the picture. Needs one small addition to the seating rule, which cannot fire in the Big room | 5.3 |
| The limit | Solo 1, Small 4, enforced in the engine at the one door every new player comes through. **The Big room keeps today's rule:** no limit, and a player past its eight places is "Not in the room" | 6 |
| A move | Changes the room's id and seats everyone again by the new room's orders. No node, gain, send, slot, mix or plugin is touched. Refused into a room that holds fewer players than the band has, and during a take | 7 |
| The phone | Reads the room (`/state` `room`), cannot change it. `addMember` and `addSaved` do nothing in a full room, and the page says why from `room.full` | 9 |
| The start-up screen | Shown on the Stage for a new band only, until a room is chosen. The same screen is Change room. Words first, a small picture of each room only where the pictures exist | 10 |
| Storage | A pure rule (who is stored, in what order, what overflows), tested by table; spots of four new kinds in `stage.json`; the rack's frame only with an instrument on it | 11, 12 |
| The amp-looks rule | Gives storage nothing: a stored instrument is its own picture, with no amp, pedals or leads | 12.4 |
| The stool | A spot at a place. A room whose catalogue has it draws it with the guitar or bass on the stand. No room id in the code | 13 |
| Windows | The picker, the limit and the moves work with the plain room: nothing in them needs a picture | 15 |
| Real time | Nothing here is on, or read by, the audio thread | 21 |

## 2. What is there today

- **One room, in code.** `stage::plan()` (`Source/StagePlaces.cpp`) is one global table: room `woodroom-b`, the drum riser `d1` and seven floor places, their names and the orders of preference. `Engine.cpp` (8 lines), `StagePanel.cpp` (5), `StageRoom.cpp` (1), `StageArt.cpp` (1) and `StudioTest.cpp` (1) ask it directly.
- **"Exactly eight places".** `Catalogue::read` (`Source/StageArt.cpp`) refuses a live-room catalogue whose places are not that table: ids and names in order, and the five orders. The table is copied from `art/stage/study.json`; `Tests/stage_places.py` holds the two together.
- **Seating** (`stage::seat`, pure): a player keeps a place that takes them; everyone else takes the first free place in their order; none free: not in the room. Nobody is moved to make room. `Engine::seatEveryone` runs it from `touch()`.
- **Adding is never refused.** `Engine::addMember` returns a `Member&` for a player or, through `attach`, for an instrument. `addSavedMember`, a scene recall and the phone's `addMember` all add without asking the room.
- **In the files.** `stageRoom` on the root of `session.xml` and on every scene's `Band`. A session with no `stageRoom`, or another one, has its stations dropped at load, is seated again and is copied aside once before it is first written (`session.xml.before-stations`, `session.xml.before-woodroom-b`).
- **The live room draws only what is live** (owner, 2026-12-11): at a place, the live instrument with its rig and the player's microphone. An instrument on standby is drawn nowhere, and Gear says "Not shown in the live room: it is on standby. Only what is live is shown there."
- **House gear.** The Big room's own kit stands on the riser when no drummer does. Nothing else in it is the room's.
- **Pictures.** `Resources/stage` (130 MB, 1,827 files in `Assets/stage/catalogue`) and `Resources/stage-equipment` (53 MB). One `stage::Art` per room; only one room's pictures are decoded at a time. `RoomComponent` reads the live catalogue once, when it is made.
- **Windows** has no room pictures until W6: `Catalogue::read` refuses there and the Stage shows the plain room. Seating still runs; places, tags and dragging are hidden (`StagePanel::roomShowsPlaces`).

## 3. The three rooms

### 3.1 Names

Glossary style: a plain word for the size, nothing a player has to look up.

| Room | Proposed | Card line (the ux-designer settles the words) |
|---|---|---|
| For one player | **Solo room** | "One player, with any instruments." |
| Up to four | **Small room** | "Up to 4 players." |
| Today's room | **Big room** (recommended) | "5 players or more. Eight have a place in the picture." |

For today's room, three candidates:

1. **Big room.** Recommended. It pairs with Small room, and it is the word the owner used.
2. **Large room.** The same, a little stiffer.
3. **Hall.** Sounds like a place, but promises something larger than the picture shows.

Not offered: "Main room" (Main is the Main mix), "Studio" anything (the tab), "Live room" (below), "Full band room" ("full" is what a room is when no more players fit).

### 3.2 "Live room" stays the name of the view

The glossary's **Live room** is the Stage's home screen and the back button ("‹ Live room"). It stays so in all three rooms: the Solo room's home screen is still the live room, as against the equipment room. The room's own name shows in the picker and on the Stage's room control only.

### 3.3 A word that already means something on the phone

On the phone and in `docs/protocol.md` "room" is the band's Live Room on the Wi-Fi: the room's name, its password, "other rooms". The picker makes "room" also mean the picture. On the Mac the two never meet on one screen. On the phone they would, in the one sentence a full room needs (section 9), so that sentence names the room by its full name ("the Small room") and never says "this room". For the ux-designer and the beginner-advocate to check; if it confuses, the phones' word is the one to change, in stage 5.

### 3.4 Ids, places and limits

| | Solo room | Small room | Big room |
|---|---|---|---|
| Room id (in the files) | `solo-a` | `small-a` | `woodroom-b`, unchanged |
| Places | 1 | 4 | 8, unchanged |
| Limit (players) | 1 | 4 | none (section 6.2) |
| Place ids | `solo` | `sm1` (where a kit stands), `sm2`, `sm3`, `sm4` | `d1`, `l1` `l2` `l3`, `r1` `r2` `r3` `r4` |
| Who a place takes | `solo`: anyone | `sm1`: anyone, a drummer first (5.3). `sm2` to `sm4`: anyone but a drummer | as today |
| House gear | none | none | the kit on the riser, as today |
| Storage area | yes | yes | yes, added to the room that is there |
| Stool at a guitar's or bass's place | yes | yes | no |

The letter in a room id is the version of its table of places, as `woodroom-a` and `-b` were. If the art changes the Small room's places after a build with `small-a` has been installed, the id becomes `small-b` and the existing rule (another room: stations dropped, seated again) carries bands over. Before any install the table simply changes.

Place names in the two new rooms ("Left", "Front", "Back middle" or the like) wait for the art: they say where, never what for, and the ux-designer and the stage-artist set them from the approved picture, as R1 did for the eight.

### 3.5 A1, as fixed by the art

Stage-artist, 2026-12-16, from the mock-ups the owner approved that day (the lit round). The tables live in the room files, for E1 to copy into `Source/StagePlaces.cpp` and for `Tests/stage_places.py` to hold against: `places` and `storage` in `art/stage/small.json` and `art/stage/solo2.json`, `storage` in `art/stage/study.json`. In the new rooms the art's id of a place is its place id (no second id, unlike `g1` for `l2`). `takes` uses the code's kind names. `art/solo_room.py` builds the storage area, the stools and its checks from these blocks.

**The Solo room** (`solo2.json`, room id `solo-a`, holds 1)

| Place | Name | Takes | Strip |
|---|---|---|---|
| `solo` | Middle | drum, stringed, keys, vocal | `solo` |

Every order (drums, guitar, bass, keys, vocals) is `solo`.

**The Small room** (`small.json`, room id `small-a`, holds 4)

| Place | Name | Takes | Where |
|---|---|---|---|
| `sm1` | Back middle | drum, stringed, keys, vocal | the kit's place, back centre |
| `sm2` | Front left | stringed, keys, vocal | stand at x -2.0, y 3.75, amp against the left wall |
| `sm3` | Front right | stringed, keys, vocal | the mirror of `sm2` |
| `sm4` | Front middle | stringed, keys, vocal | left of the kit's line, nearest the camera |

Band strip, left to right as seen: `sm2`, `sm4`, `sm1`, `sm3`.

| Order | Places, first choice first |
|---|---|
| drums | `sm1` |
| guitar | `sm3`, `sm2`, `sm4`, `sm1` |
| bass | `sm2`, `sm3`, `sm4`, `sm1` |
| keys | `sm4`, `sm2`, `sm3`, `sm1` |
| vocals | `sm4`, `sm2`, `sm3`, `sm1` |

These seat the approved pictures as drawn (four-piece: drums `sm1`, bass `sm2`, guitar `sm3`, keys `sm4`; three-piece: drums, guitar `sm3`, singer `sm4`). The names are the art's; the ux-designer settles them ("Front middle" was "Front" in the mock-up's file).

**The kit's place takes anyone (5.3): yes, the recommended form.** A guitar rig, a bass rig, a keyboard and a microphone each fit at `sm1`, with the other three places full, the stool included. Checked by the build's outline check (every spot of every place claimed at once, nothing inside anything) and by four low-res renders from the home camera (`build-art/rooms-a1/small/`, 1000 x 600, 16 samples, 7 to 9 s each): `a1Guitar` (a Les Paul on the stand, a generic 4x12 stack, the stool, a mic), `a1Bass` (a PJ bass and a generic 4x10 stack, the stool), `a1Keys` (the keyboard on its stand and a mic), `a1Mic` (a mic alone). Each reads as a player's place at the back of the room. The rig's amp stands behind the stand toward the back wall and hides nothing of the front places.

**Storage spots** (rooms-plan 11, 12). Slot 1 is the rack's front end, the end nearest the camera. `pos` is in metres, x across the room, y away from the camera.

| Spot | Solo room | Small room | Big room |
|---|---|---|---|
| `store.rack` (the frame) | right wall, (1.60, 3.00), turned 6 degrees toward the room | right wall toward the back, (2.52, 5.45), turned 15 degrees | the back-left corner, (-2.60, 7.62), running from the corner toward the riser, turned 60 degrees off the left wall's line |
| `store.rack1` to `store.rack<n>` | 5 slots | 7 slots | 9 slots |
| `store.wall<n>` (a keyboard) | `store.wall1`, left wall, (-1.65, 3.30), side-on | `store.wall1` (-2.65, 5.55) and `store.wall2` (-2.09, 5.55), left wall, side-on | `store.wall1`, against the back wall behind the riser's left end, (-1.52, 8.05), its front to the room |
| `store.cases` (cases and cymbal bag, one picture) | back-right corner, (1.55, 3.98) | back-right corner, (2.55, 6.50) | in front of the rack's left end, (-3.50, 7.30), the bag along the rack's front |
| Rack size | 0.81 m long, slots 0.168 m apart | 1.15 m, the same pitch | 1.48 m, the same pitch |

**Stools** (`<place>.stool`, rooms-plan 13), in the Solo and Small rooms only:

| Spot | Stands at | Turn |
|---|---|---|
| `solo.stool` | (-0.92, 2.83) | 20 |
| `sm1.stool` | (-0.97, 5.38) | 20 |
| `sm2.stool` | (-1.38, 3.87) | 20 |
| `sm3.stool` | (1.38, 3.87) | -20 |
| `sm4.stool` | (-1.52, 2.98) | 20 |

Each stool is checked against everything that can stand at the other places and what is live at its own.

**The Big room's storage area needs no new plate.** It stands on floor that is clear in the plate (behind Back left's place, left of the riser, in front of the back wall's slats and clear of the corner bass trap), and nothing in the room changes for it: no light is added or moved. It is drawn as layers over the plate, like every piece, with its own shadow layers. Checked by low-res renders from the catalogue's home camera (`views.home_a`) in `build-art/rooms-a1/study/`: the room empty but for a full storage area (nine instruments, a keyboard, the cases), and the owner's band of eight with the same storage, plus a view from above and a close view. In the empty room all three read: the rack's nine instruments sideways like books, the cases with the bag, the keyboard behind the riser's left end. With the band of eight, the rack still reads between Back left's bass and the kit; the cases are hidden behind Back left's 8x10 (the largest rig: a smaller amp shows them); the keyboard shows behind the kit's left side, partly behind the hi-hat and overhead stand. The outline check holds the rack, the keyboard, the cases and the bag clear of every spot of all eight places, of the walls and of the bass trap.

**Changes to the approved mock-ups' positions, found by the new wall check** (none visible at the home camera): the Small room's rack moved 0.10 m off the right wall and 0.15 m forward and its cases 0.10 m forward (the rack's back foot and a case reached a few centimetres into the wall); the Solo room's rack moved 0.05 m off the right wall and turned 6 degrees instead of 8, its back foot having reached 3.6 cm into the slats.

## 4. Where the chosen room is kept

**In the band's file: `stageRoom` on the root of `session.xml`.** It is already written there, already read at load, and already means "the room these stations belong to". From now on it is also the band's choice.

Why not elsewhere:

- **Not an app setting** (`stage-view.xml`, `studio.xml`). The room carries the limit, which is a fact about the band. A session copied to another computer, or put back from a backup, must come with its room.
- **Not per song.** A song is a Studio project; the Stage, the band and the mixes are not per song, and switching songs must never move the band.
- **Not per scene.** Where a player stands already belongs to the player and not the scene (owner, 2026-12-09). A scene goes on carrying `stageRoom` on its `Band`, as now, but only so its stations can be judged (7.4); recalling a scene never changes the room.

**What older files read as.**

| The file has | Opens in | What else happens |
|---|---|---|
| `stageRoom="woodroom-b"` (every band saved since 2026-12-10, the installed app's too) | The Big room | Nothing. The file is written back with the same attribute. A band that never changes room has, byte for byte, the attribute it had |
| No `stageRoom` (from before places) | The Big room | Today's migration: seated by the orders, `session.xml.before-stations` |
| `stageRoom="woodroom-a"`, or an id this build does not know (a later build's room) | The Big room | Today's rule for "another room": stations dropped, seated again, `session.xml.before-woodroom-b` |
| `stageRoom="small-a"` or `"solo-a"` | That room | Stations kept |
| No `session.xml` at all (a new band) | The Big room's rules until a room is chosen | The picker is shown (section 10). `roomNotChosen="1"` is written on the root if the band is saved before it is answered, and never otherwise |

**A build from before this one** (`v0.1.0`) that opens a session saved in the Small or Solo room sees a room it does not know: it seats everyone in the eight places, copies the file aside first and writes `woodroom-b`. Nobody and no sound is lost; the choice of room is, and the newer build then opens the band in the Big room. Accepted: it is what that build has always done with another room.

**No backup at a change of room.** The one-time copies are for a migration the user did not ask for. A move between rooms is asked for, changes only a picture, and can be taken back (7.5).

## 5. Places, generalised

### 5.1 One table per room, and no global one

`Source/StagePlaces.h`:

```cpp
struct Plan { String roomId, name; int most = 0; /* players the room holds; 0: no limit */ ... };   // the rest as today

const std::vector<Plan>& rooms();          // solo, small, big: smallest first
const Plan* room (const String& roomId);   // nullptr: not a room of this build
const Plan& bigRoom();                     // what an unknown or absent stageRoom reads as
```

`stage::plan()` goes. Everything that asked it is handed a `Plan`: the engine holds the band's (`const stage::Plan& Engine::room() const`), and the Stage, the test driver and `Catalogue::read` ask the engine or are given the table. The pure functions (`seat`, `check`, `move`, `firstFree`) already take a `Plan`.

`Station::takes` already lists kinds, so the Solo room's one place is `{ drum, stringed, keys, vocal }` with no new type. `Station::isRiser()` (takes a drummer and nothing else) stays true only for `d1`.

Each order of preference names every place that takes that kind (today's rule said "every floor place"). In the Small room the drummers' order is `sm1`; every other order ends with `sm1`.

### 5.2 The catalogue rule: "exactly the room's places"

`Catalogue::read (dir, error, Room::live, const Plan&)` holds a live catalogue against **the table it is read for**: as many places, ids and names in order, the five orders, a name tag's anchor for each, and (new) `stage.json`'s own `room` equal to the table's `roomId`. Anything else is refused and the Stage shows the plain room, as today. So "exactly eight" becomes "exactly this room's", and a Small room's pictures can never be drawn for the Big room's table.

The equipment room's reading is untouched: one place, `eq`, the same room for all three (decision 3).

Each table is copied into code from the art's file for that room (`art/stage/study.json`, and one each for the two new rooms). `Tests/stage_places.py` holds each pair together and holds that no place id is in two rooms.

### 5.3 The Small room's kit place takes anyone, and what that asks of seating

If `sm1` took a drummer only, a four-piece with no drummer (two guitars, bass, a singer) would show three players and one "Not in the room" in a room that says it holds four. So `sm1` takes anyone, non-drummers last. That leaves one case the present rule handles badly: three non-drummers and a fourth at `sm1`, one leaves, a drummer is added. The drummer finds `sm1` taken and is "Not in the room" while a floor place is free.

**One addition to `stage::seat`, step 2:** a player who finds no free place may take a place that takes them from a player who has a free place elsewhere; that player moves to their own first free place. The engine already says "*Ana* now stands at *Left*." whenever seating moves someone who was not moved on purpose.

- **It cannot fire in the Big room.** There the riser takes only a drummer and the floor only the others: whoever holds a place the newcomer needs has nowhere else to go. The Big room's table tests must pass unchanged, and a new case holds that they cannot differ.
- It cannot fire in the Solo room (one place).
- A drag in the Small room can now meet `Move::otherCannotSwap` (a guitarist dropped on a drummer at `sm1`: the drummer cannot stand on the floor). The enum has kept that answer "for a room where they could not"; the ux-designer checks the Stage has words for it.

**If the art cannot fit a guitar's rig, a keyboard and a microphone at the kit's place**, the fallback is `sm1` for a drummer only, with no change to seating: the room then shows at most three players who are not drummers, and the picker's suggestion (10.3) sends such a four-piece to the Big room. The Solo mock-up already draws all of those at one place, so the recommended form should be within reach. The stage-artist says which. **Answered by A1 (3.5): the recommended form. A rig, a keyboard and a microphone each fit at `sm1`.**

### 5.4 Ids never shared

`docs/architecture.md` 4.1 left a gap: place ids in a scene or in `members.xml` are not checked against the room they were saved in. Two things close it:

1. No id is in two rooms (the table in 3.4; held by the test).
2. `applyBandXml` drops the stations of a `Band` whose `stageRoom` is not the band's room, as `load` already does for the session. A saved player's place in `members.xml` stays a wish: an id the room does not have gives the order, as now.

## 6. The limit, in the engine

### 6.1 One door

Today a new player can arrive by five roads: the Gear sidebar's adding, the old Add player sheet, the phone's `addMember`, a saved player (`addSavedMember`, from the Mac's two menus and the phone's `addSaved`) and a scene. The limit is in the engine so that none of them can go round it:

```cpp
int  Engine::playerCount() const;                  // members with ownerId == 0
bool Engine::canAddPlayer() const;                 // room().most == 0 || playerCount() < room().most
const stage::Plan* Engine::biggerRoom() const;     // the smallest room that would hold one more; nullptr in the Big room
Member* Engine::addPlayer (InstrumentType, bool acoustic = false);   // nullptr, and nothing made, when the room is full
```

- `addPlayer` asks `canAddPlayer` **before anything is made**: no `Member`, no graph node, no slot. Refused means nothing happened.
- `addMember` stays as the maker of any `Member` and becomes private to the engine: `attach` uses it (an instrument is not a player and is never refused by the room), and `addPlayer` after its check.
- `addSavedMember` returns `nullptr` in a full room, before it reads the saved player. Its callers already handle `nullptr`.
- A scene: 7.4.
- **What counts:** players (`ownerId == 0`). Never instruments, microphones or audio sources: the one player of the Solo room can have a kit, three guitars, a keyboard and a microphone. The mixer's 23 slots are the only limit on those, as today.
- **A file that holds more players than its room** (only by a hand edit or a damaged file: no road in the app makes one) is opened as it is. Nobody is dropped, the room is not changed, those past the places are "Not in the room", and adding is refused. No repair code.

The engine gives numbers and answers, never sentences: the words are the Stage's and the phone page's, from the glossary.

### 6.2 The Big room has no limit

Today a ninth player is added, plays, hears and is recorded, and is "Not in the room"; from the ninth on a player also has "No mix of their own". The Stage was checked with bands of up to twelve. A limit of eight would take that away from a band that has it, for no gain: there is no bigger room to offer. So `most` is 0 for the Big room and every sentence about it stays as it is. The cost is two wordings for "more players than places": "the room is full" where there is a bigger room to go to, "Not in the room" where there is not. Point 3 for the owner.

## 7. Moving between rooms

### 7.1 The call

```cpp
enum class RoomMove { ok, same, unknownRoom, tooManyPlayers, recording };
struct RoomFit { RoomMove answer; int players = 0, most = 0; StringArray notSeated; };   // notSeated: names of players who would have no place there

RoomFit  Engine::canSetRoom (const String& roomId) const;   // changes nothing; the picker asks it for every card
RoomMove Engine::setRoom (const String& roomId);
const stage::Plan* Engine::suggestedRoom() const;           // the smallest room that holds the band with everyone seated; nullptr for an empty band
```

### 7.2 What a move does

1. Asks `canSetRoom`. Refused: nothing changes.
2. Notes the step for undo (7.5).
3. Sets the room, empties every player's `station`, and seats the band by the new room's orders, in the band's order. Seating's "now stands at" notices are held back for this one pass: everyone moved, on purpose.
4. Marks the band changed and sends a change message. **No `touch()`**, as for a move to another place: `updateMixer` reads nothing a room changes.

**What a player keeps: everything.** Instruments, plugins and their settings, inputs, outputs, levels, pans, mutes, sends, slot, mix, kept settings, pictures, amp looks. No graph node is added, removed or rewired, no gain or atomic the audio thread reads is stored again, and no plugin is handed anything. The only things that change are `stageRoom` and `station`, both of which are only a picture.

**Places are not carried from room to room.** The rooms have different places, so a move seats by the orders. Going Small, Big, Small does not bring back who stood where; a drag puts it right. Keeping a place per player per room was weighed and left out: more state in every band file, scene and saved player, for a picture.

### 7.3 Bigger and smaller

| Move | Answer |
|---|---|
| To a bigger room | Always `ok` outside a take |
| To a smaller room the band fits | `ok`. If kinds do not fit (two drummers into the Small room), the move is still made and one of them is "Not in the room", in grey, as today. `canSetRoom` names them beforehand so the picker can say it on the card |
| To a room that holds fewer players than the band has | `tooManyPlayers`, with both numbers. **The engine removes nobody.** The picker says "The Solo room holds one player. This band has 3." and the band removes players itself (Remove, with Keep a copy for later) |
| Any move while the band is recorded or counted in | `recording`: "Not while recording: press Stop first." |

Why refuse during a take, when a move to another place is allowed then: a room change makes the Stage let go of one catalogue and read another (a JSON read on the message thread, a new art thread, a plate decoded). None of it is measured against the audio thread while a take runs, and nothing is lost by waiting for Stop. It is also the one rule the rest of the Stage's picture choices already follow.

### 7.4 Scenes and saved players

- **A scene with more players than the room holds is refused whole**, at any time (not only during a take), before anything is touched: `Engine::sceneRefusedNow` gains the reason, and `recallScene` and `stepScene` already ask it first. Said: "This scene has 6 players. The Small room holds 4." with the one-click move beside it on the Mac (10.4). Never half a scene, and never a room changed by a recall. The Big room refuses none.
- A scene saved in another room is recalled as any other; its stations are dropped (5.4) and the players it brings in take the order.
- "Back to saved" is a recall and follows the same rule.
- A saved player is refused in a full room (6.1), with the same message and offer as Add player.

### 7.5 Undo

A room move is one step in the Stage's undo list (`moveUndo`), with the moves to another place and the picture steps: "Undo move to the Big room". The step holds the room before and every player's place before. It can be taken back while the band has the same players and still fits the earlier room, and not during a take. As with the list's other steps, only the most recent can be taken back.

## 8. The plain room, on any system

With no usable pictures the Stage shows the plain room, as today, for whichever room is chosen. The room still exists for the engine: its name, its limit, its seating. So:

- The picker, Change room, the limit, the full-room message and the one-click move all work, because none of them needs a picture (section 10 is words first).
- The plain room draws nobody at a place, so no storage area, no stool, no tags and no dragging are shown; seating still runs and is saved.
- The plain room's own title and line do not change with the room.

## 9. The phone

**Ownership: the room is the band's, chosen at the computer.** Like where a player stands, scenes and the audio device, no phone command sets it. A phone reads it, and is told why adding did nothing.

New in `/state`, at the top level, read-only (built by `Remote::describeBand` on the message thread, as the rest):

| Field | Meaning | From |
|---|---|---|
| `room.id` | The band's room: `solo-a`, `small-a`, `woodroom-b`. The ids in each player's `station` belong to this room | `Engine::room().roomId` |
| `room.name` | The Mac's words for it ("Small room") | `Plan::name` |
| `room.holds` | How many players it holds; 0: no limit | `Plan::most` |
| `room.players` | How many players the band has | `Engine::playerCount` |
| `room.full` | Adding a player would be refused now | `! Engine::canAddPlayer()` |
| `room.bigger` | `{ id, name }` of the room the Mac would offer; absent when there is none | `Engine::biggerRoom` |

Changed commands:

| `a` | Change |
|---|---|
| `addMember` | Does nothing while `room.full`. (It was "never refused because the room's places are full": that stays true of the Big room only.) No result is given, as before: the page reads `room.full` |
| `addSaved` | The same |
| `attach` | Unchanged: another instrument, microphone or source is never refused by the room |

- **What the page does** (mobile-app, words with the ux-designer): while `room.full`, its add-player entry is grey and says, for example, "The Small room holds 4 players. Move the band to the Big room on the computer." A tap does nothing more. This follows the pattern of `live` during a take: the server refuses silently and the page says why from `/state`.
- **Two phones adding at the same moment** with one place left: commands run in order on the message thread; the first adds, the second is refused, both read the answer at their next `/state`. The standing rule (the Mac is the truth, whole values, last write stays) needs nothing new.
- **Section 9 of the protocol** gains "the band's room" under desktop only.
- A page that does not know `room` ignores it. Nothing else in `/state` changes when the room does, except every `station` and `notInRoom`.
- Not added: the room's table of places (names for the ids). Nothing on the page would use it yet.

## 10. The start-up screen, and Change room

One component, the **picker**, used twice. It is drawn where the room's picture is, inside the Stage; it is not a window or a blocking sheet, so the menu bar, the tabs, Audio settings and the phones go on working around it.

### 10.1 When it shows

| Case | Shown? |
|---|---|
| A new band: no `session.xml`, nothing chosen yet (also a band whose saved file could not be read and started empty) | **Yes**, on the Stage, until a room is chosen. Until then the engine uses the Big room's rules, so a phone that adds a player meanwhile is not refused |
| Every launch | No. A band opens the app to play; a question each time for a choice that rarely changes is a cost at every rehearsal |
| A band that exists (the installed app's band, any friend's) at the first launch after the update | **No.** It is in the Big room, where it has always been. Point 2 for the owner |
| Change room, from the Stage | Yes: the same screen, with the band's room marked and a way back (Escape, "‹ Live room") |

The Stage has one visible home for it (the room's name on the Stage's toolbar or at a corner of the room: the ux-designer's choice) and a menu item. It is on the Stage because the Stage is where "who is in the band" lives (one home per setting).

### 10.2 What a card says

Words for a beginner; the ux-designer settles them and the beginner-advocate reads them. A proposal:

- Heading: "Choose a room for the band". Under it: "It sets the picture and how many players fit. You can change it later, and nobody loses their sound."
- Three cards, smallest first: the name, the card line of 3.1, and a button: **Choose** on first launch, **Move the band here** in Change room. The band's own room reads "The band is here" in place of a button.
- A card the band does not fit is grey and says why: "Holds one player. This band has 3." (`RoomMove::tooManyPlayers`).
- A card the band fits by number but not by kind says so in grey and stays choosable: "Ben would have no place here." (`RoomFit::notSeated`).
- During a take every card is grey: "Not while recording: press Stop first."

### 10.3 Suggested

`Engine::suggestedRoom`: the smallest room that holds the band's number **and** seats everyone. One player: Solo. Two to four: Small (Big, if their kinds do not fit the Small room's places). Five or more: Big. **An empty band: none**, because the app cannot know the band's size before anyone is added, and a guess would be a mark that means nothing. The mark is the word "Suggested" on that card ("Suggested for 3 players"). It never moves anything.

### 10.4 A full room, at Add player

Add player stays enabled in a full room (a dead button explains nothing). The adding screen ("What do they play?") shows, in place of the instrument choices:

"The Small room is full: it holds 4 players." **Move the band to the Big room** "Everyone keeps their instruments and sound. Only the picture changes."

The button is `Engine::setRoom (biggerRoom())`; the adding screen then goes on where it was. In the Solo room the offer is the Small room, and the sidebar's own "add an instrument" for the one player is unchanged and worth a line there ("To give Yash another instrument, open Yash's gear."). A saved player and a refused scene show the same sentence and button. The Big room never shows it.

### 10.5 Pictures on the cards

A card may show a small picture of its room: one file the stage-artist makes for each catalogue (`preview.jpg` in the catalogue's folder, a real render of the room with a band in it, a few hundred pixels wide). Read only if it is there. Where it is not (Windows until W6, a damaged install) the card is its words alone. **Never a drawn stand-in for a room.**

## 11. The storage area: the rules

### 11.1 What is stored

An instrument is **stored** when all of these hold:

- it belongs to a player of the band (the player's first instrument or one attached to them);
- it is a guitar (an acoustic too), a bass, a keyboard or a kit. Never a microphone (always live, drawn at the place) and never an audio source (never drawn);
- it is **on standby** (`Member::standby`): its player has another instrument live, or all of theirs off.

That is the whole test. It does not ask whether the player has a place: a player who is "Not in the room" still owns their guitars, and the band's storage is the band's. It does not ask the plugin, the input or whether a plugin failed: it is only a picture.

Not stored: a live instrument that its place cannot draw (in the Big room, a drummer's live guitar on the riser). It is in use, so it is not in storage; Gear's grey line for it stays as it is.

Because who is live cannot change during a take, the storage area does not change during a take.

### 11.2 Order

Player by player in the band's order (the order they were added: `Engine::members`), **not** the order they stand across the picture, so dragging a player to another place never reshuffles the rack. Within a player, their instruments in their own order.

### 11.3 Where each goes, and what overflows

| Stored | Goes | How many | Past that |
|---|---|---|---|
| Guitars and basses | The floor rack, slot 1 first | As many slots as the room's catalogue has (below) | The first ones in the order are drawn. The rest are not, and Gear says so on that instrument |
| A keyboard | Against the wall, on its stand | As many wall spots as the catalogue has; one is expected | The same |
| A kit | Drum cases with a cymbal bag, one picture whatever the kit's finish | One | The same |

- **Slots are the catalogue's**, not a number in the program: the rack has as many slots as `stage.json` has rack spots. Recommended to the stage-artist, room permitting: 5 in the Solo room, 7 in the Small room, 9 in the Big room (real floor racks come in those sizes). With two guitars each on standby, a band of four needs 8; overflow is then rare but possible.
- **The rack's frame is drawn only with an instrument on it.** An empty rack is gear nobody is using, which decision 3 rules out for the small rooms; the Big room follows the same rule so there is one.
- A stored instrument is drawn at full strength, not faded: it is put away, not a ghost.
- **Gear's line changes.** "Not shown in the live room: it is on standby. Only what is live is shown there." is no longer true of a stored instrument and goes for those. An overflowed one reads, for example, "Not shown in the live room: the rack is full." (the ux-designer's words; grey, never orange). With the plain room, or a catalogue with no storage spots, today's line stands.

### 11.4 The rule is a pure function

As the seating rules and the amp looks are: no `Engine`, no `Member`, no pictures, tested by table.

```cpp
namespace stage
{
struct Owned  { String player, instrument; enum What { stringed, keys, kit } what; bool standby; };   // in the order of 11.2
struct Space  { int rack = 0, wall = 0, cases = 0; };                                                  // from the catalogue; all 0: no storage
struct Stored { String instrument, spot; enum Why { shown, inUse, rackFull, wallFull, casesTaken, noStorage } why; };   // spot: "rack3", "wall1", "cases"; empty: not drawn

std::vector<Stored> store (const std::vector<Owned>&, Space);
}
```

The rooms' layout and the Gear sidebar both ask it, so the picture and the sentence cannot disagree.

### 11.5 Pointing and clicking (for the ux-designer's revision)

A stored instrument is a piece with its player and its instrument on it, so it has an outline and a hit mask like any other. Proposed: pointing at it outlines it and names it in the help line ("Yash's acoustic, on standby"); a click opens that player's Gear with that instrument chosen. **It does not go live from a click in the live room**: a stray click must not change who sounds. Making it live stays where it is, in Gear. Nothing in storage is dragged. The rack's frame, the cases' bag and the stool have no click of their own.

## 12. Storage in the catalogue

### 12.1 Spots

Storage is not a place: nobody is seated at it, and it is not in the table that is held against the app's. Its spots are ordinary entries in `stage.json`'s `spots` with `"station": "store"`:

| Spot id | Kind | Layers under it |
|---|---|---|
| `store.rack` | `rackframe` | One item, `rack`: beauty and shadow, no hit mask |
| `store.rack1` to `store.rack<N>` | `rack` | Every guitar and bass the app can ask for, as held at that slot (today six: `strat`, `lespaul`, `es335`, `acoustic`, `pbass`, `pjbass`): beauty, shadow, hit mask each |
| `store.wall1` (to `<K>`) | `wall` | The keyboard's item, on its stand, as it stands there |
| `store.cases` | `cases` | One item, `drum_cases`, the cymbal bag in the same picture |

- Each has its own far-to-near `order`, because a rack seen along a wall overlaps slot over slot. The rooms already cut an outline by whatever is nearer.
- Each instrument is rendered alone at its slot, as every piece is: no shadow of one neighbour on the next. The same trade as the loose pedals, accepted there.
- All optional. A catalogue with none of these spots has no storage area and is drawn exactly as today, which is how the Big room's present catalogue goes on working until its storage is rendered.
- `rack`, `drum_cases` and `stool` join `stage::everyItemAsked()`, which a test holds against `art/items.json`.

### 12.2 All or nothing

The standing rule: whatever a catalogue lacks is left out together with what would then end in the air.

- A rack instrument is drawn only if the frame's picture is there. No frame: no rack instruments.
- The frame is drawn only if at least one instrument is drawn on it.
- An instrument whose picture is missing at its slot leaves that slot empty; the others keep their slots (slots do not close up, or one missing file would move everybody).
- The keyboard and the cases are one picture each: there or not.

### 12.3 What a room without house gear is

For the Small and Solo catalogues the art's own check holds: no spot has a `house` item. The Big room keeps its house kit. One small oddity follows there and is accepted: a drummer who plays guitar for a song has their kit in cases while the room's own kit stands on the riser.

### 12.4 What the amp-looks rule gives the art

- **For storage: nothing.** `looks::rigOf` is not asked for a stored instrument. It is the instrument's own item (`stage::itemFor`) and nothing else: no amp, pedals, chain or leads. A place shows one amp, the live instrument's; that rule is unchanged.
- **For the places of the two new rooms: exactly what it gives a floor place today.** At every place that can hold a guitar or bass: the stand's six instruments, the sixteen generic stacks, the board spot's six chains, the six pedal spots with their four bodies, the eight lead pictures, and the catalogue's `pedals` block with that room's own tint numbers (`docs/room-pedals-plan.md`). The look-alike amps are section 19's question.
- `Source/Looks.h/.cpp` does not change.

## 13. The stool

- A spot at a place: `<place>.stool`, kind `stool`, one item `stool`, its own `order`.
- **Drawn when the place's stand shows a guitar or bass** (the live one; an acoustic with no amp too). Not for a keyboard, a kit (its throne is in the kit's picture) or a microphone alone.
- If the stool's picture is missing the instrument is still drawn: nothing ends in the air.
- **"In the small rooms" is the catalogue's doing.** The Small and Solo catalogues have stool spots; the Big room's has none. The code asks no room id.
- It carries the instrument it stands with, so pointing at it is pointing at the guitar; no click of its own.
- The artist's check holds that the stool collides with nothing that can stand at the same place at the same time: the player's microphone, the pedals, the amp. (The mock-up has it 0.62 m left of the stand and 0.28 m behind.)

## 14. Memory, load and size with three catalogues

**Memory does not grow.** The band is in one room, so one live catalogue is read and one live `Art` exists, beside the equipment room's: still two rooms, one decoded at a time, the same budget (180 MB at 2880 by 1398 at the highest point, level over visits). At a change of room the Stage lets go of the old `Art` (its thread ended, its mapped pictures unmapped) before it makes the new one. Nothing of the other two rooms is held, not even their `stage.json`.

- **What must be measured, once per new catalogue:** `Tests/stage_rooms.py` and `Tests/stage_still.py`. A smaller room has fewer pieces but they are nearer the camera, so each picture is larger; the plate is the same 6000 by 3600. No figure is promised here.
- **A change of room** costs one `stage.json` read on the message thread (the Big room's is 301 KB today) and a first picture (0.4 to 0.9 s measured for a room coming back from rest). At a click, never during a take.
- **Storage** adds a handful of small pieces to a picture. Inside the 24 MB layer cache by a wide margin.
- **On disk** the app grows. From today's figures (a floor place with its amps about 23 MB, a place without about 11, the kit 2.5, the plate and its smaller copy 38), a guess: the Solo room 60 to 70 MB, the Small room 110 to 130 MB, the Big room's storage 2 to 4 MB. So the pictures in the bundle go from 183 MB to about 360 to 390 MB. **Estimates, nothing rendered.** It matters at a release: `main` carries `Assets/stage`, and the download doubles.
- **In the build:** two more mirrored folders, `Resources/stage-small` and `Resources/stage-solo`, from `Assets/stage/small` and `Assets/stage/solo` (`cmake/mirror_folder.cmake`); the Big room keeps `Resources/stage`, so nothing that names it changes. `stage::artFolder` takes the room's id; a test copy names other folders with `LIVEROOM_STAGE_ART` (the Big room, as now), `LIVEROOM_SMALL_ART` and `LIVEROOM_SOLO_ART`; `LIVEROOM_NO_STAGE_ART` still asks for none of any.

## 15. Windows, and the plain room

Until W6 Windows shows the plain room in all three rooms, with its own words, and everything in sections 4 to 10 works there as on the Mac:

- The tables of places, the limit, `setRoom`, the scene rule and `/state`'s `room` are in `StagePlaces.cpp`, `Engine.cpp` and `Remote.cpp`, which every system builds.
- The picker is ordinary drawn interface with words; its cards have no pictures there (10.5).
- The storage rule (11.4) is pure and builds everywhere; nothing asks it for a picture while there are no pictures.
- **What the Windows session must do at its next merge:** `Source/win/StageArtWin.cpp` is a second body for `StageArt.h`, and this plan changes two signatures in that header (`Catalogue::read`, `artFolder`). The commit that changes them says so in its message, as the Windows rules ask for a shared file. Better still, the port plan's step S3 (the catalogue and the layouts split from the pictures, so every system builds them) lands first; then the copy on Windows shrinks instead of growing.
- W6 then has three live catalogues to show, not one. Its memory design is unchanged: one at a time.

## 16. The code, and who builds it

Per the routing in `.claude/CLAUDE.md`.

| Files | Who | What |
|---|---|---|
| `Source/StagePlaces.h/.cpp` | audio-engine; architect reviews | The three tables, `rooms()`, `room()`, `Plan::most` and `name`; the one addition to `seat` (5.3); the storage rule `stage::store` (11.4); the table tests grown for both |
| `Source/Engine.h/.cpp` | audio-engine; architect reviews (it edits the path that makes graph nodes: the review is that a refusal returns before anything is made) | `room()`, the stored room and `roomNotChosen`, load and save (section 4), `addPlayer`, `canAddPlayer`, `biggerRoom`, `playerCount`, `addSavedMember`'s refusal, `canSetRoom`, `setRoom`, `suggestedRoom`, the room step in `moveUndo`, `sceneRefusedNow`'s new reason, `applyBandXml` dropping another room's stations. `stage::plan()`'s callers in the engine handed the band's table |
| `Source/Remote.cpp`, `docs/protocol.md` | companion-sync | `room` in `/state`; `addMember` and `addSaved` through `addPlayer` and the saved player's refusal; the protocol's rows (section 9) |
| `Assets/remote.html` | mobile-app | The grey add-player entry and its sentence |
| `Source/StageArt.h/.cpp` (or `StageCatalogue.cpp` after S3) | ux-designer; architect reviews | `Catalogue::read` against a `Plan` and its `room` id; `artFolder` by room; the new spot kinds; `layout`: storage (asking `stage::store`) and the stool, all-or-nothing as 12.2 and 13 |
| `Source/MainComponent.*` (`RoomComponent`), `StageRoom.cpp`, `StagePanel.*`, `GearSidebar.*`, `PlayerScreen.*` | ux-designer | The live `Art` made again at a change of room; the picker; the room's home on the Stage and its menu item; the full-room message and button in adding, for a saved player and for a refused scene; pointing at and clicking storage; Gear's changed line; `stage::plan()`'s other callers |
| `Design/03-stage.md` (a new revision), a mock-up, `docs/glossary.md` | ux-designer; beginner-advocate reviews before anything is built | Every word of sections 3, 10 and 11.3; the picker's layout; 11.5 |
| `art/`, `Assets/stage/small`, `Assets/stage/solo`, `Assets/stage/catalogue` | stage-artist | The two rooms and their tables; the storage area in all three; the stool; `preview.jpg` for each; the art's checks (section 18) |
| `Tests/` | each builder its own; qa-tester the journeys | Section 18 |
| `docs/architecture.md` 4.1, 4.2, 8, 9, `docs/realtime-rules.md` (a line: nothing here), `docs/redesign-status.md` | architect | As each step lands |
| `Source/Looks.*`, anything of plugin-host's, the Studio | nobody | No change |

## 17. Steps and order

Per `.claude/CLAUDE.md` for a feature that spans areas: architect plans, ux-designer designs, beginner-advocate reviews, the owners build, qa-tester tests, beginner-advocate reads the built thing.

| Step | Who | What | Needs |
|---|---|---|---|
| **0** | the owner | Answers to section 23; approval of the two rooms' mock-ups (in hand with the stage-artist) | |
| **D1** | ux-designer, then beginner-advocate | The design: the picker, Change room, the full-room message, storage in the room and in Gear's words, the names. A mock-up | 0 |
| **A1** | stage-artist with the architect | The two rooms' tables fixed in the art's files: place ids of 3.4, who each takes, the orders, rack slots, wall spots, the stool, whether the kit's place can take a rig (5.3) | 0 |
| **E1** | audio-engine | The tables per room, no global table, the seating addition, `Engine::room()`. **No visible change:** the band is in the Big room and nothing can change that yet | A1 for the two new tables' contents (the Big room's part can start at once); cleanup step 6 first if it can be (section 19) |
| **E2** | audio-engine; architect reviews | The stored room, load and save, the limit, the moves, undo, the scene rule, the driver's words | E1; cleanup step 7 first (section 19) |
| **E3** | audio-engine | `stage::store` and its table test | Nothing; beside E1 |
| **P1** | companion-sync, then mobile-app | `/state` `room`, the two commands, `docs/protocol.md`, the page's sentence | E2 |
| **U1** | ux-designer; architect reviews | `Catalogue::read` and `artFolder` by room; `RoomComponent` follows the band's room. With no new catalogue in the app yet, the two new rooms are plain | E1; the port plan's S3 first if it can be |
| **A2** | stage-artist | A trial: the Solo room as a catalogue of its own with storage and the stool, enough for U2 to be tried against (`LIVEROOM_SOLO_ART`) | A1 |
| **U2** | ux-designer; architect reviews | `layout`: storage and the stool; pointing and clicking; Gear's line | E3, U1, A2 |
| **U3** | ux-designer | The picker, the room's home on the Stage, the full-room message and its button | D1 reviewed, E2 |
| **A3** | stage-artist | The full renders: Solo, Small, the Big room's storage area (and its plate again only if the storage does not fit the floor that is there), the three `preview.jpg`. Looked at for makers' names and logos: none | A2 agreed |
| **Q1** | qa-tester | Section 18's journeys. No audio-thread change, so no full round for this | U2, U3, A3, P1 |
| **B1** | beginner-advocate | The built thing, read once: a first launch, a full room, a move, the storage area | Q1 |
| **X1** | architect | The docs of section 16's last rows; `docs/product-direction.md` reworded at the owner's yes (section 20) | As each lands |
| **Deploy** | the owner's yes | | All of it |

- E1 to E3, P1 and U1 change nothing a person can see or reach: **no control is drawn before the engine backs it.** U3 is the first step with a control, and it comes after E2.
- **Finish before showing.** The owner is shown a test copy after A3, with all three rooms whole, not the trial. And nothing here is deployed before A3: on a Mac, a room without its pictures is a plain room that tells the band to install Live Room again.
- The art track (A1 to A3) runs beside the code from the start. It is the long one.

## 18. Tests

Each run once by its builder; names are proposals. All use made-up bands (`own_band`, `fixture_band`); none reads the band's data folder.

| Test | Who | Checks |
|---|---|---|
| `Tests/stage_places.py`, grown | audio-engine | The three tables against the art's three files; no place id in two rooms; each order names every place that takes its kind; the Big room's present cases unchanged, and a case that the seating addition never fires there; the Small room: four non-drummers all seated, a drummer arriving takes the kit's place and the player there moves, `otherCannotSwap` |
| New `Tests/room_choice.py` | audio-engine | A fixture with `woodroom-b`, with no `stageRoom` and with `woodroom-a` each open in the Big room, with today's backups and no others; a band that never changes room writes the attribute it had; `small-a` and `solo-a` come back after a quit; an unknown id reads as the Big room. The limit: `addPlayer` refused at 1 and at 4 with nothing made (member, node and slot counts unchanged), an instrument attached in a full Solo room, a saved player refused, none refused in the Big room at 9. Moves: bigger keeps every level, send, plugin, slot and mix (`/state` compared before and after, places apart); smaller refused with both numbers; refused with `pretendTake`; undo; a scene with too many players refused whole, at any time; a scene from another room recalled with its stations dropped. A new data folder: `roomNotChosen` |
| New `Tests/stage_store.py` | audio-engine (the table), ux-designer (the pieces) | The rule by table: order, standby only, a player not in the room, overflow of rack, wall and cases, no storage. Then a made-up catalogue through the driver's `pieces`: frame only with an instrument, no instruments without the frame, a missing picture leaves its slot empty, the stool with a guitar and not with a keyboard, a catalogue with no storage spots gives today's pieces exactly |
| New `Tests/phone_room.py` | companion-sync, mobile-app | `room` in `/state` for each room; `addMember` and `addSaved` do nothing when full and work when not; two at the same moment with one place left; `attach` in a full room; the page's sentence in WebKit at 390 and 320 wide |
| New `Tests/stage_picker.py` | ux-designer, then qa-tester | A new data folder shows the picker and a fixture band does not; a choice is kept; Suggested for one, three and six players and none for an empty band; a grey card and its words; Change room and the way back; the full-room message and its button, after which the adding goes on; the same with `LIVEROOM_NO_STAGE_ART` (words only, the plain room after). Pictures **looked at** |
| `Tests/stage_plain.py`, grown | ux-designer | The plain room in each of the three; a Small room's catalogue offered to the Big room is refused, and the other way |
| `Tests/stage_rooms.py`, `Tests/stage_still.py` | qa-tester | Once for each new catalogue: megabytes and milliseconds, against the standing budget; level over visits |
| The art's own checks | stage-artist | Per catalogue: its places are its table; no `house` item in Small and Solo; every rack slot has every instrument, with hit masks; nothing at one place collides with what can stand there with it (the stool included); storage collides with no place; truth renders of a full rack and of a place with its stool |
| `Tests/stage_leads.py`, `stage_live_instruments.py`, `stage_gear.py`, `one_home.py` | ux-designer | Unchanged in what they check, run once: the Big room and Gear as before |
| On the Windows desktop | the Windows session | `room_choice.py`, `phone_room.py` and `stage_picker.py` in its plain form, once, after its merge |

**One thing `Tests/lr.py` needs:** a test that starts a copy on an empty data folder would now find the picker over the Stage. The helpers that make a band write a `session.xml`, so they are not asked; whichever start with nothing must say which room they want (one helper, the qa-tester's). Which tests those are was not looked up.

The driver's words: `do engine rooms` is taken (the memory measurement). Proposed: `do engine room <id>` to move, `do engine roomfit <id>` to ask.

## 19. Collisions with other work

- **The Windows merge.** `origin/windows` edits `Engine.cpp` beside `pickSpot`, `MainComponent.cpp` and `CMakeLists.txt`'s platform lists, and carries its own body for `StageArt.h`. Merge `windows` into `devel` before E1 and U1 start; the commits that change `StageArt.h` say so for the Windows session (section 15).
- **Cleanup step 6** (the embed trial and the old Stage it keeps alive; waits for that same merge). The old Add player sheet calls `addMember`, `wouldStandAt` and `stage::plan()` in three places. Step 6 first means E1 and E2 have that many fewer callers to convert; the other order means converting code that is about to be deleted. Recommended: step 6 first.
- **Cleanup step 7** (`Member::pos`, `ampX`, `ampSide`, `x`, `y`, `pickSpot`, `updateBackline`, `placeAmp`; audio-engine's, for the release after `v0.1.0`). It edits `addMember`, `attach` and `touch()`: the same functions E2 edits for the limit. Same builder, so one after the other: step 7, then E2. If the owner holds step 7 back for release reasons, E2 goes first and step 7 is rebased by hand.
- **Amp looks, Phase 2** (the look-alike pictures leave the repository for a pack on the owner's Mac). Two things touch. Its pack is laid out for one live room and the equipment room; with three live rooms it needs a folder per room, and that plan's sections 11.2 and 11.5 must be read again for it. And the new rooms need look-alike pictures at all only for the owner's band (three players, who fit the Small room and would expect their own amps there): render the generic stacks first, which is what a release needs, and the look-alikes as a second batch that goes wherever Phase 2 then says. Either order of the two plans works; they must not edit `Catalogue::read` at the same time.
- **The room pedals** (`docs/room-pedals-plan.md`, built). The new catalogues carry its `pedals` block and six pedal spots per place, with their own tint numbers. Nothing in its code changes.
- **The port plan's S3** (`StageArt.cpp` split): before U1 if it can be (section 15).
- **The stage-artist's uncommitted mock-up files** (`art/solo_mockup.py`, `art/solo_room.py`, `art/stage/solo.json`): not touched by anything here. `solo.json`'s station is already `solo`, which 3.4 keeps.
- **Stage 5** (the phone page rebuilt): P1's sentence is small and goes into whichever page is current.
- **Files other sessions edit daily:** `Engine.cpp`, `Remote.cpp`, `StagePanel.cpp`, `CMakeLists.txt`. `git status` before each commit, own files only.

## 20. The line in `docs/product-direction.md`

Under "Out of scope" it reads: "More than one room or band." The owner meant physical rehearsal spaces. Proposed wording (not edited here; the owner's yes first):

> - More than one band on one computer, or one band spread over several rehearsal spaces or computers. (Choosing which room picture the band plays in, the Solo, Small or Big room, is not this: it is part of the Stage.)

The same words are in `.claude/CLAUDE.md` ("Out of scope, do not propose: ... more than one room"), which only the owner changes; it should say "more than one band or rehearsal space".

## 21. Threads and real time

Nothing here runs on, or is read by, the audio thread.

- The room's id, the tables, the limit and every `station` are message-thread values. No atomic, gain, node, connection, slot or send depends on them.
- A refused player is refused before a `Member` or a graph node exists. An accepted one goes through `addMember` exactly as today.
- `setRoom` calls neither `touch()` nor `updateMixer`, and is refused during a take and a count-in.
- A change of room ends one art thread and starts another (low priority, as now) and reads one JSON file on the message thread, at a click. Not on a timer, not during a take.
- The phone's `room` is built in `describeBand` on the message thread; HTTP threads serve the finished text, as for `station`.

`docs/realtime-rules.md` needs one line saying so when E2 lands. The architect's review of E2 is that the refusal comes before anything is made, and that `setRoom` stores nothing the audio thread reads.

## 22. Trade-offs, said plainly

- **A limit is new friction for a beginner**: for the first time Live Room says no to Add player. It is softened by saying why and offering the move in the same place, one click, with the promise that nobody's sound changes. It costs nothing in latency or stability.
- **Two wordings for "more players than places"**: "the room is full" in the Solo and Small rooms, "Not in the room" in the Big one. Simpler would be one, but one would either take the ninth player away from the Big room or let the Solo room hold a band.
- **Places are not remembered per room.** A band that tries a room and comes back is seated by the orders. Simpler files, at the cost of a drag or two.
- **The seating addition** makes "nobody is ever moved to make room" no longer strictly true in the Small room. The engine says who moved. The alternative shows three of a four-piece.
- **Existing bands are not asked** which room they want. They find Change room themselves, or never do. The alternative interrupts a rehearsal with a question.
- **The storage area follows standby exactly**, so a player with everything off has all their instruments on the rack and an empty place. True to the rule; it may look odd.
- **Rack overflow is silent in the room** and said only in Gear. A count on the rack ("+2") was weighed and left out: it is a control-like mark in a photograph.
- **The app's download roughly doubles.** That is the price of two more photographed rooms.
- **No memory cost** while playing, by construction: one live room at a time.

## 23. Points for the owner

**Answered by the owner, 2026-12-15: every recommendation below is accepted as written** (Big room, Small room, Solo room; the start-up screen only for a new band; no limit in the Big room; the kit's place takes anyone; stored gear of players not in the room still on the rack; a click opens Gear; no room change during a take; places not remembered per room; the larger download accepted; generic amps first; the out-of-scope line reworded, done in `docs/product-direction.md` and `.claude/CLAUDE.md`). The owner also asked that the rack hold guitars sideways, like books, as real racks do.

1. **The big room's name.** Big room, Large room or Hall? Recommended: **Big room**, with **Small room** and **Solo room**.
2. **Who sees the start-up screen.** Recommended: only a band that is new. Your own band stays in the Big room and nothing is asked at its next launch; Change room is on the Stage. Or should every existing band be asked once after the update?
3. **A ninth player in the Big room.** Recommended: as today, they are added and are "Not in the room"; the Big room is never "full". Or should it stop at eight?
4. **A four-piece with no drummer in the Small room.** Recommended: the place where a kit would stand takes anyone, so all four are in the picture (if the artist can fit a guitar's rig there). Otherwise that place is for a drummer only and such a band shows three. Yes to the first?
5. **Players with no place, in storage.** Recommended: a player who is "Not in the room" still has their spare guitars on the rack, since the rack is the band's. Or only players who have a place?
6. **A click on a stored guitar.** Recommended: it opens that player's Gear with the guitar chosen, and does not make it live. Or should a click make it live at once?
7. **Changing room during a take.** Recommended: not allowed ("press Stop first"). Yes?
8. **Remembering places per room.** Recommended: no; after a move everyone is placed by the room's own order and can be dragged. Yes?
9. **The download gets about twice as large** (an estimate: about 370 MB of pictures against 183 MB). Accept, or should the artist aim the two new rooms at a size?
10. **Your band's own amps in the Small room.** The Tone King, Nolly and Darkglass look-alikes would have to be rendered for the new rooms too, and they are the pictures that are to leave the repository. Recommended: generic amps first for everyone, your look-alikes as a second batch. Yes?
11. **The out-of-scope line.** Reword as in section 20, in `docs/product-direction.md` and `.claude/CLAUDE.md`. Yes?

## 24. Read, and not checked

**Read:** `.claude/CLAUDE.md`; `docs/architecture.md` (whole; 4.1, 4.2, 5, 8, 9, 10 closely), `docs/protocol.md` (whole), `docs/product-direction.md`, `docs/glossary.md`, `docs/redesign-status.md`, `docs/room-pedals-plan.md`; `docs/windows-port-plan.md` (the head, 2.3, the step table's S3 and W6 rows, by search); `docs/cleanup-old-stage.md` (section 5.4, steps 6 and 7, section 6's table); `docs/amp-looks-plan.md` (its head and the lines that name Phase 2, by search); `Design/03-stage.md` (revisions U, T3, T7, P4, P5, P7 to P9; the headings of the rest). `Source/StagePlaces.h` and the first half of `StagePlaces.cpp`; `Source/StageArt.h`; `Source/Looks.h`; in `Source/StageArt.cpp` `Catalogue::read` and the first half of `layout`; in `Source/Engine.h` and `Engine.cpp` the seating, moving, `addMember`, `attach`, the start of `addSavedMember` and `applyBandXml`, `touch`, the room's lines in `load` and `createBandXml`; in `Source/Remote.cpp` `addMember`, `attach` and `addSaved`; who calls `addMember`, `addSavedMember`, `stage::plan()` and `artFolder`, by search. `Source/win/StageArtWin.cpp`'s head, on `origin/windows`. The Big room's `stage.json` (its keys, stations, orders, spot kinds) and the catalogues' sizes on disk. The stage-artist's `art/stage/solo.json`, the head of `art/solo_room.py`, `build-art/handoff/solo-room/about.txt`; one mock-up picture (`3-guitar.png`) was looked at.

**Not checked:**

- Nothing was built or run. No test copy was started; port 8750 was not touched; the band's data folder was not read.
- `Source/StageRoom.cpp`, `Source/GearRoom.cpp`, `Source/Looks.cpp`, `Source/GearSidebar.cpp` and `Source/StagePanel.cpp` were not read beyond the lines a search showed. How the Stage finds a piece under the pointer, how `RoomComponent` could let go of its `Art` and make another, and what the Stage says for `Move::otherCannotSwap` are the ux-designer's to read. `Design/02-direction.md` was read by its headings only.
- That the seating addition cannot fire in the Big room is argued in 5.3 from who each place takes; the table test of E1 is what holds it.
- Whether a guitar's rig, a keyboard and a microphone fit at the Small room's kit place; how many rack slots fit each room; whether the Big room has clear floor for a storage area without a new plate; where the stool can stand at each place. All the stage-artist's.
- Every megabyte in section 14 for the new rooms is an estimate from the Big room's folders. Memory with the new catalogues is not measured.
- Which tests start a copy on an empty data folder and would meet the picker.
- Whether the menu bar has a fitting menu for Change room, and where on the Stage its visible home fits at 1240 wide.
- Whether `v0.1.0` really treats an unknown `stageRoom` as section 4 says was read from today's `Engine::load`, not from that tag.
- The owner's two later words on the mock-up (the rack must hold guitars as a real one does; no headphone box) reached this plan only as relayed; the artist's next pictures were not seen.
