# Amp looks for any plugin, in two phases: the plan

Written by the architect on 2026-12-14, from the owner's decisions of that day, and cut into two phases the same day (the owner: "Yes, two phases"). **Plan only.** Nothing in `Source/`, `Assets/`, `Tests/` or `art/` was changed, nothing was built, no test copy was started, nothing was committed. Section 18 says what was read and what was not checked.

Words used here: a **look** is which picture stands for an amp in the rooms (a head and a cab). A **generic** look is one of Live Room's own unbranded pictures, made for Neural Amp Modeler: heads `plain`, `bright`, `dark`, `bass`; cabs `1x12`, `2x12`, `4x12`, `4x10`; item `nam_<head>_<cab>`. A **look-alike** is one of the pictures made to resemble the owner's three Neural DSP plugins (items beginning `toneking_`, `nolly_`, `darkglass_`, their boards and leads). **The three** are those plugins: Archetype Nolly, Tone King Imperial, Darkglass Ultimate. The **local pack** is the folder on the owner's Mac that holds the look-alikes once they have left the repository (Phase 2).

**Changed under this plan on 2026-12-15 (architect; `docs/cleanup-old-stage.md` steps 1 to 5).** The old Stage was taken out, which does part of Phase 2's work early and changes some of what section 2 counts. The plan's sections are left as written on 2026-12-14 except 11.8 and the rows marked below; read them with this list:

- **The older drawn room is gone** (`666f758`, `29d940f`): `Source/Art.h`, `Source/SpriteMetrics.h`, its code in `Source/MainComponent.cpp`, and its 16 look-alike pictures in `Assets/*.png` with their 16 lines in `juce_add_binary_data`. So the look-alike count in git is **926, not 942** (all under `Assets/stage/`), and the rows that give Phase 2 this work (sections 2, 6, 11.4, 11.7, 13, step 2c and 2e) have nothing left to do for it. `main` and `v0.1.0` still hold all 942.
- **The phone's two pictures changed source** (`29d940f`, the owner's answer A): the Tone King and Nolly pages ask `/art/look/toneking_<colour>.png` and `/art/look/nolly_<amp>_<cab>.png`, served from the equipment room's pictures in the app, where they asked `/art/toneking_<colour>.png` and `/art/nolly_head_<name>.png` from the program's own. `/art/look/` now serves any item the rooms can ask for (`stage::everyItemAsked`), not only `nam_` names (`docs/protocol.md`). **11.5's last row and 11.2's `phone` folder were written for the old addresses and must be read again before Phase 2 is built:** once the look-alikes leave `Assets/stage/`, `/art/look/` has to find them in the pack, or those two pages show no picture (they already hide a picture that does not arrive).
- **`Source/StageScene.*` is gone** (`85c396e`, with the rest of the stopped live 3D room).
- **`Source/PluginPedals.*` is gone** (`762ffcf`): 11.8 and step 2f are done.

## The two phases

| | Phase 1: what friends need to test | Phase 2: the look-alikes leave |
|---|---|---|
| Aim | Any guitar or bass plugin stands in the rooms with a generic head and cab, and the player picks which, on the Mac and on their phone | The look-alike pictures and the code that names the three leave the repository; the owner's own Mac goes on showing them |
| The three's look-alikes | **Unchanged.** The pictures stay in the repository and in the app; the code that follows the three stays as it is | Out of git, into `<data folder>/Looks/` on the owner's Mac, read if present |
| New for every player | `ampHead` / `ampCab` / `ampBoard`, the picker in Gear, the phone's picker, the built-in amp's board in the rooms, a picture-only board for every other plugin | Nothing a player in a release sees changes |
| Sections | 3 to 10 | 11 and 12 |

**Until Phase 2 is done, the repository (`devel` and `main`) and any app built from it still carry the 942 look-alike pictures and the code that draws them.** A friend who has one of the three plugins sees its look-alike, exactly as the owner does. Phase 1 changes none of that and should not be described as having done so.

## 1. The decisions on one page

The owner's (2026-12-14):

1. Live Room works with any plugin a player has, not only the owner's.
2. Every guitar or bass amp plugin can be drawn in the rooms with the generic heads and cabs. The player picks the head and the cab (picture only); the choice is saved with the player. The built-in amp goes on taking its look from the amp sound and the impulse response, unless the player picks another.
3. The look-alike pictures are to stay on the owner's machine and never be in a release (Phase 2).
4. The pedalboard follows the same rule: look-alike boards for the three; the built-in amp's board drawn from what Live Room knows of it; for any other plugin a generic board **as a picture only**, which the player can size or turn off (the owner's correction of 2026-12-14: no board there "is not right aesthetically"; section 6).
5. Two phases, as above. The phone keeps a look picker.

Proposed here, with the reason for each in its section:

| | Proposed | Phase | Section |
|---|---|---|---|
| What counts as an amp | A guitar or bass (an acoustic too) that has a plugin, any plugin, and is not set to **No amp** | 1 | 3 |
| The stored choice | Three words on the instrument, `ampHead`, `ampCab` and `ampBoard`; empty means "not chosen". Written only when chosen, so every saved band loads unchanged | 1 | 4 |
| Scenes | A scene neither carries nor changes the look: it is the player's, as their place in the room is | 1 | 4 |
| One rule for the picture | One function says what amp and what board an instrument shows; both rooms, the sidebar, the phone and the tests ask it | 1 | 5 |
| Which wins | The player's own choice; then, with nothing chosen, the look-alike for one of the three; then the built-in amp's sound; then plain. So the owner's band, who have chosen nothing, look exactly as today | 1 | 5 |
| Board, built-in amp | Drawn, with as many pedals as the player's board has (1 to 4), from our own pedal pictures; never lit | 1 | 6 |
| Board, any other plugin | A generic board, picture only: shown unless the player turns it off, three pedals unless they pick one to four. The same pictures as the built-in amp's board. Never lit, no click or outline of its own, and the sidebar says it is only a picture | 1 | 6 |
| Phone | A look picker that **replaces** today's Amp chooser: head, cab, pedals, the following choice, No amp; Tone King's colours stay as a row in it. One new command, the same setter as the Mac | 1 | 9 |
| Where the look-alikes go | A folder `Looks` in the data folder of the owner's Mac, read at launch if it is there. No build ever sees it | 2 | 11.1 |
| The code that names the three | Leaves `Source/`. What a look-alike needs to know about its plugin (which parameter chooses the cab) is written in the pack's own file, read by a small general reader | 2 | 11.3 |
| Git history | Not rewritten. Section 12 says what stays in it | 2 | 12 |

Nothing in either phase runs on the audio thread (section 15).

## 2. What is there today

**Pictures in git.** 942 tracked files have `nolly`, `toneking` or `darkglass` in their name, on `devel` and the same 942 on `main` (commit `f9e2ce0`, tag `v0.1.0`). 73.6 MB as they stand on disk.

| Where | Files | What |
|---|---|---|
| `Assets/*.png` | 16 | The older drawn room's amps, compiled into the program (`juce_add_binary_data` in `CMakeLists.txt`; `Source/Art.h`, `Source/SpriteMetrics.h`). The phone page asks for some of them at `/art/<name>.png`. **Gone, `29d940f`** (the note at the top) |
| `Assets/stage/catalogue/layers/<place>.amp`, `.board`, `.lead` | 644 | The live room: 7 floor places x (66 + 12 + 14) |
| `Assets/stage/equipment/layers/eq1..3.amp`, `.board`, `.lead` | 276 | The equipment room: 3 places x 92 |
| `Assets/stage/equipment/cutouts` | 6 | The sidebar's small pictures |

Both `stage.json` files also name them in `standIn` and `leads`.

**The generic pictures.** Uncommitted, another session's work: 16 stacks `nam_<head>_<cab>` at the equipment room's three amp spots and as 16 cut-outs (160 files, 12.5 MB), and `stage::builtInAmpItem` in `Source/StageArt.cpp`. **The live room has none yet**: its seven amp spots hold only the look-alikes and the two plain amps (`plain_combo`, `plain_basscab`). There is no generic board and no generic lead in either room.

**Code that keys a picture on a plugin's name.**

| File | What it does |
|---|---|
| `Source/Engine.h` (`Member`) | `followsNolly`, `followsToneKing`, `followsDarkglass`, `followsPlugin`, `usesAmp`; `nollyHead`, `nollyCab`, `darkglassPedal`, `darkglassCab`, `toneKingColour` and five parameter pointers |
| `Source/Engine.cpp` | `followPluginAmps` (reads the three's parameters by name, every sixth tick of the 30 Hz timer); `toneKingPluginColour` (reads Neural DSP's own settings file for the colour); `updateBackline`; `toneKingColour` in `writeMember` and `readMember`; a scene recall keeping the colour |
| `Source/StageArt.cpp` | `ampItemFor`, `boardItemFor`, `everyItemAsked`, `ampAskedFor`, `boardAndLeads`, and `rig = live->usesAmp()` in `layout` |
| `Source/GearRoom.cpp`, `Source/GearSidebar.cpp` | `pieces` (the room without pictures), `gear::itemForPlugin` (a picture by name), `itemForSound`, the "Amp colour" / "Amp shown" row |
| `Source/StagePanel.cpp` | `fillAmpRow`, `ampNames`, `ampChoice`, `showAmpMenu`, `setAmp` (Tone King's four colours, "Matches the plugin", "No amp") |
| `Source/Remote.cpp`, `Assets/remote.html` | `/state`'s `ampKind` and `amp`, the `amp` command, the phone's **Amp** chooser, `/art/toneking_<colour>.png` and `/art/nolly_head_<name>.png` on the plugins' pages |
| `Source/Art.h`, `Source/MainComponent.cpp` | The older drawn room's amp and head sprites. **Gone, `666f758` and `29d940f`** |
| `Source/StageScene.*` | `boardFor` by item name. Part of the stopped live 3D room (`docs/stage-photoreal-plan.md` 10.7). **Gone, `85c396e`** |
| `Source/PluginPedals.*` | The three's pedal switches and knobs by parameter name. Built for the stopped 3D room's close-up; nothing in the still rooms draws from it. Already on 10.7's list to go. **Gone, `762ffcf`** |
| `Source/Main.cpp` 1771 | Two plugin names as sample text in a drawing self-test |

**Code that names the plugins for what they do, not how they look.** `pluginsFor` (which plugins are offered first), `Source/Presets.*` (their preset folders, which page of their window is shown, their "changed" mark), Superior Drummer's and Mantra's handling. Neither phase touches it: it is how Live Room works with those plugins, and a release user who owns them gets the same. Listed for the owner in section 16.

---

# Phase 1: generic looks for any plugin

## 3. Which plugins count as an amp

Live Room cannot tell what a plugin does. A VST3's category words are the maker's own and unreliable, and an "amp" is often one page of a larger plugin. So the rule asks nothing of the plugin:

> **An instrument shows an amp when it is a guitar or a bass, has a plugin, and is not set to No amp.**

- New: `Member::showsAmp()`: `(guitar or bass) && plugin.has_value() && amp != noAmp`. `Member::amp` and `noAmp` stay exactly as they are (the per-instrument **No amp** choice), with the same attribute in the files. `usesAmp()` stays in Phase 1 for the three's own code and goes in Phase 2.
- No plugin (**Direct**): no amp, as today.
- A plugin that is loading or has failed: the amp stays in the picture, as `Design/03-stage.md` T8 says. `plugin` is set in both states, so the rule gives this without a special case.
- An acoustic follows the same rule (T3's third rule: "an acoustic's amp follows its plugin"). Today an acoustic through a plugin the app does not know already shows the plain amp in both rooms.
- Keys, drums, microphones and audio sources never show an amp.

**Trade-off, said plainly.** A guitar through a plugin that is only a reverb or a tuner will show an amp it does not have. That is wrong for a few players and right for nearly all, costs nothing to explain, and one click on **No amp** corrects it. The other way (ask "is this an amp?" when a plugin is chosen) puts a question in front of every beginner to spare a few experts a click. Simplicity for beginners wins here.

**For the ux-designer to settle (step 1a):** whether a newly added acoustic starts on No amp (with a plugin it would otherwise show an amp and, by section 6, a board). Instruments already saved keep what they have either way.

**The plugin list is part of what friends need (step 1f).** Today `Engine::pluginChoices` offers a guitar the plugins whose names it knows, and every other amp or effect only behind the tick "Show every amp and effect plugin" (off unless the band switched it on); drums and keys are offered only Superior Drummer. For a friend who owns none of the owner's plugins that list is the built-in amp and a tick they must find. This plan does not design the change; it puts it in Phase 1 so that the generic looks can be reached without being told where the tick is. Players' instruments host VST3 only (`Engine.h`, "Audio Units are hosted for one thing"); whether an instrument may host an Audio Unit is on the later list (section 17).

## 4. Data model and the files

**On each instrument** (`Member`, a guitar or bass; empty and unused on anything else):

```cpp
String ampHead;   // the player's choice: one of amp::headLooks(), or empty: not chosen
String ampCab;    // one of amp::cabLooks(), or empty: not chosen
String ampBoard;  // the pedalboard's picture: "none", "1", "2", "3", "4", or empty: not chosen (section 6)
```

- Words, not numbers: the same ids the built-in amp already keeps for its sounds (`amp::Sound::look`, `Amps/index.xml`) and the same ids the pictures are named by. A head added later needs no renumbering (section 17).
- Each part stands alone. A player who picks only a cab keeps the head the default gives.
- `ampBoard` is a picture as the other two are. `"none"` hides the board whatever the instrument plays through. A number is how many pedals the picture-only board has, and is used only where the board is a picture only (section 6); it is kept, unused, while the instrument plays through the built-in amp or shows a look-alike.
- Empty means **the default**, which depends on what the instrument plays through (section 5).
- The choice belongs to the instrument, not to the plugin on it. Changing the plugin keeps the picture the player chose. To go back to following, the picker has one choice that empties both.

**The built-in amp has two looks, and they are different things.** The look of a *sound* is the band's (`amp::Library::setLook`, kept in `Amps/index.xml`, shown on the Amp page and offered to every player). The look of an *instrument's amp in the rooms* is that player's, the new fields. The second wins in the rooms when set. The Amp page does not change (section 7).

**The setters**, message thread, the same shape as `setPicture`. The Mac's picker and the phone both call them and nothing else writes the fields:

```cpp
bool Engine::setAmpLook (Member&, const String& head, const String& cab, const String& board);   // empty: not chosen
bool Engine::setAmpShown (Member&, bool shown);                             // No amp: Member::amp
```

- `setAmpLook` refuses an instrument that is not a guitar or bass, a head or cab id that is in neither list, a board that is not `none` or `1` to `4` (empty is allowed for each), and no change. One call, one value of three words: a caller that changes one part hands the other two back as they are.
- Both refuse while a take is recorded or counted in (`pluginChangesAllowed()`), because How it looks is greyed then (T8). Today the old amp menu and the phone's `amp` command write `Member::amp` directly with no such check; they move to `setAmpShown`.
- Both set `dirty` and send a change message. `setAmpLook` does **not** call `touch()`: no gain, send, slot or node depends on it (as `setStation` and `setPicture`). `setAmpShown` does what the direct write does today.
- A look is one step in the Stage's undo list, beside a picture step ("How it looks is undone with the moves"). `StationMove` gains the look before and after. A look set from a phone is a step in the same list, as a plugin chosen from a phone is the same `choosePlugin`.

**In the files.** Three attributes on the instrument's element, `ampHead`, `ampCab` and `ampBoard`, **written only when not empty**, read as empty when absent and when the id is unknown. So:

- A session, a saved player or a scene from before this loads unchanged and needs no version mark (the rule pan follows, `docs/architecture.md` section 3, Saving).
- The installed older build ignores the three attributes. If it then saves, the choice is lost and nothing else: accepted.
- `amp`, `ampX`, `ampSide` and `toneKingColour` are read and written as before.

**Not in a scene.** They are read and written under the same flag as the velocity curves and the kept settings (`withVelocityCurves`: a whole band and a saved player, not a scene). A scene recall leaves every instrument's look as it is. Reason: the owner's words are "saved with the player"; a scene is a sound, and a picture that changes when a scene is recalled with the same plugin would be a surprise with no cause on screen. A player a scene brings in fresh takes the default. (For the built-in amp a scene that changes the amp sound still changes the picture when the player has not chosen one: that is the sound's own look following the sound.)

## 5. One rule for what an instrument shows

Today six places decide (`usesAmp`, `ampItemFor`, `builtInAmpItem`, `ampAskedFor`, `GearRoom::pieces`, `itemForSound`). They become one function in a new `Source/Looks.h/.cpp` (`namespace looks`), message thread, in two halves so that the rule itself has no engine, no plugin and no picture in it and is tested by table:

```cpp
struct Asked            // everything the rule needs to know about one instrument, as plain values
{
    bool stringed = false, bass = false, hasPlugin = false, noAmp = false;
    String head, cab, board;        // the player's choice (ampHead, ampCab, ampBoard)
    String own, ownBoard;           // a look-alike amp and its board for this plugin; empty: none
    bool builtIn = false;           // the plugin is Neural Amp Modeler
    String soundHead, soundCab;     // ...the looks of its amp sound and impulse response; empty: none
    int pedals = 0;                 // ...how many pedals are on its board
};
struct Rig
{
    StringArray amp;                // catalogue items to try, in order; empty: no amp
    String board;                   // the board that goes with the first of them; empty: none
    bool boardIsPicture = false;    // the board stands for nothing Live Room knows: a picture only (section 6)
    bool generic = false;           // the first item is one of ours ("nam_...")
    String follows;                 // what "not chosen" follows: "plugin", "sound" or nothing (for the pickers' words)
};
Asked askedFor (const Member&);     // reads the instrument
Rig   rigFor (const Asked&);        // the rule: pure
```

The order, first match wins. **This is the recommended precedence:**

1. Not a guitar or bass, no plugin, or No amp: nothing.
2. **The player chose** (`head` or `cab` not empty): `nam_<head>_<cab>`, an empty part filled from step 4 or 5.
3. **Nothing chosen, and the plugin is one of the three** (`own` not empty): the look-alike, with the generic item of step 5 behind it in the list.
4. **The built-in amp**: `nam_<soundHead>_<soundCab>`; a part that is empty is `plain` / `2x12`. This is today's `builtInAmpItem`.
5. **Any other plugin**: `nam_plain_2x12` for a guitar, `nam_bass_4x10` for a bass.

Why the player's choice comes before the look-alike: an instrument with nothing chosen is every instrument saved before this, so the owner's band opens looking exactly as it does today; and a choice a player makes on purpose should never be silently overruled by which plugin they have. For one of the three the picker's following choice reads "Matches the plugin", which is where the look-alike is; for the built-in amp it follows the amp sound; for any other plugin there is nothing to follow.

**Phase 1 fills `own` and `ownBoard` from today's code, untouched:** `askedFor` calls `stage::ampItemFor` and `stage::boardItemFor`, which go on using `followsNolly`, `toneKingColour` and the rest. Phase 2 changes only where those two words come from (the pack). That is the whole seam between the phases, and why the rule is written once.

`amp` is a list because a picture may be missing at a spot. `stage::shownIn` already tries an item, then its stand-ins, then nothing; it is given the list and takes the first that has a layer there. So the generic amp falls to the catalogue's `plain` amp while the live room's generic pictures are not yet rendered (section 2), and only then to nothing. Once they are rendered at every amp spot, `plain_combo`, `plain_basscab` and `Catalogue::plain` can go.

`stage::everyItemAsked()` gains the 16 stacks and the generic boards.

## 6. Pedalboards

The standing rule stays (`docs/stage-photoreal-plan.md` 10.4, `stage::layout`): **amp, board and leads are one rig.** A board is drawn only with the amp it belongs to, with an instrument on the stand, and with a picture of the leads for that amp; No amp hides all three. And no pedal in a room is ever shown as on: at 1440 x 900 a board is about 85 points wide, and lamps and knob positions are the plugin window's to show.

**The board belongs to the look that is shown.** That one sentence decides every case:

| The instrument shows | Board |
|---|---|
| The look-alike amp of one of the three | Its look-alike board and leads, as today |
| A generic amp, and the plugin is Neural Amp Modeler | The built-in board: the player's real pedals (below) |
| A generic amp, any other plugin | A generic board, **picture only** (below) |
| A generic amp picked over a look-alike | The same picture-only board (the look-alike's leads are drawn to the look-alike's sockets, so its own board cannot stay) |
| Any of them, with `ampBoard` `"none"` | None, and so no leads |

In `rigFor`: no amp, no board. `board` is `none`: no board. A look-alike shown: `ownBoard`. A generic amp on the built-in amp: `nam_board_<pedals>`, or none when its board is empty. A generic amp on anything else: `nam_board_<board>`, three when not chosen, with `boardIsPicture` set.

**The built-in amp.** Live Room knows this board exactly: `amp::Processor::board()` gives the pedals on it, left to right, each with its paint (`PedalLook`). In the rooms:

- Item `nam_board_<n>`, n = the number of pedals on the board, 1 to 4 (the Boost counts). An empty board: no board, and so no leads.
- A pedal that is switched off, or whose file is missing, is still on the board and still drawn. Nothing is lit.
- The player cannot pick a number here: the board shows what is on their Pedals page. They can turn it off.
- Leads `lead_nam_<cab>`, named for the stack in `stage.json`'s `leads` table, which is already data. The stage-artist says how many are needed; if the board is one plank of one size with the pedals filled in from one end, the leads do not depend on the count.
- **The pedals in one neutral finish, the count right.** Their paints are on the later list (section 17).
- A click on the board opens the amp on its Pedals page, as today (`Engine::showPluginPage`).

**Any other plugin: a board as a picture only (the owner, 2026-12-14).** Live Room cannot see the pedals a player switches on inside AmpliTube or any other plugin; it has no list, no order and no way to know there are any. The first version of this plan therefore drew no board there. The owner's correction: a rig without a board does not look right, so the rooms draw one, and it is made plain that it is a picture.

- **Default: shown, three pedals.** Three reads as a pedalboard without crowding an 85-point picture; one looks like a single stray pedal and four is the full plank. (For the owner to confirm: section 16, point 3.)
- **The player chooses** one, two, three or four pedals, or no pedals, in How it looks (picture only), on the Mac and on their phone. Saved with the player as `ampBoard`, like the head and the cab.
- **The pictures are the built-in amp's own**: `nam_board_1` to `nam_board_4`, our unbranded pedals in the neutral finish, with the same `lead_nam_<cab>`. **The stage-artist needs no render beyond step 1d's.** Because the picture board never follows anything, its pedals should be a fixed, tasteful set that looks right in every count: the artist chooses which pedal bodies stand in which order once, for both uses.
- **It must not behave like a control.** This is how "do not draw a control the engine cannot back" is kept:
  - Never lit, as every board in the rooms.
  - **No outline and no click of its own.** In the live room a click on it selects the player, as a click on any of their gear does. In the equipment room it is not a piece of its own under the pointer: a click on it does what a click on the amp does (the plugin opens as it shows; Live Room never asks for a "pedals page" on its account), and pointing at it changes only the help line. `Rig::boardIsPicture` tells `GearRoom` and the Stage which kind of board they hold.
  - Its help line says so: "*Yash*'s pedals. Picture only: Live Room cannot see the pedals inside *plugin*." (the words are the designer's).
  - **The sidebar says it is a picture only**, in the row where it is chosen, and for the built-in amp the same row says the opposite: that these are the pedals on the player's Pedals page.
- It hides with its amp (No amp), as every board does.

**Trade-off, said plainly.** With no board for other plugins, a board in the room always meant "these are your real pedals". Now the same pictures mean that for the built-in amp and "only a picture" for everything else, and the difference is carried by words in the sidebar and the help line and by the board doing nothing when clicked. That costs some honesty at a glance for a room that looks complete; the owner chose it. It also replaces a standing rule (`docs/stage-photoreal-plan.md` 10.4: "an unknown plugin gets ... no board"), which the architect updates when step 1c is built. The alternative of one fixed board nobody can change or remove stays rejected: a player who uses no pedals must be able to take it away.

## 7. The rooms, the sidebar and the Amp page

| Place | Today | After Phase 1 |
|---|---|---|
| The live room, `stage::layout` | The amp spot takes `ampItemFor` of the live instrument if `usesAmp`, else the plain amp; board and leads only if `usesAmp` | `looks::rigFor` of the live guitar or bass. Board and leads by section 6 |
| A click on a board in the equipment room (`GearRoom`) | Opens the plugin on its pedals page | The same for a look-alike board and the built-in amp's. A picture-only board has no outline and no click of its own: section 6 |
| The equipment room, `stage::layoutEquipment` | `ampAskedFor` for each instrument in its place, board and leads if the amp is the plugin's own | The same function, for each instrument in its place. Standby is still drawn faded |
| The equipment room with no pictures, `GearRoom::pieces` | Names by plugin, "plain_guitar" | The first item of the rig as the block's name |
| The Sound card's picture, `gear::itemForSound` | Built-in, then `ampItemFor`, then a picture by plugin name | The first item of the rig; no amp: the rack unit |
| The plugin list's rows, `gear::itemForPlugin` | A picture by plugin name | Unchanged in Phase 1 |
| The older drawn room (`Source/Art.h`, shown only when the room's pictures are missing) | The 16 compiled-in sprites for the three | Unchanged in Phase 1: an amp only for the three, none for anything else |
| The amp row in Gear (`StagePanel::fillAmpRow` and its menu) | Tone King's colours, "Matches the plugin", "No amp" | The picker (section 8). Tone King's colours stay as a row in it, shown while the look follows the plugin |

**The live room needs pictures it does not have.** The 16 stacks at each of the 7 floor places, the boards and the leads (step 1d). Until they are in the bundle the code falls back as section 5 says, so the code may land first; but friends are not to be given a build where the choice works in the equipment room and a plain amp stands in the live room (section 14, Phase 1's gate).

**The Amp page (built-in only) is unchanged**, with one sentence to look at. It goes on showing the head and cab pictures of the sound that is loaded, which are the band's looks for that sound. When a player has picked another look in Gear, the room and the Amp page differ, and the help on the Amp page's own How it looks reads "How this sound looks on the page and in the room" (`Source/AmpPage.cpp`, near line 2770), which is then not always so. The ux-designer decides the words; the beginner-advocate checks that the two How it looks are not taken for one.

## 8. The picker on the Mac: the brief for the ux-designer

Not designed here. What the engine will back, and what is already fixed:

- **Where.** In Gear's sidebar, inside the chosen instrument's row, under the instrument's own pictures and the existing heading **How it looks (picture only)** (`Source/GearSidebar.cpp`, about line 1115). Only for a guitar or bass that has a plugin. It takes the place of the row "Amp shown" / "Amp colour".
- **What it sets.** `Engine::setAmpLook` and `Engine::setAmpShown`. Nothing else.
- **The choices.** Four heads (`amp::headLooks()`: Plain, Bright, Dark, Bass), four cabs (`amp::cabLooks()`: 1 x 12, 2 x 12, 4 x 12, 4 x 10), the words from `amp::lookWords`. One choice that follows again (empties head and cab), worded by `Rig::follows`. **No amp.**
- **The pedals' row.** For a plugin that is neither the built-in amp nor a look-alike being shown: no pedals, or 1, 2, 3 or 4, three lit when nothing is chosen, and under it in plain words that it is only a picture and that Live Room cannot see the pedals inside *plugin*. For the built-in amp: shown or not, and that these are the pedals on the player's Pedals page (no number to choose). For a look-alike: shown or not. The words are the designer's and the beginner-advocate's; "Pedals shown" is proposed for the row, beside the glossary's "Amp shown".
- **Words that exist** (`docs/glossary.md`): "How it looks (picture only)"; "Only the picture changed. The sound is the same."; "Amp shown"; "No amp"; "Matches the plugin" (the three). **Proposed, to be agreed with the beginner-advocate and written into the glossary by the ux-designer:** "Matches the amp sound" for the built-in amp's following choice. For any other plugin there is nothing to match: the designer says whether a following choice is shown at all there, or the default is simply the first picture, lit.
- **Tone King's colours** (the owner's and any friend's who has it): the existing menu, as a row under the following choice while it is on. Its code does not change in Phase 1.
- **Pictures that exist.** 16 cut-outs of whole stacks (`Assets/stage/equipment/cutouts/nam_<head>_<cab>.png`, uncommitted). The Amp page's own (`Assets/amp/amp_<head>_<cab>_card.jpg`, `cab_<cab>_*.jpg`) are drawn for another size and light. Cut-outs of a head alone and a cab alone do not exist; if the design wants two rows of four, the stage-artist makes eight.
- **States.** Greyed while a take is recorded or counted in, with the sidebar's existing line. After a choice the existing line and the outline round the amp in the room (T4). Undo takes it back. Standby instruments can be set too. A change made on a phone shows here on the next refresh.
- **Open for the designer:** an acoustic's start (section 3); whether head and cab are two rows or one grid of sixteen at 320 wide; how the pedals' row fits under them at the smallest window; whether pointing at a picture-only board lights anything at all; what the row says for a guitar on Direct (today: nothing).

`Design/03-stage.md` gets a new revision for this, with its mockup, before anything is built (the usual order: design, beginner-advocate, build).

## 9. The phone keeps a look picker

**It replaces today's Amp chooser; it does not stand beside it.** Today the phone has an **Amp** chooser in two forms (Tone King's four colours and "No amp in the room"; for the other two, "Show the amp" / "No amp in the room"), and nothing at all for any other plugin. After Phase 1 every guitar or bass with a plugin has one block on its player's page, under the Mac's own heading **How it looks (picture only)**:

- the following choice, where there is something to follow ("Matches the plugin" / "Matches the amp sound");
- **Head**: Plain, Bright, Dark, Bass; **Cab**: 1 x 12, 2 x 12, 4 x 12, 4 x 10;
- **the pedals**: for a picture-only board, no pedals or 1 to 4, with the same plain line that it is only a picture; for the built-in amp and a look-alike, shown or not;
- **No amp** (today's "No amp in the room");
- for Tone King, the four colours as a row, while the look follows the plugin: what today's chooser offers, kept.

One home is kept in the sense that matters: one value, one setter, shown the same on the Mac and on the player's own phone, as their plugin and preset are.

**The protocol** (`docs/protocol.md`; companion-sync builds the server's side, mobile-app the page's, the ux-designer says how it looks on a phone):

| | |
|---|---|
| `/state`, once at the top: `ampLooks` | `{ heads: [{id, name}], cabs: [{id, name}], boards: [{id, name}] }` from `amp::headLooks()`, `cabLooks()` and `lookWords`, and the five board choices (`none`, `1` to `4`), so the page holds no list of its own and a head added later appears by itself |
| `/state`, each `rig` row, new | `ampCan`: a guitar or bass with a plugin (the block is shown). `ampHead`, `ampCab`, `ampBoard`: the chosen ids, `""` not chosen. `ampBoardKind`: `"picture"` (a picture only: the sizes are offered), `"real"` (the built-in amp's own pedals), `"own"` (a look-alike's) or `""` (no amp, so no board). `ampBoardItem`: the board the rooms draw now (`"nam_board_3"`), `""` for none or a look-alike's. `ampFollows`: `"plugin"`, `"sound"` or `""` (`Rig::follows`). `ampItem`: the generic item the rooms draw now (`"nam_dark_4x12"`), `""` when a look-alike or no amp is drawn |
| `/state`, each `rig` row, kept | `amp` (-1 hidden; 0 to 3 Tone King's colour) and `ampKind`, as they are, until Phase 2 |
| New command `ampLook` | `id`, `head`, `cab`, `board`, all three every time (`""`: not chosen) → `Engine::setAmpLook`. A word that is not one of the choices does nothing |
| Command `amp` | Kept: `choice` -1 → `Engine::setAmpShown (false)`; 0 or more → shown, and 0 to 3 is Tone King's colour as today |
| `GET /art/look/<item>.png` (new) | The sidebar's cut-out of a generic stack, from the app's own `Resources/stage-equipment/cutouts`. The name is cut down to `a-z`, `0-9` and `_` and must begin `nam_`, so no path can be made from it. Read on the server's own pool thread, as `/art` is |

**Who may change what, and when.** The same as the Mac, because it is the same setter: refused while the band is recorded or counted in (the page greys the block and says why from `recording` and `countingIn`, as it does for the plugin); by convention a player's own phone sets their own instruments (the server does not check which phone acts for whom, `docs/protocol.md` section 3; unchanged). **A change for the owner's band:** today the phone's `amp` works during a take and after Phase 1 it does not, like every other How it looks.

**Simultaneous changes** follow the existing model: every command carries the whole value (all three words), the last to arrive stays, and every phone and the Mac read it on their next look.

**What the page draws.** The words, and one picture of the stack as chosen (`/art/look/<ampItem>.png`); the mobile-app agent and the ux-designer decide the rest. Nothing is offered for an instrument with `ampCan` false.

`docs/protocol.md` is updated by the architect when step 1e is built, not before.

## 10. What Phase 1 leaves exactly as it is

- **The 942 look-alike pictures stay in git and in every app built from it**, and `main` and the v0.1.0 download are untouched. A build given to friends in Phase 1 carries them.
- `followsNolly`, `followsToneKing`, `followsDarkglass`, `followsPlugin`, `usesAmp`, the fields beside them, `followPluginAmps`, `toneKingPluginColour`, `toneKingColour` in the files, `ampItemFor`, `boardItemFor`, `gear::itemForPlugin`, the older drawn room's sprites, `PluginPedals`: all as they are. Phase 1 only changes who calls `ampItemFor` and `boardItemFor` (`looks::askedFor`, in place of the rooms themselves).
- The owner's installed band, having chosen nothing, sees the same amps, boards, leads and colours in both rooms as today. `Tests/stage_leads.py` and `stage_equipment.py` keep their cases for the three to hold that.
- The Amp page, `Source/Presets.*`, `pluginsFor`'s names.

---

# Phase 2: the look-alikes leave the repository

## 11. Out of the repository, still on the owner's Mac

### 11.1 Where they live

**`<data folder>/Looks/`, read at launch if it is there.** On the owner's Mac that is `~/Library/Application Support/LiveRoom/Looks`. A test copy has its own data folder and so has none, unless it is started with `LIVEROOM_LOCAL_LOOKS=<folder>`.

Why this and not the others:

| Way | Leak into a release | Cost |
|---|---|---|
| **The data folder, read if present** | **Cannot happen through a build.** No build step knows the folder exists, so every built app is the release app, the owner's included. The pictures are only ever copied by hand, with the owner's yes | The pictures sit beside the band's data. One copy step whenever they are rendered again (11.6) |
| A gitignored folder that `deploy.sh` copies into `dist/Live Room.app` before signing | Only by a slip: attaching the installed app to a release instead of a fresh build | "Never in a release" is then a procedure someone must follow, not a property of the build |
| A gitignored folder under `Assets/` that CMake copies when it exists | By building a release in a working folder that has it: an ignored folder does not show in `git status` | The least code and the easiest mistake |

The working copy, where the stage-artist renders them, is `build-art/local-looks/`, which `.gitignore` already covers (`build*/`).

**From Phase 2 on, a test copy with no pack is what a release user sees.** That is the default for every test, so the tests check the release without anyone remembering to.

### 11.2 What the folder holds

```
Looks/
  looks.json                       which plugins it knows, and how their picture is chosen (11.3)
  live/part.json                   for the live room: the layers' boxes, and its lines for standIn and leads
  live/layers/<spot>/<item>.png, .shadow.png, .hit.png
  equipment/part.json              the same for the equipment room
  equipment/layers/...
  equipment/cutouts/<item>.png     the sidebar's small pictures
  phone/<name>.png                 what the phone page asks for at /art/
```

- `part.json` is a piece of `stage.json`: the same `layers`, `standIn` and `leads` shapes, for the pack's items only, with the `room` and `roomVersion` it was rendered for. `stage::Catalogue::read` adds a part to the catalogue it has read **only when both match**; otherwise the whole pack is refused for that room with one line in the log, and the generic amps stand. (A look-alike rendered for another camera would stand in the wrong place.)
- The pack adds items to spots that exist. It cannot add a spot, a place, a plate or move anything.
- The pictures are decoded as every other layer is, by `stage::Art`'s own low-priority thread, and only when drawn. The pack adds no decoded picture beyond the pieces a room would draw anyway, so the budget stays (170 MB for the two rooms at a 1440 x 900 Retina window, `docs/architecture.md` 4.2).
- **The same format could later hold looks a player makes themselves** (their own pictures of their own amp, with or without a rule for a plugin). Nothing is planned or built for that now; it is noted so that the format is not narrowed to the three without a reason (section 17).

### 11.3 How a picture follows its plugin: written in the pack, not in the program

Today C++ knows that Nolly's cab is its head's unless "Amp/Cab Linked" is off, and that Darkglass's "Cab Type" above a half is the larger cab. That knowledge moves into `looks.json`, and the program keeps only a small general reader of it:

```json
{ "version": 1,
  "plugins": [
    { "nameContains": "Tone King",
      "choice": { "label": "Amp colour", "options": [ { "id": "turquoise", "name": "Turquoise combo" }, { "id": "red", "name": "Red combo" },
                                                      { "id": "brown", "name": "Brown combo" }, { "id": "cream", "name": "Cream combo" } ], "first": "cream" },
      "amp": "toneking_{choice}", "board": "board_toneking", "cutout": "toneking_cream" },
    { "nameContains": "Nolly",
      "read": [ { "as": "head", "parameter": "Amp Type", "values": [ "clean", "crunch", "rhythm", "lead" ] },
                { "as": "cab", "parameter": "Cab Type (Unlinked)", "values": [ "clean", "crunch", "rhythm", "lead" ],
                  "sameAs": "head", "while": { "parameter": "Amp/Cab Linked", "below": 0.5 } } ],
      "amp": "nolly_{head}_{cab}", "board": "board_nolly", "cutout": "nolly_crunch_crunch" },
    { "nameContains": "Darkglass",
      "read": [ { "as": "cab", "parameter": "Cab Type", "values": [ "2x10", "8x10" ] },
                { "as": "pedal", "parameter": "Preamp Model", "values": [ "b7k", "vdu" ] } ],
      "amp": "darkglass_{cab}", "board": "board_darkglass_{pedal}", "cutout": "darkglass_2x10" } ] }
```

- A parameter is found by its name once for each plugin instance and read with `getValue()`; a value picks one of N words by `round (value x (N - 1))`. That one rule gives exactly what `followPluginAmps` works out today for all three (three steps of a third for Nolly, above a half for Darkglass).
- `sameAs` ... `while` is the one condition there is (Nolly's linked cab).
- `choice` is a look the player picks among the pack's own (Tone King's colour). It is stored on the instrument (11.4).
- The reader is a pure function (a rule, the values read, the stored choice, in; an amp item and a board item, out), tested by table with made-up rules and no plugin, in `--test-looks`. Its answer fills `looks::Asked::own` and `ownBoard`; `rigFor` does not change.

**Why a file and not `if (the pictures exist)` round today's code.** Keeping the C++ would be less work: one test in front of `followsPlugin()`. But the released program would still carry three makers' names, ten fields and five tests on `Member`, a timer that reads their parameters on every user's Mac for a picture that can never be drawn there, and a function that opens Neural DSP's own settings file. With the rules in the pack, `Source/` has nothing about how any maker's amp looks, a release does no work for it, the rules are tested without the plugins being installed, and a fourth plugin the owner buys needs pictures and six lines of JSON, not a build. **Trade-off:** one new small reader to write and test (plugin-host's estimate to come), against no plugin-specific picture code ever again.

### 11.4 What changes on `Member` and in the engine

| Goes | Comes |
|---|---|
| `followsNolly`, `followsToneKing`, `followsDarkglass`, `followsPlugin`, `usesAmp` | `looks::Pack::ruleFor (plugin name)` where "does the pack know it" is asked; `showsAmp()` is there since Phase 1 |
| `nollyHead`, `nollyCab`, `darkglassPedal`, `darkglassCab`, `nollySource` and the five parameter pointers | One small value on the instrument, not saved: what the pack's rule last read (the words by name), and the parameters it found for this plugin instance; dropped in `clearPlugin` as the pointers are today |
| `toneKingColour` (0 to 3) | `lookChoice`, the id of the pack's chosen option ("red"), saved as the attribute `lookChoice` when not empty |
| `Engine::followPluginAmps` | `Engine::followLooks`: the same place in the timer and the same reading, for instruments whose plugin the pack has a rule with `read` for. With no pack it returns at once |
| `toneKingPluginColour()` (reads Neural DSP's `plugin.settings`) | Nothing. A Tone King newly put on an instrument starts on the pack's `first` colour (cream), not on the colour the plugin's own window last showed |
| `ampItemFor`, `boardItemFor`, the by-name half of `gear::itemForPlugin`, `StagePanel`'s `ampNames`, `ampChoice`, `showAmpMenu`, `setAmp` | The pack's rule; the picker's colour row driven by the rule's `choice` |
| The older drawn room's amps: `art::ampSprite`, `ampHead`, `cabTop`, 16 lines in `CMakeLists.txt`, their rows in `SpriteMetrics.h`; `updateBackline`'s amp placing | Nothing: the older room draws no amps. `ampX` and `ampSide` are carried through the files untouched |

**The owner's saved band must look the same after the change.** Their instruments have `toneKingColour` in `session.xml`, in scenes and in `members.xml`, and no `lookChoice`. So `readMember` takes `lookChoice` if it is there, and otherwise turns `toneKingColour` into the option at that index of the pack's rule for the instrument's plugin (the pack lists the colours in the old order). `writeMember` writes `lookChoice`, and goes on writing `toneKingColour` as it was read for one release after this is installed, so the older installed build still shows the colours if the owner goes back to it (the rule `x`, `y` and `ampX` follow, `docs/architecture.md` 4.1). After that release the attribute and its name leave the source. A scene recall keeps each instrument's `lookChoice`, as it keeps the colour today.

### 11.5 The phone in Phase 2

The head and cab picker of Phase 1 stays as it is. What was kept for the three changes its source:

| Phase 1 | Phase 2 |
|---|---|
| `ampKind` (`"toneking"`, `"nolly"`, `""`) | Removed. The row carries `lookChoice` and, where the pack's rule has a choice, `lookChoices: [{id, name}]` and `lookLabel` ("Amp colour"); the page draws the colour row from them and knows no plugin by name |
| `amp` with `choice` 0 to 3 for the colour | `amp` is -1 or 0 only (No amp); new `lookChoice` (`id`, `choice`) sets the pack's option |
| `/art/<name>.png` from the program's own pictures | Then also from the pack's `phone` folder. In a release the look-alike names answer 404 and the page's own "picture did not arrive" path hides the picture |

The phone page also draws the three's control pages in their makers' colours, in CSS and SVG, with no picture files (`Assets/remote.html`: the `.nolly` and `.dgu` styles, the "Imperial" badge). That is outside the pictures this plan moves; it is listed for the owner (section 16).

### 11.6 Getting the pack onto the owner's Mac, and keeping it there

1. The stage-artist's scripts write the look-alikes to `build-art/local-looks/` in 11.2's layout, and the generic pictures to `Assets/stage/` as now.
2. One copy into `~/Library/Application Support/LiveRoom/Looks`, **with the owner's yes, at a deploy the owner has agreed to**, by one command that writes that one folder and reads nothing else there. The app reads the pack at launch only, so a copy never changes a running rehearsal.
3. **Order matters.** The pictures are taken out of the tree, the reader is built, the pack is copied and the app is deployed as one piece of work. A deploy between "pictures out" and "pack copied" would give the band generic amps: harmless, and not wanted.

### 11.7 Out of git, going forward

One commit on `devel` (the stage-artist's files, the architect checks the list):

- `git rm --cached` the 942 files, after they are safe in `build-art/local-looks/`.
- `standIn` and `leads` in both `stage.json` files lose their look-alike lines (they move to the pack's `part.json`).
- The 16 lines leave `juce_add_binary_data` in `CMakeLists.txt`.
- `.gitignore` gains name patterns under `Assets/` (`*toneking*`, `*nolly*`, `*darkglass*`), so a re-render cannot be added back by `git add Assets`.
- `Tests/release_clean.py` (qa-tester) fails if `git ls-files` has such a name outside `Tests/fixtures`, or if the app built in `build-drums` has one in its bundle. It is part of the release steps from then on.

`main` changes only at the next release the owner asks for: its one new commit then carries `Assets/` without them.

**Also on `devel`, for the owner to decide (section 16):** the Blender scripts and tables that *make* the look-alikes (`art/amps.py`, `art/pedals.py`, parts of `art/amp_shapes.py`, `art/pedal_shapes.py`, `art/stage/gear_shapes.json`, `art/items.json`) and the notes on how the plugins' pedals look (`docs/plugin-pedals.md`). They are not on `main` and not in a release, but `devel` is on GitHub too. `art/amp_shapes.py` also makes the generic heads, so it would have to be split.

### 11.8 `PluginPedals`

**Done on 2026-12-15, ahead of Phase 2 (`762ffcf`; `docs/cleanup-old-stage.md` step 5).** The tag `live-room-prototype` was made first (on `5d69478`) and the coordinator said yes. Gone: `Source/PluginPedals.h/.cpp`, `followPluginPedals` and its line in `MainComponent.cpp`, `dropPedals` in `clearPlugin`, the pedal book, the pedal half of Edit > Undo on the Stage, the two test aids in `Remote.cpp`, `Tests/stage_pedals.py` and `Tests/plugin_pedals.py`. `docs/plugin-pedals.md` stays, marked. The phone's `param` was checked on the three plugins' pages before and after.

What that leaves for Phase 2: this section called `PluginPedals.cpp` the last code that would ask `followsNolly` once the rest of Phase 2 was done, and kept a fallback for it (a name test of its own inside the file). With the file gone the fallback is needed by nobody, and `Member` can lose its three as soon as 11.4's and 11.5's own changes are made. Who asks `followsNolly`, `followsToneKing` or `followsDarkglass` today (read on 2026-12-15): `Engine::followPluginAmps`, `stage::ampItemFor` and `boardItemFor` (`StageArt.cpp`), `GearSidebar.cpp`, `StagePanel.cpp`'s amp menu, and `Remote.cpp` (`ampKind`, `amp`). All of them are already on 11.4's and 11.5's lists.

## 12. What stays in git history and in the v0.1.0 download

Nothing here rewrites history. After Phase 2, these still hold the look-alike pictures, for the owner to decide about:

- **Every commit of `devel` before the removal**, on GitHub as `origin/devel`: the 942 files and their earlier versions (the 14-place room's catalogue before them).
- **`main` at `f9e2ce0`, tagged `v0.1.0`**: the same 942 files. GitHub's automatic source archives for the tag contain them.
- **The tag `main-before-devel`** (`9d041ba`), which is on GitHub: the old `main`'s history.
- **The built app attached to the v0.1.0 GitHub Release**: the 926 room pictures in its `Resources/stage` and `Resources/stage-equipment`, and the 16 older pictures inside the program itself.
- **Any build handed to friends during Phase 1.**
- Any clone or fork made so far, and the local branches `studio`, `redesign`, `backup/redesign-before-strip`, `companion-publish`.

What the owner can do short of rewriting history (not proposed, only named): leave it; or take the built app off the v0.1.0 release and put out a release without the pictures, which removes the download most people would take and leaves the tags and history as they are. Removing the pictures from history itself would mean rewriting `devel` and `main` and their tags, and is the owner's call alone.

Not looked at for look-alikes: the 33 pictures under `Design/` and five of the six under `docs/images/` (which is on `main`); `docs/images/desktop-gear.png` was looked at and shows no amp. They should be looked at, and the ones on `main` taken again from a copy with no pack, before the first release after Phase 2 (step 2g).

---

# Both phases

## 13. The code, file by file

| File | Phase 1 | Phase 2 |
|---|---|---|
| `Source/Looks.h/.cpp` (new) | `Asked`, `Rig`, `askedFor`, `rigFor` | The pack's reader and its rules; `askedFor` fills `own` from the pack |
| `Source/Engine.h/.cpp` | `ampHead`, `ampCab`, `ampBoard`, `showsAmp`, `setAmpLook`, `setAmpShown`, the undo step, the three attributes | 11.4's table |
| `Source/StageArt.h/.cpp` | `layout`, `layoutEquipment`, `ampAskedFor`, `boardAndLeads` ask the rig; `builtInAmpItem` folds into `askedFor`; `everyItemAsked` | `ampItemFor`, `boardItemFor` go; `Catalogue::read` adds a pack's part; a layer knows which folder its file is in |
| `Source/GearRoom.cpp`, `Source/GearSidebar.*` | `pieces`, `itemForSound`; the picker in place of the amp row; a picture-only board takes no outline and no click of its own | `itemForPlugin`'s names go; the colour row from the pack's rule |
| `Source/StagePanel.cpp` | `setAmp` goes through `setAmpShown`; the menu kept for Tone King's colours | `fillAmpRow`, `ampNames`, `ampChoice`, `showAmpMenu`, `setAmp`, `ampText`'s lambda go |
| `Source/Remote.cpp`, `Assets/remote.html` | Section 9 | 11.5 |
| `Source/Art.h`, `Source/SpriteMetrics.h`, `Source/MainComponent.cpp`, `CMakeLists.txt` | Nothing | The older room's amps and their 16 pictures. **Gone, `666f758` and `29d940f`** |
| `Source/Main.cpp` 1771 | Nothing | Two made-up names in the sample text |
| `Source/PluginPedals.*` | Nothing | 11.8. **Gone, `762ffcf`** |
| `Source/StageScene.*` | Nothing | Nothing: goes with the stopped live room (10.7). **Gone, `85c396e`** |
| `Source/Presets.*`, `pluginsFor` | Nothing | Nothing (section 2) |

## 14. Steps, owners and order

### Phase 1

| Step | Who | What | Needs |
|---|---|---|---|
| **1a** | ux-designer, with mobile-app for the phone; beginner-advocate reviews | The picker on the Mac and on the phone, and their words: a new revision of `Design/03-stage.md`, the phone's part of `Design/04-mixer-and-phone.md`, the mockups, the glossary rows, the Amp page's one sentence, an acoustic's start | Sections 3, 8, 9 |
| **1b** | plugin-host | `Source/Looks.*`, `showsAmp`, the three fields, `setAmpLook` and `setAmpShown` with the take rule and the undo step, the files. Table test `--test-looks` | The other session's uncommitted `builtInAmpItem` and generic pictures committed first |
| **1c** | ux-designer | Both rooms and the Sound card ask the rig; the picker in Gear with its pedals' row; a picture-only board without outline or click of its own, and its help line; Tone King's colour row kept | 1a agreed, 1b |
| **1d** | stage-artist | The 16 stacks at the live room's 7 floor places; `nam_board_1` to `_4` and `lead_nam_*` in both rooms (10 board spots), one set for the built-in amp's board and the picture-only board, its pedals a fixed set chosen to look right in every count; the picker's cut-outs if 1a asks for them; `stage.json`'s `leads`; `art/items.json`; the two plain amps retired once every spot has the stacks. Looked at for makers' names and logos: none | Can start at once; the long part is rendering |
| **1e** | companion-sync (the server), mobile-app (the page) | Section 9: `ampLooks`, the new `rig` fields, `ampLook` with its three words, `amp` through `setAmpShown`, `/art/look/` | 1a agreed, 1b |
| **1f** | ux-designer, then plugin-host | The plugin list for a band without the owner's plugins (section 3). Its own short design | The owner's answer (16, Phase 1, point 9) |
| **1g** | qa-tester | Phase 1's tests (section 18). No audio-thread code changes, so the full set runs once, at the milestone before the deploy or the friends' build | 1c, 1e |
| **1h** | beginner-advocate | The final pass on the built pickers, with the built-in amp and with a plugin that is none of the three | 1c, 1d, 1e |
| **1i** | architect | `docs/architecture.md` (a short new section for looks, and section 6), `docs/protocol.md`, `docs/stage-photoreal-plan.md` 10.4's table; a read of 1b against `docs/realtime-rules.md` | As each lands |
| **1j** | the owner's yes | The deploy; a build for friends | All of the above that is wanted |

**What can run together:** 1a, 1b and 1d from the start; 1f beside them. 1c and 1e after 1a and 1b.

**Phase 1's gate, before friends get a build:** a chosen look shows the same stack and the same board in the live room and the equipment room at every place (1d in the bundle); a picture-only board does nothing when clicked and is said to be a picture; the Mac and the phone show and set the same value; the owner's band, having chosen nothing, looks as before. And the owner knows the build still carries the look-alikes (section 10).

### Phase 2

| Step | Who | What | Needs |
|---|---|---|---|
| **2a** | stage-artist | The look-alikes written to `build-art/local-looks/` in 11.2's layout, with `looks.json` and the two `part.json` files; the `phone` folder's pictures | Phase 1 |
| **2b** | plugin-host | The pack's reader and rules (11.3), `followLooks`, 11.4's changes to `Member` and the files, `toneKingColour` to `lookChoice` | Phase 1 |
| **2c** | ux-designer | `Catalogue::read` adds a pack's part; the colour row from the rule; `StagePanel`'s amp menu, `itemForPlugin`'s names and the older room's amps go | 2b |
| **2d** | companion-sync, mobile-app | 11.5 | 2b |
| **2e** | stage-artist; architect checks the list | 11.7: the 942 files out of git, `stage.json`'s lines, `.gitignore`, the 16 lines in `CMakeLists.txt` | 2a to 2d built, in the same piece of work (11.6) |
| **2f** | plugin-host | `PluginPedals` out (11.8). **Done 2026-12-15, `762ffcf`**, ahead of the rest of Phase 2; the architect's review of its `clearPlugin` change: safe (`docs/realtime-rules.md` 3.3) | The tag `live-room-prototype` (made, on `5d69478`) and the coordinator's yes (given) |
| **2g** | qa-tester; ux-designer for the pictures | Phase 2's tests (section 18), `Tests/release_clean.py`; `docs/images` and `Design/` pictures looked at, those on `main` taken again in a copy with no pack | 2c, 2d, 2e |
| **2h** | architect | The docs again; a read of 2b and the timer change | As each lands |
| **2i** | the owner's yes | The pack copied to the data folder, and the deploy, together (11.6) | Everything above |

**Phase 2's gate, before the next release to `main`:** `Tests/release_clean.py` passes on a from-scratch build; a copy with no pack shows no look-alike anywhere, the phone included; a copy with the pack shows the owner's band as before.

## 15. Threads and real time

Nothing new on the audio thread in either phase, and nothing it reads changes.

- The three fields (and in Phase 2 `lookChoice` and what a rule last read) are plain message-thread state on `Member`, like `model` and `station`.
- `setAmpLook` does not call `touch()`: no gain, send, slot, node or connection depends on a look, so not even an atomic the audio thread reads is stored again. `setAmpShown` does what the direct write to `Member::amp` does today.
- The phone's `ampLook` reaches the setter the way every command does (`Remote::apply`, on the message thread); `/art/look/` reads one small file on the server's pool thread.
- Phase 2's `followLooks` reads parameter values with `getValue()` on the message thread a few times a second, exactly as `followPluginAmps` does now (JUCE's own cached copy; no lock; accepted in `docs/stage-photoreal-plan.md` 9.5). In a release it does nothing at all.
- The pack is one small JSON file and two parts read once at launch on the message thread, where `stage.json` is read today. Its pictures are decoded by `stage::Art`'s low-priority thread, like every layer.
- No new thread, lock, buffer or node. No latency.

The architect reads 1b, 2b and the timer change when they are built; by the above it expects nothing to flag.

## 16. Points for the owner

### Phase 1

1. **Which wins** (section 5): the player's choice, then the look-alike for one of the three, then the built-in amp's sound, then plain. Agreed?
2. **The phone's picker replaces the Amp chooser** (9), with Tone King's colours kept as a row in it. And the phone can no longer hide or show an amp during a take, as the Mac cannot.
3. **The picture-only board for other plugins** (6), as the owner asked: shown unless turned off, **three pedals** unless the player picks one to four. Is three the right start?
4. **The same pedal pictures for the built-in amp's real board and the picture-only board** (6): no extra rendering, and the words and the board doing nothing when clicked tell them apart. Or a visibly different board for the picture-only one, at the cost of a second set of renders.
5. **On the built-in amp the player cannot pick a number of pedals** (6): the room shows what is on their Pedals page, and they can only turn it off. Agreed?
6. **The built-in amp's pedals in one neutral finish** (6), their paints later if at all. Agreed?
7. **A scene does not change the look** (4). Agreed?
8. **An acoustic through a plugin shows an amp and a board** (3), with No amp one click away; the designer may propose that a new acoustic starts on No amp.
9. **The plugin list for friends** (3, step 1f): in Phase 1 (recommended), or friends are told to tick "Show every amp and effect plugin".
10. **A build for friends still carries the look-alikes** (10). Known and accepted for Phase 1?

### Phase 2

11. **Where the look-alikes live** (11.1): the data folder, read if present. Taken as agreed with the two phases; say if `deploy.sh` copying them into the installed app is preferred.
12. **A new Tone King starts cream** (11.4), not on the colour the plugin's own window last showed, because Live Room stops reading Neural DSP's settings file.
13. **The scripts that make the look-alikes, and `docs/plugin-pedals.md`** (11.7): leave them on `devel`, or move them off with the pictures.
14. **History and the v0.1.0 download** (12): leave, or replace the release's built app. Nothing is done about either without the owner's word.
15. **The phone page's pages for the three** (11.5) are drawn in their makers' colours in the page's own code, with an "Imperial" badge. Not pictures, and not moved by this plan. Keep, or have the mobile-app agent list what resembles the makers' panels. **Owner, 2026-12-14: the owner keeps his customised phone screens (Tone King, Nolly, Darkglass, Mantra), whatever a public release does; if they cannot ship, they live on his Mac only (preferably served from the local Looks pack, so no private branch has to be kept in step; a private branch is the fallback). Phase 2 must design this, never just delete them.**
16. **The other pictures named after real instruments** (`strat`, `lespaul`, `es335`, `pbass`, `pjbass`, `ric4001` in `Assets/` and the catalogues) are untouched by the owner's decision and by this plan. Named only so that it was a choice.

## 17. Later: no work now

Noted so they are not lost. None is planned, sized or assigned.

- **More unbranded generic amp families from the stage-artist**, so that the generic set does not feel thin: four heads and four cabs are few once every plugin shares them. The ids are words, so a new head or cab needs no change to the files or the protocol (`ampLooks` carries the list to the phones). What it does cost: `amp::headLooks()` is one list for the rooms and for the Amp page's looks of a sound, so a new head needs the Amp page's pictures too; and each new head is four more stacks at ten amp spots (three files each) and four cut-outs. Combos and other shapes that are not a head on a cab would need the item name and the picker thought through first.
- **Looks a player makes themselves**, in the pack's format (11.2): their own pictures of their own amp.
- **The built-in amp's pedals in their paints** in the rooms (section 6): the Amp page works a pedal's colour out as colour times the paint's light plus its sheen, so the rooms could do the same with a small mask for each pedal, if a render shows that a pedal 20 points wide gains from it. The picture-only board would stay in the neutral finish.
- **More generic pedalboards** (other pedal sets, a larger board), with the amp families above.
- **Audio Units on a player's instrument**: today VST3 only. "Any plugin a player has" may mean these too; that is plugin-host's work and its own plan.
- **Drums and keys through any instrument plugin**, beyond Superior Drummer.

## 18. Tests, and what was read and not checked

**Tests** (qa-tester; a builder runs only its own, once).

| Test | Phase 1 | Phase 2 |
|---|---|---|
| `Tests/amp_looks.py` (new), with `--test-looks` | `rigFor` by table (every row of section 5's order and section 6's table). In a copy: the default for the built-in amp follows its amp sound and impulse response; for another plugin plain 2 x 12, a bass bass 4 x 10; a choice wins, over a look-alike too; each part alone; No amp; refused during a take; undo; kept through quit and launch and with a saved player; a scene recall leaves it; the fixtures `stage_old_session.xml` and `stage_old_members.xml` load and are written back with no new attribute; the same stack in both rooms; the built-in board's count; a picture-only board: three by default, each size, none, kept and undone like the head and cab, unused on the built-in amp, hidden with No amp; in the equipment room it has no outline and a click on it does what a click on the amp does, never a pedals page | The pack's rules by table: made-up rules, made-up values, the three real rules' arithmetic against today's (`round (v x 3)`, above a half, the linked cab) |
| `Tests/phone_looks.py` (new) | `ampLooks`; the `rig` fields; `ampLook` sets head, cab and board, follows again, refuses a wrong word and during a take; `ampBoardKind` for the built-in amp, another plugin and No amp; the Mac's change read by the phone and the phone's by the Mac; `amp` still hides and still sets Tone King's colour (where it is installed); `/art/look/` serves a stack and nothing else | `ampKind` gone; `lookChoices` from a made-up pack; `lookChoice` |
| `Tests/stage_leads.py`, `Tests/stage_equipment.py` | New cases on the generic items, the built-in amp and a picture-only board (board and leads all or nothing, section 6's table), which run on a Mac without the three. The three's cases unchanged | The three's cases rewritten on a made-up pack |
| `Tests/stage_gear.py`, `Tests/stage_gear_pictures.py`, `Tests/stage_journey.py` | The picker in place of the amp row; the Sound card's picture | Run as a release by default (no pack); with `LIVEROOM_LOCAL_LOOKS`, on the owner's Mac only, the look-alike path, skipped and said so where the folder is not there |
| `Tests/stage_tab.py` | The amp row is the picker | The old menu is gone |
| `Tests/plugin_kept.py` part 8 | A look step in the same undo list as a picture step | |
| `Tests/amp_page.py` | The Amp page's pictures do not move when the player picks a look in Gear | |
| `Tests/stage_rooms.py`, `Tests/stage_still.py` | The same budgets, measured again with generic rigs, at the milestone | Again with the pack |
| `Tests/local_looks.py` (new) | | A made-up pack written by the test (tiny pictures; a rule on "Neural Amp Modeler" reading one of its own parameters, so no third-party plugin is needed): present, its item is drawn and follows the parameter; a picture missing, the generic amp; another `roomVersion`, the pack refused; absent, nothing of it; `/art` from its `phone` folder and 404 without |
| `Tests/release_clean.py` (new) | | 11.7 |
| `Tests/stage_pedals.py`, `Tests/plugin_pedals.py` | Unchanged | Go with 2f. **Gone, `762ffcf`** |
| `Tests/plugin_page.py`, `plugin_screen.py`, `stage_fold.py` and the others that load the three for what they do, not how they look | Unchanged | Unchanged |

`Tests/stage_scene.py` and `stage_live*.py` are the stopped live room's and untouched here; `Tests/stage_photo.py` is already out of use.

**Read for this plan:** `docs/product-direction.md`, `docs/redesign-status.md`, `docs/architecture.md` (sections 1 to 4.1 in full; 4.2 to 10 by search), `Design/03-stage.md` (revisions U and T in full), `docs/protocol.md` (the commands and `rig` rows), `docs/glossary.md` (the rows used), `docs/stage-photoreal-plan.md` 10.4 and 10.7, `Design/07-built-in-amp.md` (A5, A17 by search); `Source/Engine.h` (`Member`), parts of `Source/Engine.cpp`, `Source/StageArt.h/.cpp`, `Source/Art.h`, `Source/Amp.h`, `Source/GearRoom.cpp`, `Source/GearSidebar.cpp`, `Source/StagePanel.cpp`, `Source/Remote.cpp`, `Source/PluginPedals.*`, `CMakeLists.txt`, `.gitignore`, both `stage.json` files, the heads of the Stage's tests; the other session's uncommitted changes to `Source/StageArt.*`, `GearRoom.cpp` and `GearSidebar.cpp`, by `git diff`.

**Not checked:**

- Nothing was built or run. No number here was measured except file counts and sizes on disk.
- What the phone server does with a command it does not know, and whether today's `amp` is really accepted during a take: read as an if-chain with no check, not tried.
- That the sidebar's cut-outs are a fit size and weight to send to a phone (`/art/look/`).
- How many lead pictures the generic stacks need, whether one board plank serves four counts, and whether one set of pedals looks right both as a real board and as a picture (section 6): the stage-artist's to say.
- How the Stage and `GearRoom` tell pieces under the pointer apart today was read only in `GearRoom.cpp`; that a board can be made to pass its click to the amp without other changes is not tried.
- Whether the generic stacks fit the 170 MB budget as the look-alikes did.
- `Assets/remote.html` was searched, not read through; the three's pages in it may ask for other pictures than the two found, and where the new block goes on the player's page is the designer's.
- `Design/04-mixer-and-phone.md` was not read; step 1a is where the phone's picker meets it.
- The pictures under `Design/` and five of six under `docs/images/` (section 12).
- Whether the built app attached to v0.1.0 was made from a clean copy of `main`; section 12 assumes it carries what `main` does.
- `Source/StageScene.*`, `Source/PlayerScreen.*` and `Source/MainComponent.cpp`'s older room were searched for the names, not read.
- The owner's data folder was not read. What the owner's instruments have saved (`toneKingColour`, `amp`) is taken from the code that writes them.
- The remote was asked once for its tags (`git ls-remote --tags origin`, read only), to say which tags are on GitHub.
