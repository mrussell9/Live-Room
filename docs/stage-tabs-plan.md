# The Stage as player tabs: plan of the code changes

Architect, night of 2026-12-16. Branch `stage-tabs` (worktree `liveroom-stage-tabs`, cut from `devel` at `55873c8`). Planning only: no source was changed to write this.

The owner's decision (2026-12-16): the rendered room and gear pictures leave the app. The Stage becomes a row of tabs: MAIN MIX, one tab per player, + ADD PLAYER. A player's tab has four sections, INPUT › PLUGINS › MIX › OUTPUT. The MAIN MIX tab has MIX and OUTPUT. The top-level Mixes tab goes away (Stage, Studio). The look follows plugin-maker interfaces.

Read with: the ux-designer's mock-up `Design/mockups/player-tabs.html`, its pictures `Design/mockups/img/player-tabs-*.png` and `Design/mockups/tokens-tabs.css`. `Design/10-player-tabs.md` was not written yet when this plan was; only its mock-up and tokens were. **Where they differ: Design/10 decides how things look and where they sit; this plan decides what the engine backs, what is reused, and the order of work.** The mock-up calls the four sections "pages"; this plan says "sections". Builders use Design/10's word on screen.

**Corrected the same night (the owner, through the coordinator):** a player can have several instruments, each with its own input or inputs and its own plugin. So **INPUT and PLUGINS belong to an instrument; MIX and OUTPUT belong to the player.** A player's tab is the player's whole group of instruments, with an instrument selector; INPUT and PLUGINS show the selected one. Section 2.1 is how that maps onto the engine. Where the mock-up differs (it lists the instruments inside INPUT and again inside PLUGINS), the selector replaces both lists.

**As built in step a (ux-designer, 2026-12-17).** Where this plan and the build differ, the build and its reasons:
- The beginner-advocate's review is built in (Design/10 revision A): **Mute for everyone** on the page row, key M one meaning (the M row of the keys table below is changed), ▶ Play / ■ Stop and "Take 4 kept. ▶ Play it back", the scene bar's SCENE caption and **Update scene** / **Save as new scene**, the standby bar with **Make live** (a chip only selects), **2 phones connected**, **Safety limiter**, Speakers, "Takes start at these levels".
- No `MixOutputs` file: the output rules are reached through `MixerPanel::outputRows`, `chooseOutputFor` and `outputWarningOf`, which use the Mixes tab's own code, so the two cannot drift and nothing was moved while the old Stage is the fallback. c1 can lift them out when the Mixes tab goes.
- No `ChannelStrip::Skin`: a `ptLook` flag on the strip (and on MixerPanel's group heads) set by the embedded MixerPanel. One look is all that is needed; a skin object can come if a third look does.
- No `PlayerPage` file: the pages are classes inside `StageTabs.cpp` (InputPage, PluginsPage, OutputPage, AddPage), the Mix page is the embedded `MixerPanel`.
- Scenes: the setlist is a menu (recall, Update scene, Save as new scene, Rename, Move up/down, Delete) in place of a copy of `ScenesPopover`; renaming is typed into the scene field. Nothing copied from `StagePanel.cpp` but the remove and attach rules.
- The window: in tabs mode `MainComponent` gives the Stage the whole window and places its own controls on the tabs' top bar and footer (`layoutTabsMode`); the Mixes button and the shell's Output master are hidden on the Stage (the Main mix tab has the Output master); the Studio keeps the shell strip.
- Left: arrows outside the Mix page (stepping players and instruments) are not built; [ ] and Ctrl Tab do it. The plugin chain (Phase 2), Notes arriving for MIDI, and the drag of tabs are not built. The Input page's true input meter for plugins (Phase 1b) is built (2026-12-17: `Member::inputLevel`, `Design/10-player-tabs.md` 4.3).

## 0. The short version

0. **A tab is a player's group, not one `Member`.** The group is the player's own `Member` plus everything attached to it. INPUT and PLUGINS take an instrument's id, MIX and OUTPUT the player's id; the two ids are the same number for the player's first instrument, and are still passed separately (section 2.1).
1. **Three steps, each a working app.** (a) the new Stage beside the old one, chosen by a switch; (b) the Mixes tab gone in the new shell, its controls rehomed; (c) the old Stage, the pictures and the rooms deleted, in two halves: c1 the pictures and everything that draws them, c2 the rooms and places out of the engine and the phone protocol.
2. **Reuse, not rewrite.** `MixerPanel` (strips, More me, Copy mix, mute in a mix, limiter light) is embedded for the MIX section and for MAIN MIX. `PlayerScreen` with its `PluginPlace` (the plugin embed, its states, presets, own window) is the right side of PLUGINS. `GearSidebar`'s plugin list and "What do they play?" are kept. New code is the tab row, the section row, the INPUT section, the chain list and the OUTPUT section.
3. **No audio-thread code changes in a, b or c.** Confirmed by reading: every call the new Stage makes is an existing message-thread setter.
4. **Four things in the brief and the mock-up are not backed by the engine today** and are not drawn until they are (CLAUDE.md: "Do not draw a control the engine cannot back"):
   - a **chain** of plugins per instrument (add, reorder, bypass). An instrument has exactly one plugin (`Member::plugin`, `Member::pluginNode`; `Engine::rewire`, `Engine.cpp:2942`). Tonight the chain list shows one plugin per instrument with Change and remove (Direct). The mock-up already marks the chain as "Phase 2: needs the engine".
   - an **input meter before the plugin** ("Loudest", "Aim here", Clip). The engine meters an instrument only after its plugin (`Member::sendLevel`). Tonight INPUT shows that bar under the words the mock-up uses for it, "Sound after the plugin".
   - **solo** in the Main mix. There is none in the engine for live channels. Mute for everyone exists (`Engine::setMuted`).
   - **two instruments of one player live together.** The engine's rule is one live instrument per player, with their microphone and audio sources always live beside it (`Engine::chooseLive`, `updateStandby`; the owner's word of 2026-12-11; `Tests/live_rule.py`). So several entries of the selector can read Live at once (a guitar, the voice, a tablet), but never two guitars, or a guitar and keys. The selector is written on what the engine does; changing the rule is engine work (section 6).
   Section 6 has the engine work for each, for after tonight, with a real-time review.
5. **Rooms go entirely.** They exist only for the pictures. Old band files open; nobody's sound, level or mix changes. `/state` loses `room`, `station`, `notInRoom` and the amp-look fields; the phone page loses "Amp picture".
6. **App size: 493 MB to about 48 MB** (measured on this worktree's `build-drums` bundle: 22 MB program, 25 MB `Resources/amp`, 445 MB of room pictures that go).

## 1. What was found in the code (the facts the plan stands on)

| Fact | Where | What it means here |
|---|---|---|
| One plugin per instrument | `Engine.h` `Member::plugin`, `pluginNode`; `Engine::rewire` | PLUGINS shows one plugin per instrument. No add-to-chain, reorder or bypass tonight |
| A player is a group of `Member`s: their own, plus attached instruments, a microphone and audio sources. Each has its own input, plugin, level, pan, mute and slot in every mix | `Member::ownerId`, `Engine::attachmentsOf`, `instrumentsOf`, `micOf`, `attach` | A tab is the **group**. INPUT and PLUGINS show the instrument chosen in the tab's selector (section 2.1) |
| One instrument of a player is live, the others on standby (loaded, silent); microphones and audio sources are never on standby | `Member::activeId` (on the player), `Member::standby`, `Engine::activeInstrument`, `chooseLive`, `setActive`, `updateStandby` | What the selector's Live and Standby read and call |
| A player's mix lives on the player's own `Member` only | `Member::mixIndex`, `mixOutput`, `mixLevelDb`, `mixClick`, `sends` ("unused on the extra things they carry") | MIX and OUTPUT always take the player's id, whichever instrument is selected |
| Mute for everyone and the level in the Main mix are per instrument, not per player | `Engine::setMuted (Member&)`, `setGainDb (Member&)` | The mock-up's MUTE and "In the Main mix" in the page row act on the **selected instrument** and must name it, or sit on its selector entry. A mute of "the player" does not exist in the engine |
| An input is one channel, or a pair for an audio source and for a kit's own module sound; an instrument plugin is played over MIDI | `Member::inputChannel`, `inputRight`, `takesPair()`, `hearsModule()`, `midiInput`; `Engine::setInput`, `setInputPair`, `setMidiInput`, `setModuleSound` | What INPUT shows for the selected instrument (section 2.1) |
| The only per-instrument meter is after the plugin | `Member::sendLevel`, `level`; `GearSidebar::tick` uses `sendLevel` | No "Loudest" or Clip on INPUT tonight |
| No per-instrument "notes arriving" | `MidiLog`, `DrumHits` are for every device together | Leave "Notes arriving" out, or show it for drums only from `DrumHits` if Design/10 wants it; otherwise section 6 |
| Mute for everyone is the engine's; no solo | `Engine::setMuted (Member&, bool)` | The mock-up's MUTE in the page row is backed. No S buttons |
| A player's level in the Main mix | `Engine::setGainDb` | The mock-up's "In the Main mix" knob is backed (it is the fader the Main mix strip has) |
| Main mix level and limiter light | `Engine::setMasterDb`, `masterLevel`, `limiterDb`; `MasterControls` in the shell | Backed. The limiter has no switch: a light only |
| Hears through, Mix level, Too loud | `Engine::setMixOutput`, `setMainOutput`, `setMixLevelDb`, `Member::mixLimiterDb`, `mixTooLoud`; `MixerPanel::playingAt`, `outputWarning`, `chooseOutput` | Backed. The who-plays-where rules live in `MixerPanel` and are lifted out for OUTPUT (section 3) |
| More me, Copy mix, Undo copy are UI-side | `MixerPanel::moreMe`, `setMoreMe`, `copyMix`, `undoCopy` | They stay in `MixerPanel`; only their place changes |
| The built-in amp's Pedals, Amp, Cab pages | `Engine::showPluginPage` | The mock-up's PEDALS / AMP / CAB on the plugin's card are backed |
| What needs fixing does not depend on the room | `PlayerNeeds.h` (`needs::Fix`: input, plugin, loadAgain, headphones, playerScreen) | Each fix maps to one section: input to INPUT, plugin and loadAgain to PLUGINS, headphones to OUTPUT |
| The rooms and places are only pictures and a limit on players | `Engine.h:733-865`; "no node, connection, gain, send, slot or atomic depends on the room" | Removing them touches no audio |
| `Member::model` also says "acoustic" | `Member::isAcoustic()` | `model` stays in the engine and the files. Only choosing a picture goes |
| An old rule gives a second guitar its amp back in files with no `stageRoom` | `Engine::applyBandXml` (`fromBeforePlaces`, `Engine.cpp:4364`) | It must be deleted in c2, or it fires for every file again once `stageRoom` is no longer written (the bug fixed on 2026-12-16) |
| The phone page already survives a build without pictures | `remote.html` `lookImage` ("a build without the room's pictures: words only") | Nothing breaks on the phone at c1; its dead parts are removed for tidiness |
| Non-Stage tests drive the Stage's test words | `plugin_screen.py`, `plugin_edges.py`, `plugin_effects.py`, `plugin_audio.py`, `plugin_files.py`, `plugin_page.py`, `amp_page.py`, `amp_band.py`, `studio_effects_panel.py` use `do stagetab activate / select / key / windowkey / dump / screen ... / popover ... / remove` | The new Stage keeps those words and the dump's `screen` object, so these tests need little or no change |

## 2. The shape of the new Stage

```
MainComponent                      the window: shell, menus, commands, Record take, help line
  StageView (new, a small base)    what the window asks of "the Stage tab": both Stages are one, until c1
    StageTabs (new)                the new Stage tab
      top controls                 scenes, click, tempo, signature, tap (copied from StagePanel)
      TabRow                       MAIN MIX | one per player | + ADD PLAYER
      PlayerPage (new)             one component, pointed at the chosen tab: show (playerId, instrumentId)
        page row                   the player's name, the "more" menu, the section selector
        InstrumentSelector (new)   one entry per Member of the player's group, + Add instrument   (section 2.1)
        INPUT    InputSection (new)       of the selected INSTRUMENT: Comes in on / Played from, the bar, drum buttons
        PLUGINS  ChainList (new)  +  PlayerScreen (reused, "tabbed")  ->  PluginPlace      of the selected INSTRUMENT
        MIX      MixerPanel (reused, embedded, fixed on this PLAYER's mix; the selected instrument's strip lit)
        OUTPUT   OutputSection (new) on rules lifted from MixerPanel                       of the PLAYER
      MAIN MIX   the same PlayerPage with two sections: MixerPanel on mix 0, OutputSection on mix 0
      + ADD      GearSidebar's "What do they play?" page, without pictures
  StudioView                       unchanged
```

Rules of the structure:

- **One of each.** `StageTabs` owns one `MixerPanel`, one `PlayerScreen` (so one `PluginPlace`), one `InputSection`, one `OutputSection`. Changing tab points them at another player (`MixerPanel::selectMix`, `PlayerScreen::show`); no set of components per player. This keeps the plugin embed's rules (two kept views, one live) as they are.
- **Never re-parent the plugin's place.** `PluginScreen` watches its parents' position and visibility. `PlayerScreen` gets one parent at construction and is shown or hidden, never moved to another parent. Leaving PLUGINS hides it, which is the path a tab change takes today.
- **Ids, never `Member*`,** and `refresh()` only notes, `tick()` does the work, as `StagePanel` and `MixerPanel` do.
- **The mix model does not change.** Input sources -> each instrument's plugin -> Main mix and each player's mix -> outputs. The MAIN MIX tab is the band's (what the room hears and what a band take is mixed from), so it is not under any player: first tab, neutral colour, where the app opens. A player's MIX and OUTPUT are that player's own mix bus and where it plays. Who may change what from a phone is unchanged.

### 2.1 Players, instruments and the selector

**How the screen's words map onto `Member`.** The engine has no "player" and "instrument" types: both are `Member`s.

| On screen | In the engine |
|---|---|
| A player (a tab) | A `Member` with `ownerId == 0`. It is at once the player (name, mix, phone) **and** their first instrument (type, input, plugin, level). For a singer it is their voice |
| The player's group (what the tab holds) | That `Member` plus `Engine::attachmentsOf (player.id)`, in the order of `Engine::members` |
| An instrument (a selector entry) | Any `Member` of the group whose `type` is not vocals: `Engine::instrumentsOf (player)`. Exactly one is live: `Engine::activeInstrument (player)` (kept as `player.activeId`; -1: none). The others have `standby == true`: plugin loaded, silent, level kept |
| A microphone (a selector entry) | A `Member` of the group with `type == vocals` and `source == false`: the singer's own `Member`, or the one a player was given (`Engine::micOf`; at most one attached). Never on standby |
| An audio source (a selector entry) | `type == vocals` and `source == true` (a tablet, a phone). Never on standby. Takes a stereo pair |
| Its name | `Engine::instrumentName (m)`: the name its player gave it (`Member::label`), else "Electric", "Electric 2". Renamed with `Engine::setInstrumentName` |

**Two ids, always.** `PlayerPage::show (int playerId, int instrumentId)`. `playerId` is the tab, MIX and OUTPUT. `instrumentId` is INPUT and PLUGINS. For the player's first instrument they are the same number; code never infers one from the other except through `Member::ownerId` (`owner = m.ownerId != 0 ? find (m.ownerId) : &m`, the line the engine itself uses). `StageView::select (memberId)` keeps today's meaning, "a player or one of their instruments": it opens the owner's tab and selects that instrument. `selected()` answers the instrument, `openPlayer()` the player, as `StagePanel` does.

**What the selector reads** (every tick's refresh, from the engine, nothing kept):

| Shown on an entry | Read from |
|---|---|
| Which entries, in which order | the player's `Member`, then `attachmentsOf (player.id)` |
| Kind and icon | `type`, `source`, `isAcoustic()` |
| Name | `instrumentName (m)` |
| Live, Standby, or "always live" | `m.standby`; a vocals-type entry has no state |
| What it comes in on, in a few words | `inputChannel`, `inputRight`, `midiInput` through `Engine::inputChannelNames()` (what the sidebar's Input row says today) |
| Its sound, in a word | `needs::soundName (m)`: the plugin's name, "Direct", "No plugin" |
| A warning mark | `needs::of (engine, player, take)`: each `Need` carries the `memberId` it is about. A headphones need is the player's and marks OUTPUT, not an entry |
| A small meter | `m.sendLevel` (0 on standby), as the tab's own meter |
| Muted for everyone | `m.muted` |

**What the selector calls** (each an existing message-thread setter; none is new):

| Action | Call | Refused when |
|---|---|---|
| Click an entry | **Selection only**, kept in `PlayerPage` per player (`std::map<int, int>`), nothing in the engine. INPUT and PLUGINS show it; in MIX its strip is lit (`MixerPanel::selectChannel`) | never |
| Make live | `Engine::chooseLive (instrument)`: it goes live, the player's other instruments go to standby, the microphone and sources stay. Returns the words to show when refused | a take is recorded or counted in |
| Put on standby (the live one) | `Engine::setActive (player, -1)`: none of their instruments is live | a take (asked through `pluginChangesAllowed()`, as `StagePanel::setState`) |
| + Add instrument | `Engine::attach (player, type, acoustic, source)`: electric, acoustic, bass, keys, drums, an audio source; a microphone only if the player is not a singer and `micOf (player.id) == nullptr` (the list of `StagePanel::showAttachMenu`). The new entry is selected | a take |
| Rename | `Engine::setInstrumentName` | never |
| Remove | `Engine::removeMember (instrument.id)` for an attached one, after the question `StagePanel::askToRemove` asks. **The player's own first entry cannot be removed alone**: its `Member` is the player, and `removeMember` on it takes the whole group. Its menu says "Remove Yash..." (`GearSidebar::removeWords` already does) | a take |

Choosing an entry does **not** make it live. That is new: since 2026-12-11 "the one chosen in Gear is the live one". It is separated here because the correction's point is setting up a second instrument (its input, its plugin) while the first is still playing; the engine never minded, and a click on a stored instrument already selects without making live. If the owner wants the old rule back, it is one line (`chooseLive` in the click).

**What INPUT shows for the selected instrument**, by what the `Member` is:

| The instrument | Shown | Calls |
|---|---|---|
| One channel in (guitar, bass, a microphone, keys through an effect) | Comes in on: one input | `Engine::setInput (m, channel)`; -1 is "No input". Channels from `secondInputBase` up are the second audio device's |
| A stereo pair (`m.takesPair()` and no MIDI: an audio source) | Left and Right | `Engine::setInputPair (m, left, right)` |
| Played over MIDI (`m.isInstrumentPlugin()`, or drums or keys with no plugin yet) | Played from: one device, every device, none | `Engine::setMidiInput` |
| Drums | Played from, and Kit module's own sound with its pair | `setMidiInput`; `Engine::setModuleSound`, `setInputPair` (`m.hearsModule()` says whether the pair is what is heard) |

The menus themselves are `ChannelControls`'s, borrowed as `StagePanel::showInputMenu` borrows them, so every case above is built by code that exists.

**PLUGINS for the selected instrument:** `PlayerScreen::show (instrumentId, false)` and `GearSidebar::show (instrumentId)` already take an instrument. `ChainList` shows that instrument's path (its input, its plugin, "To the mixes"). An instrument on standby can be opened, changed and set up; the mock-up's banner ("On standby ... Make live") says so.

**MIX and OUTPUT for the player:** `MixerPanel::selectMix (playerId)`; `OutputSection` on `playerId`. Every `Member` of every group is a strip in the mix, grouped under its player, as `MixerPanel::collect` builds them today. A player past the eighth has no mix of their own (`mixIndex < 0`): both sections say so.

**The tab itself** shows the player: name, the stripe, what is live ("Electric + Voice"), the worst warning of the group, the loudest meter of the group. Its right-click menu holds what is the player's: Rename, Keep a copy for later (`Engine::saveMember`), Remove.

**Phones are unchanged.** A phone already sees the group as `members[].rig[]` and makes an instrument live with `live`, which is `chooseLive`.

## 3. File by file

### 3.1 Reused as it is

| File | Why |
|---|---|
| `PluginPlace.h/.cpp`, `PluginScreen.h/.cpp/.mm`, `PluginEditors.*`, `Snapshot.mm`, `win/PluginScreenWin.cpp` | The plugin embed, untouched. On Windows the place still answers "not here" and PLUGINS shows `PlayerScreen`'s existing "opens in its own window" state |
| `PlayerNeeds.*` | The orange lines, the sign, the list. `needs::all` takes the players' order from the new Stage (the band's order) |
| `ChannelStrip.*` (drawing aside, see 3.3) | The strips of every mix |
| `Presets.*`, `AmpPage.*`, `Amp.*`, `Assets/amp` | The built-in amp is a plugin interface: it keeps its pictures |
| `DrumNotesPanel.*`, `MidiMonitor`, `HatPedalPanel`, `RemotePanel`, `ChannelControls` (in `MainComponent`) | Opened from INPUT and the footer as today. `ChannelControls` still builds the Input and Plugin menus |
| `Credits.cpp`, `Assets/stage/credits.json`, `Assets/software_credits.json` | Kept. The stage-artist says later which picture credits still apply to `Assets/amp`; too many credits harm nobody, too few would |
| `Studio/*` | Unchanged. `StudioView::onOpenOnStage` still calls `openFromStudio` |

### 3.2 New

| File | What | Notes |
|---|---|---|
| `Source/StageView.h` | Abstract base of the Stage tab: every call and callback `MainComponent` uses on `stage` (`refresh`, `tick`, `select`, `selected`, `keyPressed`, `test`, `goToFix`, `makeLive`, `take`, `openFromStudio`, `showAddSheet`, `added`, `saveNewScene`, `updateScene`, `idleHelp`, `pluginMayShow`, `playersInOrder`, `openPlayer`, `recordingNow`, `toolbarRightReserve...`, `wantsNoCaption`, the `on...` callbacks, static `callOut`). Calls only the old Stage has (`showRoomPicker`, `refusedSceneShown`, `showAddSaved`) are virtuals that do nothing by default | `StagePanel` derives from it with no other change. `MainComponent::stage` becomes `std::unique_ptr<StageView>` |
| `Source/StageTabs.h/.cpp` | The new Stage tab: the scenes, click, tempo, signature and tap controls (**copied** from `StagePanel.cpp`: `Drawn`, `TempoField`, `ScenesPopover`, `fillToolbar`, `showScenes`, `startSceneRename`, `saveNewScene`, `updateScene`), `TabRow`, the right-click menu of a tab (from `StagePanel::showCommandMenu`, `askToRemove`, `removeNow`, `showAttachMenu`, `setState`, `chooseInstrument`), keys, `goToFix`, the test words | Copied, not shared: the old file is deleted whole in c1, so nothing is kept twice for longer than the night, and the old Stage is not touched while it is the fallback |
| `TabRow` (in `StageTabs.cpp`) | Model it on `ThinStrip` (`PlayerScreen.cpp:1822-2049`), which already draws a player's stripe, name, warning dot and meter and has test hooks. Add the MAIN MIX entry, + ADD PLAYER, and scrolling for many players | The band's order (`Engine::members`, owners only). No drag to reorder: the engine has no call for it |
| `Source/PlayerPage.h/.cpp` | `show (playerId, instrumentId)`. The page row (the player's name, more menu, section selector with its warning marks), the instrument selector, and the switch between the four bodies. Also serves MAIN MIX with two sections and no selector | `enum class Section { input, plugins, mix, output }`. The selected instrument is remembered per player while the app runs; a tab opened afresh selects what the player is playing (`StagePanel::liveOf`'s rule, copied) |
| `InstrumentSelector` (in `PlayerPage.cpp`) | Section 2.1: one entry per `Member` of the group, + Add instrument, each entry's menu (Make live or Put on standby, Rename, Remove). The logic is the Instruments rows of `GearSidebar::layPlayer` (the first 200 lines of that function) and `showRowMenu`, without the look and Amp picture pickers; `StagePanel::showAttachMenu`, `setState`, `askToRemove` | Mute for everyone and the level in the Main mix are the selected instrument's (`setMuted`, `setGainDb`): drawn on its entry or named for it, as Design/10 places them |
| `InputSection` (in `PlayerPage.cpp`) | For the selected instrument, by its kind (the table in 2.1): Comes in on (the Input menu through `ChannelControls`, as `StagePanel::showInputMenu`), Left and Right for a pair, Played from (`Engine::setMidiInput`), the bar (`Member::sendLevel` through `ui::PeakHold`), Drum pads, Hi-hat pedal, MIDI monitor, Kit module's own sound (`Engine::setModuleSound`) | The "sound has come in" check for a new player is `GearSidebar::tick`'s (`sendLevel` over 0.2) |
| `ChainList` (in `PlayerPage.cpp`) | The left panel of PLUGINS for the selected instrument: its input, its plugin card (name, kind, preset line, PEDALS / AMP / CAB for the built-in amp), "To the mixes" | It reads the chain through **one** function, `chain::slots (engine, instrumentId)`, which today returns zero or one entry. When the engine has a chain, only that function and the card's extra controls change |
| `OutputSection` (in `PlayerPage.cpp`) | Hears through / Output as a list in the page, Mix level / Output master, the Lim light, Too loud, the warnings | On `MixOutputs` below |
| `Source/MixOutputs.h/.cpp` | The rules lifted out of `MixerPanel`, as free functions: the rows of the output list (`Off`, pairs, single outputs, who else plays there, the unavailable one), `choose`, `outputWarning`, `warningHelp`, `freePair`, `playingAt` | `MixerPanel::openOutputMenu` builds its menu from the same rows, so the two cannot drift while both exist |
| `ui::pt` tokens (in `MainComponent.h`, beside `ui::`) | The C++ twin of `tokens-tabs.css`, same names | New components draw with these from the start |

### 3.3 Changed

| File | Change | Step |
|---|---|---|
| `MixerPanel.h/.cpp` | `setEmbedded (true)`: no mix selector (buttons and the one-menu form), no Output / Hears through menu, no pinned strip, no Record take reserve, no "Go to Stage"; More me, Hears the click and Copy mix from laid in a side panel (a player's mix) as the mock-up has them. Everything else is the same code: `selectMix`, strips, groups, folding, pan, mute in a mix, the mute menu, `followLimiters`, hints, keys, `test`. "Muted for everyone" and the empty state call back to the Stage (`onShowOnStage` goes to that player's tab; the empty state's button is Add player) | a |
| `MixerPanel.cpp` | Output rules moved to `MixOutputs` (a move, no change in behaviour: `Tests/mixer_tab.py` holds it) | a |
| `ChannelStrip.h/.cpp` | A `Skin` (colours, fader cap, meter fill) handed in by whoever owns the strip; default is today's. The Stage's `MixerPanel` passes the `ui::pt` skin. **No fork** of the strip: the Studio's Song mixer keeps the default | a |
| `PlayerScreen.h/.cpp` | `setTabbed (true)`: no slide, no back button (but "Studio" when opened from a track), no Gear view, no `GearRoom` made, no sidebar beside the plugin and so no fold; the header drawn as the mock-up's line over the plugin (name, Change, preset, Save, Open full size); the plugin list shown in the body in place of the plugin while one is chosen. States, messages, presets, own window, `cover` / `uncover`, `describe`, `test` unchanged | a |
| `GearSidebar.h/.cpp` | Width no longer fixed at 320 when tabbed. Used for two pages only: the plugin list (`layPlugins`, `choosePlugin`, `chooseNoPlugin`, `changePlugin`, `putBack`: the rule that a change of plugin never loses a sound) and adding (`layAdd`, `addKind`, `finishAdding`), drawn without cut-outs | a; trimmed in c1 |
| `MainComponent.h/.cpp` | `stage` is a `StageView`; which Stage is made is asked once at start (below). Step b: in the new shell no Mixes tab, View > Main mix (Cmd 2) opens the Stage on MAIN MIX, `showMixer` and `testMixer` go to the Stage's embedded mixer, the amp page's `openHearsThrough` and the needs' headphones fix go to OUTPUT | a, b |
| `Tests/lr.py` | `start()` passes `LIVEROOM_STAGE=room` unless the test set `lr.STAGE = 'tabs'`, so every existing test keeps meeting the Stage it was written for until it is rewritten | a; the line goes in c1 |
| `Studio/StudioTest.cpp` | `do stagetab` and `do mixertab` reach whichever Stage runs | a, b |

**The switch.** One function, `stageTabsOn()`: environment `LIVEROOM_STAGE` is `tabs` or `room`; with neither, a constant. The constant is `room` while step a is built and becomes `tabs` in step a's last commit, so the app opens on the new Stage from then on. Only one Stage is ever constructed, so there is never a second plugin place.

**Test words the new Stage keeps** (so the plugin, amp and Studio tests go on working): `select <id>|none` (none: MAIN MIX), `activate <id>` (that player's tab, PLUGINS, that instrument), `key`, `windowkey`, `dump <file>` with `selected` and the `screen` object (`PlayerScreen::describe`), `screen ...` (to `PlayerScreen::test`, `screen plugin ...` to the place), `screen press back` (the way back to the Studio), `popover ...`, `remove <id> now`, `credits`. New: `tab main|<playerId>|add`, `section input|plugins|mix|output`, `instrument <id>` (select, nothing else), `live <id>`, `standby <id>`, `addinstrument <playerId> <kind>`, `chain press <words>`, `input press <words>`, `output choose <words>`; the dump gains `tabs`, `tab`, `player`, `instrument`, `instruments` (id, name, kind, live, standby, selected, warning, rect), `section`, `sections` (name, rect, warning), `mixer`, `output`. `do mixertab mix 0` selects MAIN MIX and MIX; `mix <id>` that player's tab and MIX; the other words go to the embedded `MixerPanel::test` unchanged.

### 3.4 Deleted

| File or part | Lines | Step |
|---|---|---|
| `StagePanel.h/.cpp` (the room's markers, band strip, Stands at, room picker, plate, refused notice, empty card, the old toolbar) | 5,086 | c1 |
| `RoomComponent` (`MainComponent.h:283-422`, `MainComponent.cpp:29-259`) and `StageRoom.cpp` | about 1,830 | c1 |
| `StageArt.h/.cpp`, `StageTint.cpp`, `win/StageArtWin.cpp` | 2,959 | c1 |
| `GearRoom.h/.cpp` | 720 | c1 |
| `Looks.h/.cpp` (which amp picture an instrument shows) | 625 | c1 |
| In `GearSidebar.cpp`: `namespace gear` (cut-outs), `layAmpPicture` and its helpers, the look picker, the full-room page (`roomFull`, `layFull`, `moveToBigger`, `wantSaved`, `addSaved`), `layPlayer`'s rows now in INPUT, PLUGINS and OUTPUT, the callbacks for Stands at and amp menus | about 1,200 | c1 |
| In `PlayerScreen.cpp`: the slide, Gear view, `Fold`, `Shade`, the not-tabbed branches; `ThinStrip` | about 500 | c1 |
| In `MixerPanel.cpp`: the not-embedded toolbar (`MixButton`, the one-menu form, `resized`'s fitting table), `MenuBox` for outputs, the pinned strip if OUTPUT replaced it | about 500 | c1 |
| In `MainComponent`: the Mixes tab (`mixerTab`, `mixerShown`, `cmdMixer` as a tab), `cmdChangeRoom`, the saved-player "full room" branch (`MainComponent.cpp:3207`), Undo's "move" branches | small | c1, c2 |
| `StagePlaces.h/.cpp` and the engine's rooms and places (section 4.2) | about 1,650 | c2 |
| `Main.cpp`: `--test-places`, `--test-looks`; `StudioTest.cpp`: `station`, `pieces`, `room` words | small | c1, c2 |

About 14,000 lines of C++ leave; about 3,000 are written.

## 4. Removing the pictures and the rooms

### 4.1 Pictures (step c1)

- **Assets.** Delete `Assets/stage/catalogue`, `Assets/stage/small`, `Assets/stage/solo`, `Assets/stage/equipment` (134 + 162 + 96 + 53 MB). Keep `Assets/stage/credits.json` where it is (it is built into the app by name) and `Assets/amp`.
- **CMake.** Remove `LIVEROOM_STAGE_ART` and its two values, `Source/StageTint.cpp`, `Source/StageRoom.cpp`, `Source/StagePanel.cpp`, `Source/GearRoom.cpp`, `Source/Looks.cpp` from `target_sources`; add the new files. In the `POST_BUILD` command keep only the `Assets/amp` mirror; replace the four stage mirrors by **one command that removes `Resources/stage`, `stage-small`, `stage-solo` and `stage-equipment`** from the bundle (and from `Resources` beside the `.exe`), or an existing build folder keeps 445 MB of pictures nobody reads. Run `cmake -S . -B build-drums` after.
- **Phone.** `Remote.cpp`: drop the `/art/look/` route, `describeAmpLook`, `ampLookChoices`, the `ampLook` command. `remote.html` (mobile-app): remove the Amp picture row and sheet and the three `/art/look/` pictures on the Tone King and Nolly screens (they already hide themselves when the picture is missing). `amp` on a rig row and the `amp` command (Tone King's colour, which skins the phone's own Tone King screen) stay: they need no picture.
- **Engine, with the pictures:** `Engine::setAmpLook`, `setAmpShown`, `Member::ampHead`, `ampCab`, `ampBoard` (read and passed over in old files, not written), `followPluginAmps` and the Nolly and Darkglass fields it fills (a poll of plugin parameters on the message thread, only for the pictures). `Member::amp` and `toneKingColour` stay as plain saved values.
- **The room's limit is switched off in c1**, before the rooms are taken out in c2: `Engine::canAddPlayer()` answers true and a scene is no longer refused for the room. Otherwise a band saved in the Solo or Small room could add nobody and would have no picker to move with.
- **Left alone:** `art/` (the Blender scripts), `Assets/models`, `Assets/room`. They never enter the app. Whether to delete them from the branch is the owner's and the stage-artist's call; `art/amp_page*.py` still makes the built-in amp's pictures.

### 4.2 Rooms and places (step c2): recommendation, remove them entirely

They carry no sound. Kept, they would be a limit with no screen to explain it and 1,650 lines nobody can see working.

**The engine drops:** `stage::Plan` and `Engine::room`, `roomChosen`, `canAddPlayer`, `biggerRoom`, `suggestedRoom`, `canSetRoom`, `setRoom`, `sceneFit`, `roomRefusal`, the room half of `sceneRefusal`; `Member::station`, `seatEveryone`, `rememberSeats`, `setStation`, `canSetStation`, `standAtIfFree`, `playerAt`, `placeName`, `stationKind`, `notInRoom`, `ownedForStorage`; `setPicture` and the whole move-undo list (`moveUndo`, `canUndoMove`, `undoMove`, `undoMoveName`, `roomUndoBlocked`); `LIVEROOM_TEST_ROOM`. `Engine::addPlayer` and `addSavedMember` never refuse for a room.

**The engine keeps:** `Member::model` (it also means "acoustic"), `amp`, `toneKingColour`, the limit of eight mixes of their own (`mixIndex < 0` past the eighth player: their MIX and OUTPUT say "No mix of their own", the sidebar's words today).

**Band files.**
- Reading: `stageRoom`, `roomNotChosen`, a member's `station`, `ampHead`, `ampCab`, `ampBoard` are passed over, in the band, in every scene and in saved players. Any of the three room ids, an unknown one, or none: the same band comes up.
- Writing: none of them is written. A scene's stored copy keeps what it had until that scene is next updated; harmless.
- **Delete the `fromBeforePlaces` rule** in `applyBandXml` ("an amp for each second guitar or bass"): with `stageRoom` gone from new files it would undo "No amp" at every load again. `amp` is simply carried.
- **One copy first.** Before this build first writes a `session.xml` that carried `stageRoom` or a `station`, it copies it to `session.xml.before-stage-tabs` (the existing `stationBackupDue` path in `Engine::save`, with one trigger instead of two; no copy, no write, as today). If the owner goes back to a `devel` build, that build reads a file without `stageRoom` as "a band from before places": Big room, everyone seated afresh, its own backup made. Pictures only; no level, send, mix or plugin setting differs. The copy lets the exact old file be put back.

**Phone, `/state`: remove, not keep.** `room` (with `lastAdd` and `sceneRefused`), `members[].station`, `members[].notInRoom` go. The page reads `band.room` only through `roomFull()` and `addRefresh()`, both of which do nothing when it is absent, and the page is always the one this build serves, so nothing breaks; the dead functions (`roomWords`, `roomFull`, `addRefresh`'s toast) are removed from `remote.html` in the same commit so the page says nothing about rooms. `addMember` and `addSaved` keep their optional `tag` and ignore it.

**Docs in c2 (architect):** `docs/protocol.md` sections 2, 4, 5, 6, 7 and 9; `docs/architecture.md` 4.1 and 4.2 (removed), 3 (unchanged model, new screen names), 8, 9, 10; `docs/realtime-rules.md` 3.2 gets one line saying the code it reviewed is gone; `docs/redesign-status.md`. `Design/03-stage.md` and `Design/09-rooms.md` get a line at the top pointing to Design/10 (ux-designer). `docs/glossary.md` loses the room words (ux-designer).

### 4.3 What it does to the app

| | Before | After |
|---|---|---|
| The app on disk | 493 MB | about 48 MB |
| Memory for pictures (`Tests/stage_rooms.py` budgets) | 180 to 250 MB over the app without them | none |
| Background work | the art's own thread composing pictures; a parameter poll for Nolly and Darkglass | none |
| The checkout (`Assets/stage`) | 446 MB | 8 KB |

## 5. The order of work

Every step ends with a build that passes the tests named, so the night can stop after any of them. Per CLAUDE.md, a builder runs only the tests for what it changed, once, plus those it adds; the full round is qa-tester's at the end. One test copy at a time; never the real app.

### Step a: the new Stage beside the old one

1. `StageView.h`; `StagePanel` derives from it; `MainComponent::stage` is a `StageView`; `stageTabsOn()` (constant: `room`). `Tests/lr.py` passes `LIVEROOM_STAGE=room` by default. Build; `Tests/stage_tab.py` once (the old Stage is untouched).
2. `MixOutputs` lifted out of `MixerPanel`; `MixerPanel::setEmbedded`; `ChannelStrip::Skin`. Build; `Tests/mixer_tab.py` once (the Mixes tab is unchanged).
3. `PlayerScreen::setTabbed`; `GearSidebar` with a free width. Build; `Tests/stage_screen.py` once (the old screen is unchanged).
4. `StageTabs`, `TabRow`, `PlayerPage`, `InputSection`, `ChainList`, `OutputSection`, the `ui::pt` tokens, the test words. New tests:
   - `Tests/stage_tabs.py` (`lr.STAGE = 'tabs'`, the made-up band, no real plugins): the tab row for 0, 1, 4 and 10 players; MAIN MIX first and open at start; each section of a player reads and sets the engine (input chosen, plugin changed to Direct and back with its settings kept, a send moved, Hears through chosen, Mix level moved), each compared with `/state`; **a player with a voice, an electric and an acoustic** (the made-up band's Yash): the selector has three entries in the engine's order; selecting the acoustic changes nothing in `/state` and INPUT and PLUGINS show the acoustic's input and plugin while MIX and OUTPUT stay the player's; its input and plugin are changed while the electric stays live; Make live swaps the two and leaves the voice and every level alone; Put on standby leaves none live; an instrument, a microphone and an audio source are added and the pair's two inputs set; the first entry offers no removal of its own, an attached one is removed and the selection falls back to what is live; during a pretended take selecting still works and Make live, add and remove say why not; a phone's `live` moves the Live mark without moving the selection; a phone's change shows; adding a player from + ADD PLAYER lands on their INPUT; removing the shown player; each `needs::Fix` opens its section; nothing changes during a pretended take that must not; scenes, click and tempo work; from the Studio and back.
   - `Tests/stage_tabs_shots.py`: pictures of every section at 1440 x 900 and 1240 x 760, the empty band, ten players, a missing plugin, into `Design/build/stage-tabs/`, to be **looked at** beside `Design/mockups/img/player-tabs-*.png`. It also prints the height left for the plugin at both sizes.
   - With real plugins cached (`python3 Tests/lr.py scan-plugins`; else they skip): `Tests/plugin_screen.py` and `Tests/plugin_edges.py` with `lr.STAGE = 'tabs'`: the embed in its new place.
5. Last commit of the step: the constant becomes `tabs`.

Stop here and the app opens on the new Stage, the Mixes tab still beside it (the same engine values, shown twice), the old Stage one environment variable away.

### Step b: the Mixes tab leaves the new shell

1. With the new Stage: no Mixes tab button; View > Main mix, Cmd 2, opens the Stage on MAIN MIX; `showMixer (true, id)` becomes "that tab, MIX"; the amp page's one-output line and "No headphones chosen" open OUTPUT; "muted for everyone" opens that player's tab; Record take's place and the help line follow the Stage only. The top bar and footer of the mock-up are laid here: the window keeps owning what the Studio also uses (the Stage / Studio switch, Record take, the sign, the clock, Settings, the help line, the audio read-out) and the Stage says where they go, as `toolbarRightReserve` does today. The Output master stays reachable on the Studio tab.
2. Words (ux-designer, `docs/glossary.md`): every visible "Mixes tab", "on the Stage", "Stage marker", "gear" in `MixerPanel.cpp`, `MainComponent.cpp`, `AmpPage.cpp`, `PlayerNeeds.cpp`, `GearSidebar.cpp`, `PlayerScreen.cpp`, `Studio/*.cpp` and `remote.html`.
3. Tests rewritten to drive the embedded mixer (`lr.STAGE = 'tabs'`): `Tests/mixer_tab.py` (drop the tab's name, Cmd 2 "always on the Main mix" becomes the MAIN MIX tab, the toolbar's Output menu becomes OUTPUT, the strip width formula for the new widths), `Tests/mixer_shots.py`, `Tests/one_home.py` (each setting's one home in the new layout). Run once each, plus `Tests/mixer_pan.py` (its `mixertab` words are redirected), `Tests/studio_shell.py` (tabs and commands) and `Tests/amp_page.py` (its Hears through link).

Stop here and the new shell is whole; the old one still starts with `LIVEROOM_STAGE=room`.

### Step c1: the old Stage and the pictures go

Section 3.4 and 4.1. Order inside the step: delete the old shell's code and the switch; delete the art; delete `Looks`; switch the room's limit off; CMake; `cmake -S . -B build-drums`; build.

- **Delete (they only check pictures, the room, or the old screens):** `stage_equipment.py`, `stage_gear_pictures.py`, `stage_leads.py`, `stage_live_instruments.py`, `stage_picker.py`, `stage_places.py`, `stage_plain.py`, `stage_room_shots.py`, `stage_rooms.py`, `stage_solo_art.py`, `stage_still.py`, `stage_storage.py`, `stage_store.py`, `stage_picture_memory_model.mm`, `stage_shots.py`, `stage_fold.py`, `strip.py`, `amp_picker.py`, `amp_looks.py`, `phone_looks.py`, `room_choice.py`, `phone_room.py`.
- **Fold into `stage_tabs.py`, then delete:** `stage_tab.py`, `stage_edges.py`, `stage_gear.py`, `stage_screen.py` (what they hold that still exists: mute, live and standby, adding and removing, names, the right-click menu, warnings and the sign, the states of a plugin that is loading, failed, missing or in its own window, the phone adding and removing meanwhile). `sidebar.py` becomes a small `tabs.py` helper.
- **Rewrite:** `stage_journey.py` (the whole way with real plugins: tab to tab, section to section, the Studio and back).
- **Edit:** `amp_band.py` (`screen gear press Change...`, `screen gear back`), `studio_effects_panel.py`, `plugin_edges.py`; `lr.py` loses `STAGE`.
- **Run once:** `stage_tabs.py`, `stage_tabs_shots.py` (looked at), `mixer_tab.py`, `phone_page.py` (the page with no pictures; it fails on any page error), `live_rule.py`, and with real plugins `plugin_screen.py`, `stage_journey.py`.

Stop here and the app is light, with rooms still in the engine and files but with no effect.

### Step c2: rooms and places out of the engine and the protocol

Section 4.2. audio-engine builds; the architect reads the diff before it is committed (it is all message-thread code, but it is the band file's format).

- **New:** `Tests/old_band_opens.py`: `session.xml` fixtures written by today's build in the Big, Small and Solo rooms, with an unknown room id, with none, with stations, amp looks, a second guitar set to No amp, a scene saved with five players and a saved player. Each opens with every player, level, send, pan, mute, output, plugin and kept setting as in the file; the Solo band can add a second player; the first save makes `session.xml.before-stage-tabs` once and writes no room word; the file opens again the same.
- **Rewrite:** `no_amp_stays.py` (the value is carried through save, restart and a scene, in files with and without `stageRoom`). **Edit:** `plugin_kept.py` (drop the picture-and-undo part), `lr.py` (`room=` accepted and ignored, then removed from callers at leisure).
- **Run once:** `old_band_opens.py`, `no_amp_stays.py`, `plugin_kept.py`, `live_rule.py`, `phone_page.py`, `phone_pan.py`, `mixer_pan.py`, `stage_tabs.py`.
- Then qa-tester's full round for the milestone (CLAUDE.md), and the beginner-advocate's pass over the pictures.

## 6. What the engine does not back yet (not tonight; each needs a real-time review)

These are the only parts of the brief that are not user-interface work. They are listed so the screens are written ready for them, not to be built before a, b and c are done.

| Wanted | What it takes | Trade-off, said plainly |
|---|---|---|
| **A chain of plugins per instrument** (add, reorder, bypass, remove) | `Member` gets a list of effects after its plugin; `Engine::rewire` wires feed -> plugin -> effects -> volume; state saved with the band, scenes, saved players and kept settings; `PluginEditors` keyed by instrument and slot; phones' parameters per slot; plugin latency added up (`docs/realtime-rules.md` section 5); what a wet take records (after the whole chain). Graph changes stay on the message thread as a plugin change does today. plugin-host and audio-engine build, the architect reviews | More latency for every effect that reports any, and one more thing a beginner can get wrong. The built-in amp already has its own pedals inside it, so most players need no chain. Decide after the owner has used the tabs |
| **An input meter before the plugin** (Loudest, Aim here, Clip) | A peak per instrument written by `MemberFeed` on the audio thread into an atomic, read and reset on the message thread: the pattern of the existing meters (`docs/realtime-rules.md` section 3). audio-engine builds, the architect reviews | Small and safe, and the one that helps a beginner most (setting the interface's gain). First in line after tonight. **Built 2026-12-17** (`MemberFeed::readInputPeak`, and `GainProcessor::readInputPeak` for an input pair that goes past the feed; `Member::inputLevel`, `inputClipped`) |
| **Notes arriving, per instrument** | A last-note time per MIDI device, written on the MIDI input thread (not the audio thread) | Small |
| **Solo in the Main mix** | A solo set in the master's gains | Not asked for by the mock-up; leave out |
| **Two instruments of one player live together** | A standby flag per instrument in place of the player's one `activeId`: `updateStandby`, `chooseLive`, `setActive`, the band file and scenes (`activeId`), the phone's `live` and `/state`, which instruments a band take records (`Studio::wouldRecordInBandTake`), `needs`. No audio-thread code (standby is the volume stage's mute), but it is the rule the owner set on 2026-12-11 and `Tests/live_rule.py` holds | Today a player's standby plugins stay loaded and silent, so nothing is saved or lost in load; what changes is what a take records and what a scene means. The selector needs only its Make live call swapped for a switch per entry. Ask the owner before building |

## 7. Risks

**Real-time: none expected in a, b, c; confirmed.** The new Stage calls only existing message-thread setters (`setInput`, `setInputPair`, `setMidiInput`, `setModuleSound`, `choosePlugin`, `clearPlugin`, `loadPluginAgain`, `setActive`, `setMuted`, `setGainDb`, the send setters, `setMixOutput`, `setMainOutput`, `setMixLevelDb`, `setMixClick`, `setMasterDb`). c2 removes message-thread code only; the engine's own comment says nothing on the audio thread reads the room. Two `MixerPanel`s alive in steps a and b read the same smoothed meter values (`Member::level`, `sendLevel`, `mixLimiterDb`); neither read resets anything. What can still be felt is what can be felt today: a plugin's view being made stalls the message thread for 140 to 630 ms (Design/03 S, measured), never the audio thread. A tab change is that same path.

**The plugin's window.**
- *Height.* The mock-up's chrome is 52 + 64 + 84 + about 44 + 28 = about 272 px, against about 200 today. At 1440 x 900 about 600 px are left: a Neural DSP plugin is drawn smaller (it scales down to 512 x 391), Superior Drummer (1190 x 805, takes no size from us) is drawn at about 75 % or gets the existing "taller than this space" line. At 1240 x 760 about 460 px. `stage_tabs_shots.py` prints the numbers; the ux-designer and the beginner-advocate judge them. The cheap saving is merging `PlayerScreen`'s header line into the page row.
- *Nothing of ours over a live plugin.* The rule (Design/03 S5) holds: menus are windows of their own; a call-out (scenes, phones, MIDI monitor, the needs list) goes through `pluginMayShow()` and `cover` / `uncover` as today. No drag (tabs, chain) is drawn across the plugin.
- *Parents.* Section 2: never re-parent `PlayerScreen`.
- *Two Stages.* Only one is constructed, so only one Stage place exists beside the Studio's.

**Keys.** Proposed, for Design/10 to confirm:

| Key | New Stage | Today |
|---|---|---|
| Cmd 1, Cmd 2, Cmd 3 | Stage, Main mix (the Stage on MAIN MIX), Studio | Stage, Mixes, Studio |
| 0 to 9 | tab: 0 MAIN MIX, 1 to 9 the players in order | on Mixes: the mix |
| I, P, X, O | section (the mock-up's) | free on the Stage (I and X are Studio-only commands) |
| Left, Right, Up, Down, Return, Option arrows | in MIX: the mixer's, as today. Elsewhere: Left and Right the player before and after, Up and Down the selector's entry before and after (selection only), Return makes the selected standby instrument live | the same split between Mixes and Stage |
| M | mute for everyone, the selected instrument, on every page (the Main mix tab: the channel selected in its mixer). A channel is muted in one mix by a click on its M only (beginner-advocate, 2026-12-17: one key, one meaning) | split by tab |
| Escape | closes the plugin list or the adding; from the Studio, back | also "the whole room", which is gone |
| Delete, Cmd Return | remove (asks); the plugin's own window | the same |
| Space, R, K, Page Up, Page Down, Cmd S | the window's, unchanged; `MainComponent::takesFromPlugin` unchanged | |
| Cmd Z on the Stage | after c2 nothing to undo: the mixer's line "Undo works in the Studio" | undid a move or a picture |

The risk is M meaning two things on one tab; the beginner-advocate should rule on it. Digits and letters never reach us while a plugin's view or a text field has the keyboard (`MainComponent::keyPressed`'s first two checks), which `plugin_screen.py` holds.

**Phone protocol.** a and b: no change. c1: the `ampLook` command, `ampLooks`, the rig rows' `ampCan` to `ampIfShown` and `/art/look/` go. c2: `room`, `station`, `notInRoom` go. All were read-only pictures or their picker. No command that changes sound, a mix or a take is touched. `phone_page.py` at c1 and c2 is the check; `docs/protocol.md` is updated in the same commits.

**Windows.** Nothing here can be compiled on this Mac, so every Windows change is mechanical and made in the same commit as its Mac twin: `Source/win/StageArtWin.cpp` deleted with `StageArt.cpp`; the `LIVEROOM_STAGE_ART` variable removed from both branches of `CMakeLists.txt`; `win/PluginScreenWin.cpp`, `PlatformWin.cpp`, `StartCheck.c`, `NamBuiltAs.cpp` untouched. New files are plain JUCE C++ (no `.mm`, no Mac call), and visible text beyond ASCII is fine (`/utf-8`). The in-window menu bar on Windows loses "Change room..." and renames "Mixes" with the Mac. The Windows session builds after its next merge and runs `Tests/menu_bar_shots.py`; say so in the commit message of c1.

**Going back.** Until c1 the old Stage is `LIVEROOM_STAGE=room`. After c2 a band file written by this build still opens in a `devel` build (4.2), losing only seats and room. The band's installed app and its data are never touched by any of this; a deploy is the owner's yes, as always.

**Licences.** Deleting pictures must not delete a credit that `Assets/amp` still owes. `credits.json` is left whole tonight.

**Scope.** The look is the reason for the work, and it is the part a script cannot check. If time runs short, cut in this order: the top bar and footer restyle (keep today's shell strip), the knob forms of More me and Mix level (keep today's sliders in the new colours), then c2. Never cut: the engine-backing rule, the old-band test, looking at the pictures.

## 8. Who builds what

| Step | Builds | Reviews |
|---|---|---|
| a | ux-designer: `StageTabs`, `PlayerPage`, sections, tokens, skins, `MixerPanel::setEmbedded`. plugin-host: `PlayerScreen::setTabbed`, the embed in its new place, the plugin tests. qa-tester: `stage_tabs.py`, `stage_tabs_shots.py` | beginner-advocate on the pictures; architect on `StageView` and `MixOutputs` |
| b | ux-designer: the shell and the words. qa-tester: the mixer tests | beginner-advocate |
| c1 | ux-designer and plugin-host: deletions in their files. companion-sync: `Remote.cpp`. mobile-app: `remote.html`. qa-tester: the test list | architect: CMake and that nothing of the engine's sound changed |
| c2 | audio-engine: the engine. companion-sync: `/state`. mobile-app: the page. qa-tester: `old_band_opens.py` | architect reads the diff before commit; updates `architecture.md`, `protocol.md`, `realtime-rules.md` |

For the owner, not for an agent: `.claude/CLAUDE.md` still says the room is what sets Live Room apart and that the room picker is in scope, and names the Mixes tab; `docs/product-direction.md` likewise. Only the owner's session changes CLAUDE.md.

## 9. What was checked, and what was not

Checked by reading: `CLAUDE.md`; the headers of every file named here; `Engine::rewire`, `applyBandXml`, `load`, `save`'s backup path, `followPluginAmps`; `MixerPanel::resized`, `openOutputMenu`, `selectMix`, `keyPressed`; `PlayerScreen`'s constructor, `state`, `fill`, `resized`, `showSound`; `StagePanel`'s constructor, `keyPressed`, `goToFix`; `GearSidebar::tick`, `showRowMenu` and the rows of `layPlayer`; the engine's group functions (`attachmentsOf`, `micOf`, `instrumentsOf`, `activeInstrument`, `setActive`, `chooseLive`, `updateStandby`, `attach`, `removeMember`, `setInput`, `setInputPair`, `instrumentName`) and `StagePanel::liveOf`, `chooseInstrument`, `setState`, `showAttachMenu`; `Remote.cpp`'s room, look and `/art/look` parts and how `remote.html` reads them; `CMakeLists.txt`; `Tests/lr.py`; the opening lines of every Stage, Mixes, room and art test and which tests use which test words; the mock-up's script, its tokens and two of its pictures. Sizes are `du` on this worktree.

Not checked: nothing was built or run. `Design/10-player-tabs.md` did not exist yet. `docs/architecture.md`, `Design/03-stage.md` and `Design/04-mixer-and-phone.md` were read in part (headings and the sections named), not whole. `StageArt.cpp`, `StageRoom.cpp`, `AmpPage.cpp` and `Engine.cpp`'s room code were searched, not read line by line: the line counts for parts of files in 3.4 are estimates. Whether `Assets/amp`'s pictures owe any credit listed in `credits.json` was not looked into. The Windows build was not tried.
