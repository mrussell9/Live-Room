# Rooms: the room picker, Change room and a full room

> **Superseded (2026-12-17).** The rooms, the picker, Change room and the full room were removed with the rooms' pictures (`docs/stage-tabs-plan.md` steps c1 and c2); the Stage is the player tabs, `Design/10-player-tabs.md`. Kept as a record.

Design step D1 of `docs/rooms-plan.md` (ux-designer, 2026-12-16). The owner accepted every recommendation of that plan's section 23 on 2026-12-15, approved both new rooms' mock-ups on 2026-12-16 and said "build it". **Design only:** nothing in `Source/` changed.

Mock-up: `Design/mockups/rooms.html` (open it through a local server so its pictures load; `?only=<frame>` shows one frame alone). Frames: **a**, the first start with an empty band at 1240 x 760; **b**, the first start with three players at 1440 x 900; **c**, the room's plate (Change room's home) in the live room at 1240; **d**, Change room at 1240; **e**, Change room at 1440 with a player who would have no place; **f**, during a take; **g**, **g2**, **g3**, **g4**, a full room at Add player, after the move, the Solo room and a saved player; **h**, no room pictures; **i**, a refused scene; **j**, storage in Gear's words. The room pictures on the cards are stand-ins (the two approved mock-ups and an older Big room render). The app shows each catalogue's `preview.jpg`, and no picture where there is none.

Rules this follows: `Design/02-direction.md` (tokens, one home per setting, help line, state rules), `Design/03-stage.md` revisions U and T (the live room, Gear, Add player in the equipment room), `docs/glossary.md`. Every control here is backed by the plan's E2 (`Engine::room`, `canAddPlayer`, `biggerRoom`, `canSetRoom`, `setRoom`, `suggestedRoom`, the room step in `moveUndo`, `sceneRefusedNow`'s new reason) or E3 (`stage::store`). Nothing is drawn before those land (plan step U3 comes after E2).

The file number clashes with `Design/07-built-in-amp.md`. The coordinator named this file, so it is kept. Renumber it to 09 if the team wants unique numbers.

---

## R1. Names

| Room | Name on screen | Card line |
|---|---|---|
| `solo-a` | **Solo room** | "For one player, with all their instruments." |
| `small-a` | **Small room** | "For a band of up to 4 players." |
| `woodroom-b` | **Big room** | "For a band of any size. Eight players have a place in the picture." |

- Chosen as the plan proposed and the owner accepted: one plain word for the size.
- The Big room's line does not say "5 players or more". A trio may want the Big room, and a card that seems to turn them away would be wrong.
- **Live room** stays the name of the Stage's home view and its back button in all three rooms (plan 3.2). The room's own name appears only on the picker, the room's plate, the full-room page, the notice and the phone's sentence.
- Places in the new rooms (the names say where, never what for, as the eight do). They are taken from the approved Small room picture (`build-art/handoff/small-room/about.txt`):

| Place id | Name | Takes |
|---|---|---|
| `sm1` | **Back middle** | Anyone; a drummer first (the kit stands here) |
| `sm2` | **Front left** | Anyone but a drummer |
| `sm3` | **Front right** | Anyone but a drummer |
| `sm4` | **Front middle** | Anyone but a drummer |
| `solo` | **Middle** | Anyone |

  The stage-artist confirms these against the final table (A1). The Solo room's name is never seen moving ("now stands at"), because nobody can move there. It is in `/state` only.

## R2. The picker: one component, two uses

The plan's section 10. It is drawn **where the room's picture is**, between the Stage's toolbar and the band strip. It is not a window or a sheet. The toolbar, the band strip, the menus, the other tabs, Audio settings and the phones keep working around it.

### R2.1 When it shows

| Case | Shows as |
|---|---|
| A new band (no `session.xml`, or one that could not be read and started empty), until a room is chosen | **Choose a room** (frames a, b). No way back: there is no room to go back to. Clicking the Stage tab or Escape leaves it where it is |
| Change room, from the room's plate (R3) or **File > Change room…** | **Change room** (frames d, e, f), with **‹ Live room** in a 32 px header and Escape to leave with nothing changed |
| Every launch, or an existing band's first launch after the update | Never (plan 10.1; the owner's point 2) |
| A player's screen (Gear, Sound) | Not shown; Change room is reached from the live room. Choosing **File > Change room…** in a player's screen first goes back to the live room |

On the first start, **Add player** in the toolbar and in the empty band strip both work while the picker is up. Adding a player opens the equipment room as always (T7). **Done** comes back to the picker, which now has a suggestion (frame b). This is the path for "Not sure?".

### R2.2 Layout

- The ground is `--lr-bg-1`, with no room picture behind it: on the first start there is none to show, and in Change room the cards show the rooms.
- Centred block: heading (14 px, 600, `text-1`), one line under it (`text-2`), the three cards in a row, smallest room first, and on the first start with an empty band one hint (`text-3`, 12 px).
- **Cards** have 16 px gaps and are each at most 360 wide at 1240 and 400 at 1440. A card is never under 280: below that the row scrolls sideways, which only happens in a window narrower than the 1240 minimum. The card has `bg-2`, a 1 px `--lr-line` outline and a 3 px radius (it floats over the room's place, like a popover's corner). On hover it turns `bg-3`.
- **On a card,** from the top:
  1. The room's picture (its `preview.jpg`), 5:3. If the window is too short for the block, the pictures shrink first. Below 110 px high they are left out, so the words always fit: 1240 x 660 is the smallest case.
  2. A 16 px mark line: **Suggested for 3 players** (R2.4) or **The band is here** (R2.5). Otherwise the line is empty, so the names line up.
  3. The name (14 px, 600).
  4. The card line (R1).
  5. At most one grey line saying why (R2.6, R2.7).
  6. The button, at the foot: **Choose** on the first start, **Move the band here** in Change room. The suggested card's button is the default button (`--lr-lit`, Return). The others are ordinary buttons.
- **The whole card is the button.** A click anywhere on it does what its button does. A grey card and the band's own card do nothing when clicked.

### R2.3 Words

| | First start | Change room |
|---|---|---|
| Header (32 px, `bg-2`) | none | **‹ Live room** (flat) · **Change room** (14, 600) |
| Heading | **Choose a room for the band** | **Move the band to another room** |
| Line | "The room is the picture of where the band plays, and how many players it holds. It does not change how anyone sounds. You can change it later." | "Nobody sounds any different: everyone keeps their instruments, sound and mixes, and songs and takes are not touched. Each player gets a place in the new room; drag them to change it." |
| Hint (empty band only) | "Not sure? Add your players first, and the room that fits them is marked Suggested." (beginner-advocate, U3: "below" pointed two ways) | none |
| During a take | (cannot happen: a new band has no players to record) | The line becomes "Not while recording: press Stop first." with a red dot before it, and every card is grey |

### R2.4 Suggested

From `Engine::suggestedRoom()`: the smallest room that holds the band's number and seats everyone. There is no suggestion for an empty band (plan 10.3).

- The mark: **Suggested for 3 players** (singular "for 1 player"). It has a small lit dot before it (as "The band is here"; built 2026-12-16: an arrow read as something that opens, beginner-advocate), in `text-1` and weight 600. No colour: red, yellow, blue and green are kept for their meanings, and `--lr-sel` would read as selected.
- That card's button is the default (Return) and the card has the keyboard focus when the picker opens.
- In Change room, if the band is already in the suggested room, only **The band is here** shows. If it is not (for example a trio in the Big room), the Small room card carries **Fits 3 players best**, not "Suggested", so it does not read as "you are in the wrong room". It never moves anything by itself.

### R2.5 The band's room (Change room only)

- The card has a 2 px `--lr-lit` line along its top edge (the same sign as the current tab), and **The band is here** with a lit dot.
- It has no button and does nothing when clicked.
- Its help line: "**Small room.** The band is here."

### R2.6 A room the band does not fit (`RoomMove::tooManyPlayers`)

- The card is grey: picture at 35 % and desaturated, name and line in `text-off`, no button. The why line is in `text-2`, so it is the readable thing on the card.
  - Solo room: "Holds one player. The band has 3, 2 too many."
  - Small room: "Holds 4 players. The band has 6, 2 too many."
- The engine removes nobody, and the picker does not offer to. A band that wants the smaller room removes players in their Gear (Remove, with Keep a copy for later). Help line: "**Solo room.** Holds one player. The band has 3. To move here, the band needs fewer players."
- On the first start the same rule applies: a band that a phone has already filled with 3 players sees the Solo room grey (frame b).

### R2.7 A room the band fits by number, not by kind (`RoomFit::notSeated`)

The card stays choosable, with the grey line naming each player (frame e). The reason comes from the room's places, by the player's kind:

| Room | Line |
|---|---|
| Small room, a second drummer | "Ben would not be in the picture: the Small room has one place for a kit. Ben still plays, hears and records as normal." |
| Big room, a second drummer | "Ben would not be in the picture: the Big room has one drum riser. Ben still plays, hears and records as normal." |
| Big room, an eighth non-drummer or more | "Sam would not be in the picture: the Big room's seven floor places would be taken. Sam still plays, hears and records as normal." |
| Two or more names | "Ben and Sam would not be in the picture: …" (the reason of the first, then "They still play, hear and record as normal.") |

After the move these players are **Not in the room**, as today, in grey. Their line in the band strip gains the Small room's wording: "Not in the room: the place for a kit is taken." (the Big room keeps "the drum riser is taken." and "every place is taken.").

### R2.8 Choosing, and the move

1. A click, or Return on the focused card. On the first start the engine stores the room and drops `roomNotChosen`. In Change room it runs `Engine::setRoom`.
2. The chosen card's button reads **Moving…** (lit, not clickable) until the new room's first picture is ready (plan 14: 0.4 to 0.9 s). The old room is not shown again in between. If the pictures cannot be read, the plain room follows (R8).
3. The live room shows the new room, everyone seated by its orders. "Now stands at" notices are held back (plan 7.2).
4. The message at the right of the help line: "The band moved to the Big room. Cmd Z: undo". On the first start it reads "The band is in the Small room. Change it from the room's name, top left." and stays until the next click (the band is plugging in cables at that moment).
5. **Edit > Undo move to the Big room** (Cmd Z) takes it back while the band has the same players and still fits the earlier room, and not during a take (plan 7.5). Otherwise the item reads **Can't undo the move** and is disabled. Its help: "The band has changed since the move."

### R2.9 Keys and VoiceOver

- Left / Right (and Tab) move the focus between cards, skipping grey ones. Return or Space chooses the focused card. Escape leaves Change room (only Change room). 1, 2 and 3 are not used: they belong to the Mixes tab's player mixes.
- VoiceOver: the picker is a group named by its heading. Each card is one button, read as its mark, name, line, why and action: "Suggested for 3 players. Small room. For a band of up to 4 players. Choose." A grey card is read as dimmed with its why line.

## R3. Change room's home on the Stage: the room's plate

**A plate at the top left of the live room, over the picture** (frame c). It is not in the toolbar.

Why not the toolbar:
- At 1240 the Stage's toolbar uses about 1150 of its 1224 px (`StagePanel::layoutToolbar`: Add player, the scene group, click, tempo, signature, Tap, beat lights, then Record take's 334). A 110 px room control would push out the beat lights.
- While the needs sign shows beside Record take, it would also push out **Add player**'s words, the most important thing on the toolbar for a beginner.
- The room is changed seldom, and its plate belongs to the picture it names. The plan allowed "the Stage's toolbar or a corner of the room".

The plate:
- It is 24 px high, 12 px in from the room's left edge and 10 px from its top. It is drawn like a name tag: `rgba(34,34,34,.92)`, a 1 px `--lr-line` outline and a 2 px radius.
- It has two parts, and the whole plate is one button:
  - left: the room's name (600, `text-1`) and its count (`text-3`);
  - right, after a 1 px divider: **Change room…** in `text-1` (the ellipsis: it opens a choice, and it stops "Change room" reading as a noun), lighting `bg-5` on hover. This visible verb is there because a beginner does not click a label.
- The count says how full the room is, so a player knows before Add player:

| Band | Count |
|---|---|
| Empty | "no players yet" |
| Solo room, 1 | "1 player, full" |
| Small room, 3 | "3 of 4 players" |
| Small room, 4 | "4 of 4 players, full" |
| Big room, 6 | "6 players" |
| Big room, 9 | "9 players, 8 in the picture" |

- Help line on hover: "**Small room.** Holds up to 4 players, and the band has 3. · Click: change room · File menu: Change room…". The Big room's help: "**Big room.** Holds a band of any size; eight players have a place in the picture. · Click: change room".
- **During a take:** the plate stays and shows the count. **Change room…** turns `text-off`, a click does nothing, and the help line reads "**Change room.** Not while recording: press Stop first."
- **Only in the live room.** It is never in a player's screen, the equipment room or the plugin. It is not shown while a player is dragged, so it cannot be taken for a place.
- **The notice over the room** (the take warning, a refused scene) is centred in the room's width. If the notice would reach the plate, it is centred in the space right of the plate instead, and wraps to two lines by its existing rule.
- **Menu:** **File > Change room…** goes under Add player… and Saved players, with no key, since it is seldom used. It is disabled during a take. Windows puts it in File too. VoiceOver reads the plate as "Small room, 3 of 4 players. Change room. Button."

## R4. A full room, at Add player (plan 10.4; frames g to g4)

**Add player stays enabled.** It is grey only during a take, as today. A full room is said in the place where the band adds someone: the sidebar's adding page in the equipment room (T7). When `canAddPlayer()` is false, that page shows the following in place of "What do they play?", its tiles and Saved players. The equipment room's front stays empty, and the header stays **Add player** with **Cancel**.

### The Small room is full

> **The Small room is full**
> It holds 4 players, and the band has 4.
> Does someone already in the band also sing or play something else? Don't add them again: give them another instrument in their gear. **Mason's gear** · **Yash's gear** · **John's gear** · **Ana's gear** (links: each opens that player's Gear)
> ---
> [ **Move the band to the Big room** ] (default, the full width, Return)
> Nobody sounds any different: everyone keeps their instruments, sound and mixes, and songs and takes are not touched. Then you add the new player here.

### The Solo room

> **The Solo room is for one player**
> Yash plays here.
> Does Yash also sing or play something else? Don't add Yash again: open **Yash's gear** and add another instrument or a microphone there. (a link: opens Yash's Gear)
> ---
> [ **Move the band to the Small room** ]
> Nobody sounds any different: Yash keeps every instrument, sound and mix, and songs and takes are not touched. Then you add the new player here.

### Button help

"**Move the band to the Big room.** Holds a band of any size. Only the picture and where everyone stands change. · Click or Return"

### After the click

- The page goes on to "What do they play?" (frame g2), with one grey line above it until the next click: "The band is in the Big room now."
- The help line's message: "The band moved to the Big room. Cmd Z: undo".
- If the player is then not added (Cancel), the band stays in the Big room; Cmd Z takes it back.

### A saved player

This covers **File > Saved players > Sam** and a phone's `addSaved` arriving at the Mac. From the menu, Add player opens with the same page, and the text and button name the player (frame g4):

- "It holds 4 players, and the band has 4. To add Sam, move the band to a bigger room."
- Button: **Move the band to the Big room**. Its line: "Nobody sounds any different, and songs and takes are not touched. Then Sam is added back with their instruments, sound and mix." (beginner-advocate, U3: "as saved" was unclear)

The click runs `setRoom (biggerRoom())` and then `addSavedMember`, as one step for the person. Undo (U3, from what the engine backs): adding a player is not an undo step, and once Sam is in, the band has changed since the move, so **Edit > Undo** reads **Can't undo the move** (R2.8). To go back, the band removes Sam (Remove, with Keep a copy for later) and uses Change room.

### Not for a full room

- **The Big room** never shows this page (no limit, plan 6.2). A ninth player is "Not in the room", as today.
- **Attaching an instrument** (+ Add instrument or microphone) is never refused by the room, so it never shows this page.

## R5. A scene with more players than the room holds (frame i)

`recallScene` refuses it whole and puts the reason in the Stage's existing notice over the room. The notice gains one button, for this case only, and while it carries the button it stays until the next click or scene change (not 8 s: a band mid-set must not lose it):

> ● Can't switch to Harbour lights: it was saved with 5 players, and the Small room holds 4. [ **Move the band to the Big room** ]

- The click moves the band and then recalls the scene. The button's help: "**Move the band to the Big room.** Then Harbour lights is recalled. · Click".
- Page Down, the setlist's rows and **Back to saved** all lead to the same notice. Nothing of the scene is applied before the click.
- A phone whose scene recall is refused shows: "Can't switch to Harbour lights: it was saved with 5 players, and the Small room holds 4. Move the band to the Big room on the computer." (mobile-app, from the engine's refusal words.)
- The Solo room says "Can't switch to Harbour lights: it was saved with 3 players, and the Solo room holds one player." and offers the Small room if the scene has up to 4 players, else the Big room. The button always names the smallest room that holds the scene.

## R6. Dragging and places in the Small room

These are the words `Move::wrongKind` and `Move::otherCannotSwap` need where the riser's words would be wrong (plan 5.3). Live Room has no "riser" in the Small room. Its kit's place is **Back middle**.

| Case | Words (help line while dragging, and the refused drop) |
|---|---|
| A drummer dropped on a floor place | "Back middle is the only place for a kit in the Small room." |
| A guitarist dropped on Back middle, where a drummer stands | "Mason plays drums, and Back middle is the only place for a kit." |
| A free Back middle's pill | **Add a player here**; help: "Anyone can stand here. It is the place for a kit, so a drummer comes first." |
| A free front place's pill | **Add a player here**; help: "Anyone but a drummer can stand here." |
| A drummer arriving takes Back middle from a non-drummer (the seating addition) | The engine's existing notice: "Yash now stands at Front middle." Seating is not an undo step, so it offers no Cmd Z (U3: the words follow what the engine does) |
| The Solo room's place | No pills once the player is in, and nothing to drag to. With an empty band: **Add a player here**; help: "One player plays here, with all their instruments." |

The Big room's words are unchanged.

## R7. The storage area, in words (plan 11.3 and 11.5; frame j)

The storage area is a design word only. On screen there are three concrete places: **the rack**, **against the wall**, **in its cases**.

### Gear: the grey line under the chosen instrument's row

This replaces "Not shown in the live room: it is on standby. Only what is live is shown there." for stored instruments only.

| `stage::Stored::Why` | Guitar, acoustic or bass | Keyboard | Kit |
|---|---|---|---|
| `shown` | "Put away on the guitar rack in the live room." | "Put away against the wall in the live room." | "Packed in its cases in the live room." |
| `rackFull` / `wallFull` / `casesTaken` | "Not shown in the live room: the guitar rack is full. It plays as normal when it is live." | "Not shown in the live room: there is no room left against the wall. It plays as normal when it is live." | "Not shown in the live room: another kit is already packed there. It plays as normal when it is live." |
| `noStorage` (the plain room; a catalogue with no storage yet) | today's line: "Not shown in the live room: it is on standby. Only what is live is shown there." | the same | the same |
| `inUse` | today's lines, unchanged | | |

- All of these are grey, never orange: nothing is wrong.
- "Guitar rack", not "rack": to a musician a bare "rack" is an effects rack.

### In the live room

- **Pointing** at a stored instrument outlines it (U1's rule: only where it is seen). The help line says, by kind:
  - "**Yash's acoustic,** on the guitar rack, on standby. · Click: Yash's gear"
  - "**Ana's keyboard,** against the wall, on standby. · Click: Ana's gear"
  - "**Mason's kit,** in its cases, on standby. · Click: Mason's gear"
- **A click** opens that player's Gear with that instrument chosen. It does not go live (owner's point 6). Making it live stays a click on **Make live**.
- **A double-click** does the same as a click (no plugin opens: it is on standby).
- Nothing in storage is dragged. The rack's frame, the cymbal bag and a stool have no click and no help of their own; a stool carries its guitar's help.
- During a take, pointing and clicking work as above, and Gear's Make live is grey as today.

## R8. The plain room (frame h)

- With no room pictures (Windows until W6, a damaged install) the picker is its words alone. The cards have no picture and are 300 wide, and nothing is drawn in a picture's place.
- The room's plate stands at the plain room's top left as everywhere.
- The plain room's own title and line do not change with the room (plan 8). The full-room page, the notice and Change room work the same.

## R9. The phone (plan 9; for mobile-app)

Words only; mobile-app owns the look. While `room.full` is true, the page's add-player entry is grey and says:

- Small room: "The Small room holds 4 players. To add another, move the band to the Big room on the computer (the room's name, top left of the live room)."
- Solo room: "The Solo room holds one player. To add another, move the band to the Small room on the computer (the room's name, top left of the live room)."

While no room has been chosen yet, the page works as normal (the Big room's rules: nothing is refused).

The sentence always names the room in full ("the Small room"), never "this room": on the phone "room" also means the band's Live Room on the Wi-Fi (plan 3.3). Add saved player is grey with the same sentence. Adding an instrument is never grey for this.

## R10. States, together

| State | Picker | Plate | Add player | Full page | Undo move |
|---|---|---|---|---|---|
| New band, no room chosen | Shown (first start) | Not shown (no live room yet) | Works | Never (Big room's rules meanwhile) | none |
| New band, no room chosen, players added from phones | Shown, with a suggestion. **Record take works** (toolbar, R key, phones): the picker blocks nothing; the room is only a picture | | | | |
| Ordinary | On request | Shown | Works | When full | While the band is unchanged |
| Recording or count-in | Every card grey, "Not while recording: press Stop first." | Change room grey | Grey (as today) | Not reached | Disabled |
| Plain room | Words only | Shown | Works | Works | Works |
| A player's screen open | Closed: going to Change room goes to the live room first | Hidden | Works | Works | Works |
| Phone adds a player while the picker is open | The suggestion and grey cards update at once | | | | |
| Phone adds the last player while the Mac's full page is not open | | Count updates | Next press shows the full page | | |

## R11. New words, proposed for `docs/glossary.md`

Proposed here, not written into the glossary. They are added at the build (U3), after the beginner-advocate's read.

| Use | Means | Do not use |
|---|---|---|
| **Room** (Solo room, Small room, Big room) | The picture the band plays in, and how many players it holds. It never changes the sound. The band's choice, kept with the band. **Solo room**: one player. **Small room**: up to 4 players. **Big room**: any number, eight in the picture. Always named in full, never "this room" (on the phone "room" is also the band's Live Room on the Wi-Fi) | Hall, Large room, Main room, venue, space, stage; "live room" for one of the three (Live room is the view) |
| **Choose a room for the band** | The picker on a new band's first start | Welcome, setup wizard |
| **Change room…** | The same picker later: from the room's plate at the live room's top left, or File > Change room… | Switch room, room settings |
| **Move the band to the Big room** | The one-click move, on Change room's cards (**Move the band here**), on the full page and in a refused scene's notice. Nobody sounds any different; songs and takes are not touched; places are set again. Undo: **Undo move to the Big room** | Upgrade, resize, migrate |
| **Suggested for 3 players**, **Fits 3 players best** | The mark on the smallest room that holds and seats the band: "Suggested" on the first start, "Fits … best" on Change room. Never moves anything | Recommended, auto |
| **The band is here** | The band's own room on Change room | Current, selected |
| **full** | A room that cannot take another player: "The Small room is full", "4 of 4 players, full". Only the Solo and Small rooms; the Big room is never full, and its extra players are **Not in the room** | at capacity, limit reached |
| **The guitar rack**, **against the wall**, **in its cases** | Where a player's instruments on standby are put away in the live room: guitars and basses on the guitar rack, a keyboard against the wall, a kit in its cases. "Put away on the guitar rack in the live room." / "Not shown in the live room: the guitar rack is full. It plays as normal when it is live." | storage, store, inventory, spare gear, a bare "rack" (an effects rack to musicians) |
| **Back middle**, **Front left**, **Front right**, **Front middle** | The Small room's four places (Back middle is where a kit stands). The Solo room's one place is **Middle** | the kit place, slot |

Changed:

- **Not in the room**: add "In the Small room: 'Not in the room: the place for a kit is taken.' The Solo and Small rooms are full before anyone is not in the room by number."
- **Not shown in the live room**: add the storage lines of R7.

## R12. Not drawn, and why

- **No count on the rack** ("+2"): plan 22, a control-like mark in a photograph.
- **No room choice on the phone:** the band's room is set at the computer (plan 9).
- **No "Not now" on the first start:** a room is one click, a band cannot play in no room, and the picker leaves Add player working for the undecided.
- **No offer to remove players** on a grey card: removing a player is Gear's, with its own confirm.
- **No warning that the move changes places:** the move's line says it, and a drag puts it right.

## R13. The beginner-advocate's review (2026-12-16), and what came of it

Read from the spec and the mock-up's words (not its pictures).

**Taken:**
1. Nothing said the room leaves the sound alone ("room" reads as reverb to a guitarist). The first-start line now says "It does not change how anyone sounds."; every move line begins "Nobody sounds any different".
2. The player-against-instrument paragraph is now above the move button, with a link to each player's gear.
3. "Rack" reads as an effects rack: now **guitar rack** everywhere.
4. "Not shown… the guitar rack is full" sounded like a lost instrument: it now ends "It plays as normal when it is live."
5. The refused scene: "Can't switch to Harbour lights: …"; the notice stays until the next click or scene change while it carries the button; the phone gets the same sentence.
6. The plate's **Change room…** has an ellipsis; the first-start message stays until the next click.
8. The grey card says how far off the band is: "The band has 3, 2 too many."
9. The phone's sentence says where on the computer.
10. **Fits 3 players best** in Change room, so a band not in the suggested room is not told it is in the wrong one.
- Missing, now said: songs and takes are not touched by a move; a phone works as normal before a room is chosen; Record take works while the first-start picker is up.

**Not taken:**
- 7, dropping "in the live room" from Gear's storage lines. Gear's own picture is the equipment room, which has its own racks of scenery; without "in the live room" a player would look for the guitar there. The phrase is the glossary's, and the existing line "Not shown in the live room" already uses it.
- 6, moving the plate: the advocate's worry that the top left is overlooked is answered by the first-start message, which points at it until the next click, and by File > Change room…. Not moved into the toolbar, for R3's reasons.
- 2's "click their name below" (the band strip): a player's gear link on the page is one click and needs no pointing elsewhere.

## R13.1 Settled by the owner

1. The room's plate at the live room's top left is Change room's home (owner, 2026-12-16), with File > Change room… beside it. No toolbar button.

## R13.2 As built (U3, 2026-12-16)

- Built: the picker (first start and Change room), the room's plate, **File > Change room...**, the full-room page (a new player and a saved one), the refused scene's notice and its button, **Can't undo the move**, the Small room's words of R2.7 and R6. `Tests/stage_picker.py`.
- Not built here: the storage words of R7 and pointing at stored gear (U2, after the stage-artist's trial catalogue); the phone's words of R9 (P1).
- R4 and R6 were corrected to what the engine does (no undo step for adding a player or for seating).
- The cards have no pictures yet: no catalogue has a `preview.jpg`, so every card is its words alone and 300 wide (R8) until A3 adds them.

## R13.3 As built (U2, 2026-12-16)

- Built against the stage-artist's Solo room trial catalogue (A2, `LIVEROOM_SOLO_ART`): stored guitars and basses on the rack (slot 1 first, the frame only with an instrument on it), a keyboard against the wall, a kit in its cases, the stool beside the live guitar or bass. `Engine::ownedForStorage` hands `stage::store` the band's instruments; `stage::storedIn` is asked by the layout and by Gear's line, so the two agree.
- Gear's lines are R7's table. Pointing: "Yash's acoustic," / "on the guitar rack, on standby. · Click: Yash's gear", the stored piece alone outlined. A click opens their Gear with it chosen and changes nothing live; no drag, no plugin on a double-click.
- Not built: storage for the keyboard focus and VoiceOver (the stored pieces are not in the room's accessible elements yet); the right-click menu on a stored instrument is the player's menu as on any of their gear. The Small and Big rooms show storage once their catalogues have store spots (A3); the Big room's present catalogue has none and draws as before.

## R14. What others must provide

| Who | What |
|---|---|
| audio-engine (E2) | Everything named at the head. Also `RoomFit::notSeated` with each player's kind, so R2.7's reason can be chosen; and the scene's player count and the smallest room that holds it, for R5 |
| audio-engine (E3) | `stage::store`'s `Why` per instrument, read by Gear (R7) |
| stage-artist (A1, A3) | The place names of R1 checked against the final tables; each catalogue's `preview.jpg`, 5:3, about 800 x 480, with a band in it |
| companion-sync, mobile-app (P1) | R9 |
| ux-designer (U2, U3) | The picker, the plate, the full page, the notice's button, the Gear lines, the drag words, File > Change room…, `Tests/stage_picker.py` (plan 18), with pictures looked at |

## R15. Checked, and not checked

**Checked:**

- The mock-up was looked at in the browser pane, frame by frame. Frames a and c to j were seen at their own sizes, 1240 x 760 (j at 1240 x 420); frames b, e and i at 1440 x 900.
- Every card's words fit at 360 and 400 wide, and the plate's text is legible over the Small room's picture.
- The toolbar widths at 1240 were taken from `StagePanel::layoutToolbar` and `RecordBandControl::width` (326) by reading the code, not by running it.

**Not checked:**

- Nothing was built or run. No test copy was started.
- The plate over the final Big room's picture, and its distance from the Big room's top-left name tags. Its place may need one move once the Big room's storage is rendered.
- The picker at 1240 x 660, the smallest window. The picture-shrink rule (R2.2) is written but not drawn.
- How a long notice and the plate share the width at 1240 was reasoned, not drawn.
- The equipment room in frames g to g4 is a dark stand-in.
- The name tags in frame c are placed by eye.
- The phone's look (R9).
