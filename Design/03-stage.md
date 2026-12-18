# Stage tab: what still holds of the older design spec

> **The rendered rooms were dropped (owner, 2026-12-18: "Lose the rooms code and everything").** The Stage is the player tabs: read `Design/10-player-tabs.md`. This file held the older Stage's revisions P to V (the photoreal room, the live 3D room, the equipment room, Gear, the amp looks in the rooms, the room picker); the room parts were removed on 2026-12-18 and are in git history. What is left is what the code and the other specs still point at: the player's real plugin inside Live Room's window (revision S, without S8 the still room and S11 to S14), the Studio's effects (T10), one rule for which instrument is live (U5), Direct (U12), the built-in amp's look menu (V15), Credits (P10) and Reduce motion (P11). Where they mention the room, Gear or a marker, read the player's tab.

---

## Revision S (2026-12-10): a still room, and each player's real plugin

The owner tried the real plugin windows inside the Stage in a test copy and chose them over everything drawn: "is any of this really better then just opening a full screen version of the plugin itself?" So the room is a **still picture** and the home screen, and clicking a player slides in **their actual plugin**, under a Live Room header, with the band strip below. The live 3D room, its camera moves, the pedal close-up and our drawn pedals are stopped (S12).

**Approved by the owner on 2026-12-10,** including both points of S14: the Main mix level in the header and choosing a preset there. **Being built;** `docs/redesign-status.md` says what is in. Where S and R, Q or P differ, S wins. S11 says what still holds. Mockup: `Design/mockups/rig-screen.html`. It shows the plugins' own pictures only on a Mac that has `build-art/handoff/plugin-embed/`; they carry makers' names and are not in git. Without them a plain box stands in.

**Reviewed by the beginner-advocate on 2026-12-10;** their points are worked in, the largest in S3.1.

**Measured by plugin-host** (commit 216844a, `Tests/plugin_embed.py`, a test copy) and used below:

| Fact | Number |
|---|---|
| Neural DSP plugins keep their shape | 1024 x 782 (1.31 : 1), from 512 x 391 to 2048 x 1564 |
| Mantra keeps its shape | 1280 x 770 (1.66 : 1), from 640 x 385 to 2560 x 1540 |
| Superior Drummer 3 ignores the size it is asked for | Always 1190 x 805 in the trial. It has a Scale and Size of its own in its View menu, remembered per host; fitting it that way is **not tested yet**. Live Room can draw it smaller; a click still landed on the right tab at 82 % |
| Sliding the live plugin | Stalls for 140 to 240 ms. Sliding a picture of it: worst gap 24 ms |
| From the click to the plugin, picture slide, plugin made each time | 400 to 630 ms |
| The same with the plugin's view kept from last time, no slide | 150 to 280 ms. Four kept views: no measurable memory |
| Late audio blocks, six plugins, one shown or switching every 2 s | None in 10 minutes, **with the display locked** (nothing was being drawn) |

**Reported by plugin-host after that:** the plugins' own menus open as windows of their own over the Stage, and Escape closes the menu while the plugin stays. Typing in a plugin's field works, and Space and R then belong to the field.

**Not known, and not to be relied on:** the plugins' file windows; fitting Superior Drummer by its own Scale; the sound while the display is drawing (S13).

### S1. Two levels

| Level | Shows | How one gets there |
|---|---|---|
| **The live room** | The still room, a name tag on every player, the band strip | The app opens here |
| **A player's screen** | The header, their plugin (or S6's screen), the thin strip | Click their gear, tag or strip entry |

Q2's rule becomes: *a player is selected: their screen shows. Nobody is selected: the live room.* A player who is not in the room has a screen like anyone else. While Add player is open, or a player is dragged, the live room shows.

### S2. The player's screen

It covers the whole Stage below the toolbar, the full width of the window.

```
┌ toolbar: Add player · scenes · click, tempo · Song · Record take ──────────────── 32 ┐
├ header (S3) ───────────────────────────────────────────────────────────────────── 32 ┤
│ plain ground   │   the plugin, centred, as large as fits   │  Player settings (S4)   │
├ thin strip (S2) ──────────────────────────────────────────────────────────────── 40 ┤
└ help line ────────────────────────────────────────────────────────────────────────── ┘
```

**Height is what is scarce.** Every one of these plugins is limited by height, not width. What each way of winning height gives Superior Drummer:

| Window | Full strip (about 111), 36 header, as tried | **Thin strip 40, header 32 (recommended)** | No strip, header 32 |
|---|---|---|---|
| 1240 x 660 | 423 high, 53 % | **498, 62 %** | 538, 67 % |
| 1240 x 760 | 523, 65 % | **598, 74 %** | 638, 79 % |
| 1440 x 900 (the owner's) | 663, 82 % | **738, 92 %** | 778, 97 % |
| 1920 x 1080 | 843, 100 % | **918, 100 %** | 100 % |

- **Thin strip, recommended.** While a player's screen is open the strip is one 40 pt row: per player the identity stripe, name, warning dot, **M** (at least 9 pt from the name, so that a click on one does not hit the other) and the live instrument's meter. Short of room the meter narrows; the name is never cut. A click goes to that player. It keeps what a band needs (who is playing, who is muted, who has a problem, one click to the next player) and gives the plugin 88 pt. It is thin for **every** player's screen, so it never changes height between players.
- **Not hidden.** Another 5 % for Superior Drummer is not worth losing the way to the next player and everybody's meters.
- **Header not merged into the toolbar.** The toolbar is full at 1240, and scenes, Next and Record take are needed while a sound is being set.
- A four-pixel gain: the header is 32, the height of every toolbar, not the trial's 36.

**What each plugin gets** (window less 90 for the bars and help line, 32, 40):

| Window | Neural DSP | Mantra | Superior Drummer |
|---|---|---|---|
| 1240 x 660 | 652 x 498 | 828 x 498 | 736 x 498, 62 % |
| 1440 x 900 | 966 x 738 | 1227 x 738 | 1091 x 738, 92 % |
| 1920 x 1080 | 1202 x 918 | 1526 x 918 | 1190 x 805, 100 % |

**Superior Drummer is fitted by its own Scale first** (View menu), if the test shows that Live Room can use it: its words are then drawn sharp, not shrunk. The sizes above are the space it has either way. Where its Scale does not reach, Live Room draws it smaller, as in the trial and the mockup. The strip stays for the drummer too (settled 2026-12-10): without it there would be only 5 points more.

Superior Drummer is never drawn larger than its own size; from a window 967 high it is whole. When Live Room draws it smaller, the button reads **Open full size** at every width, and its help line says by how much (S10). At 62 % its small words are hard to read, and its own window is the cure.

**The bare sides** are plain `--lr-bg-1` ground, the plugin centred between them. Not the room behind, not a blur, no controls: the plugin's own ground is near black and anything livelier beside it competes with it. A click there does nothing (a near miss of a knob must not throw anyone out). When Player settings opens, it takes the right side first.

**Moving in.** A click: the header, the thin strip's selected entry and the help line change at once; the screen slides in from the right over 250 ms carrying the plugin's **last picture from this session**; when it has arrived and the plugin has drawn, the plugin takes the picture's place in one frame. The room does not move. The first time there is no picture: the plain ground with the plugin's name, and after one second "Opening Tone King Imperial MKII X...". Clicks before the plugin is there do nothing. The strip keeps its full height until the screen has arrived, and the screen slides over its upper part, so nothing jumps.
- **To another player:** no slide. The header changes at once and the body goes to their picture, then their plugin.
- **Back:** the plugin is swapped for its picture, the screen slides out, the keyboard goes to that player's name tag.
- **Reduce Motion:** a 200 ms fade, no slide.
- **Kept views.** A plugin's view is kept, hidden, once it has been opened, so the second visit is quick. plugin-host decides when one is let go.

### S3. The header

Left to right, one row, 32 pt, `--lr-bg-3`:

| Part | What it is | Backed by |
|---|---|---|
| **‹ Live room** | A default button with a chevron. Always first, always visible: with a plugin holding the keyboard, Escape cannot be counted on | Selection |
| **Name** | Stripe, name | |
| **Instruments** | One tab per instrument. The shown one is **underlined, not lit**, because showing an instrument does not switch it on. A green dot is live, a hollow one is standby with the word "standby", an orange one needs fixing. One instrument: its name and dot, no underline. **M stands inside the shown tab,** so it can only be that instrument's; a tab that is not shown has its M only while it is muted | Selection |
| **M** | Mute for everyone, in the instrument's own tab and **not** beside the Main mix. Checked in the engine: it silences the instrument in the Main mix **and in every headphone mix**; its own track is still recorded, because that is taken before the mute. Help: "**Mute for everyone.** Nobody hears Yash's electric, in the room or in any headphones. A take still records it." | `setMuted` |
| **Sound** (caption) | A menu: every plugin for this kind of instrument, No plugin. Grey while a take is recorded | Player settings' Plugin row, moved here |
| **Preset** (caption) | A menu of the plugin's presets (Superior Drummer: its kits), the one in use ticked, "edited" in grey when it was changed. Left out when the plugin has none we can read | The phones' preset list and command (`presets::load`, Superior Drummer's kit presets). The desktop only reads it today |
| **Own window** | Opens the plugin in its own window (S5). While Live Room draws it smaller it reads **Open full size** | `openEditor`, Cmd Return |
| *(space)* | | |
| Headphones icon, **Yash's mix** | Opens the Mixes tab on their mix. **An orange dot here when no headphones are chosen,** since that is where they are chosen | The marker's Mix link |
| **In the Main mix**: a short fader, dB | How loud this instrument is in the Main mix. Help: "The level in the Main mix. Headphones have their own mixes." | `setGainDb` |
| **Player settings** | Opens and closes the panel; lit whenever the panel is open. In a narrow window a person icon, never a second gear. An orange dot only for what is fixed in it (the input) | |

**What gives way, in this order:** Sound and Preset, down to 84 wide (names cut with "…", whole in the help line); the words of Player settings and, unless it reads Open full size, of Own window; with three instruments or more, the word "standby" on the tabs that are not shown. **Never: Live room, the name, M, the words "In the Main mix", the level.** Checked in the mockup: three instruments fit at 1240.

**One home per setting.** Plugin, Preset and Own window **leave** Player settings. The Main mix level is the exception: its home is the Mixes tab, and here it is a second control of the same value, because "turn me down a bit" is what people reach for right after changing a sound. **The owner allowed this one exception on 2026-12-10** (`Design/02-direction.md` section 2).

### S3.1. What needs fixing is always said

A take must not lose a player unnoticed, and with a plugin open a dot is not enough. So it is said in two places: in words in the **help line**, at its left end on a dark orange ground, and as a small **sign** where the finger goes, beside Record take:

> ● Priya's keys will not be recorded: no plugin chosen. <u>Choose a plugin</u>   <u>1 more</u>

- **The sign:** "● **1 left out**", orange, left of Song and Record take (Stage and Mixes). During a take it stands left of the clock in the top strip instead, on every tab. It counts the instruments a take **leaves out** (`wouldRecordInBandTake`) and those whose plugin failed or is missing. Only the first are "left out": as soon as one of the second is among them the sign reads "**2 to fix**" instead. A click opens the list "What needs fixing", the same one as **1 more**, each row with its link. Help: "**1 left out.** A take would not record everyone. You can record anyway." It is a reading with a list, never a question: Record take does not wait for it.
- **On the Studio tab** neither shows before a take: there is no Record take there, and its own Record (and R) records the armed tracks, so "left out" would not be true. During a band take both show there too.
- **Room for the sign, at 1240** (widths read from `layoutToolbar`, `MixerPanel::resized` and `MainComponent::resized`; drawn in the mockup, not built). Stage: the beat lights give way, as they already do first; nothing else. Mixes: the steps there are give way a little earlier. The top strip: the audio interface's reading is cut first, as today, never the clock or the sign.
- **The line costs no height.** The help line is already there. Over the bare sides it would not fit (Mantra at 1440 leaves 106 each); as a line of its own under the header it would take 24 from every plugin (Superior Drummer 62 to 59 % at 1240 x 660). It does not cover the help either: that goes on to its right. It comes back while there is something to say even if the person has hidden it, as a Studio message does today.
- **Which problems.** Everything of the player whose screen is open (no input, no headphones, no sound, a plugin that failed or is missing, a device not connected); and, on every screen, **any** player a take would leave out or record without their sound. Another player's missing headphones stay a dot and a line in the strip.
- **One at a time:** this player's first, then the others in strip order. **1 more** opens the list of them all.
- **A click goes to the fix:** Player settings at Input; the Sound menu; the Mixes tab with Hears through open.
- **Before a take:** "... **will not be recorded:** no input chosen. Choose an input". **During one:** "... **is not being recorded:** no input chosen. **Press Stop, then choose an input.**" without a link, as the choice is grey then. Live too late: "... it went live after the take began. The next take records it."
- **A failed or missing plugin is not "left out".** Before: "Yash's electric **will be silent in the take:** the plugin failed to load. Load it again". During: "Yash's electric **is silent in this take:** the plugin failed to load. Press Stop, then load it again." (Missing: "the plugin is not on this Mac", Choose another.) **"What they play is still kept" is said only of an instrument played over MIDI** (drums, keys). Tested in a band take with both plugins failed (4888a2c, `Tests/plugin_failed.py`): the drummer's notes were in the take. A guitarist, bassist or singer got a dry track of the right length, but what is in it could not be shown without the interface, so **for them the sentence is left out** until that is tested: "Yash's electric will be silent in the take: the plugin failed to load. Load it again".
- **It never stops anybody.** Record take works as always and asks nothing. Who is left out is the engine's rule (`wouldRecordInBandTake`), which can be asked before a take as well as during one.
- **In the live room** the reason also stands under the instrument's name in the strip, as built: "No input chosen". The sentence at the top of the room during a take goes: the help line says it.
- **Grey, not orange,** in the same place and beside an orange one: a shown instrument on standby, "Yash's acoustic is on standby: nobody hears it. Make live"; a kit set to its module's own sound while Superior Drummer is shown, "You hear the drum module, not Superior Drummer."
- **Orange, not red,** for a failed plugin: red is for recording and clipping.

### S4. Player settings

**It may be open beside a plugin, and it almost never costs anything:** at the three sizes in S2 the Neural DSP plugins and Superior Drummer fit beside the 300 pt panel at full height. Only Mantra gets smaller, and only at 1440 x 900 (1140 x 686 instead of 1227 x 738).

- **Closed at first,** since the header has what one changes often. Its state is kept while the app runs.
- **Opens by itself** when the line in S3.1 is clicked ("No input chosen" opens it at Input), and for a player without a plugin (S6).
- **Holds:** the player's name; Stands at; the instruments with live / standby and Add instrument or microphone; the instrument's name; Input (and MIDI monitor...); Kit setup (Drum pads..., Hi-hat pedal...); Amp shown; Save player; Remove....
- **Gone from it:** Plugin, Preset, Window (S3).
- It is a panel of the player's screen, under the header; closing it no longer leaves the player.
- **Stands at** is a menu of the places with who stands there. The room no longer comes into view behind it: that would take the plugin away and bring it back for one choice. After a choice the help line says "Yash now stands at Back right. · Edit > Undo move".

### S5. The plugin is above everything we draw

A plugin's window is a native view: whatever Live Room paints is **under** it. In the trial the Add player sheet opened behind the plugin. The rule:

> **Nothing of ours is ever drawn over a live plugin. Before anything must, the plugin is hidden and its picture stands in its place, in the same frame; when that thing closes, the plugin comes back.**

| Thing | What happens |
|---|---|
| Menus from the header, toolbar, strip | Windows of their own, above the plugin. Nothing to do |
| Small panels that point at their button (scenes, phones, MIDI monitor, limiter) | Open in windows of their own while a plugin shows (patch 0002's `callOut`) |
| A question (Remove..., Forget, unsaved) and any sheet that covers the Stage | The picture, dimmed with the rest. The plugin returns on the answer |
| **Add player** | The screen slides away first: the sheet belongs to the live room. **Add ends on the new player's screen**, where S3.1 says what they still need |
| Tooltips and notices | This design has none over the plugin: the help line has both. (plugin-host's rule: a tip that is needed is a desktop window) |
| Dragging | Nothing is dragged across a player's screen |
| The plugin makes itself another size | It is fitted to the space again and centred |

**One view per plugin: here, or in its own window, never both.**
- **Own window** hides it here and opens it there. Here: "**Superior Drummer 3 is open in its own window.** It is still playing. Close that window to have it here again." [**Bring it to the front**] [**Show it here**]. Closing that window brings it back here.
- **Selecting a player whose plugin is already in its own window leaves it there** and shows the same message. *This differs from the trial, which took it away:* somebody put it there, perhaps on a second screen.
- A phone that opens or closes the plugin's window does exactly the same.

**Neural DSP's shared size.** These plugins write the size of their window into a file that every program shares. As in the trial, the plugin is given its own size back before its view is closed, so Live Room never changes how it opens elsewhere.

### S6. A player without a plugin

Their screen must be worth opening, with only what the engine knows. The body has their instrument's picture at the left and, at the right, **what the plugin would have been: an answer to "is this one ready to play?"** Player settings is open beside it.

| Who | Headline | Below it |
|---|---|---|
| Any live instrument; a singer | **Zoe plays without a plugin.** (Ben **sings**) | "The sound goes to the headphones and the recording as it comes in. A plugin can add to it." [**Choose a plugin...**] |
| Keys or drums with no plugin and no input | **Priya's keys make no sound yet.** | "Choose a keyboard plugin to play through." [**Choose a plugin...**] |
| **An instrument on standby,** with no plugin | **Yash's acoustic is on standby.** | "Nobody hears it, and a take does not record it. Make it live to play it instead of the electric." [**Make live**] [**Choose a plugin...**] Of the lines below only Input and Headphones |

*Corrected:* without a plugin Live Room treats keys and drums as an input, not as MIDI (`Studio::missing`). With no input either, they are **left out of a take altogether**; the earlier "only its notes" was wrong. And a kit on its module's own sound still has Superior Drummer chosen (`hearsModule`), so its screen is Superior Drummer, with S3.1's grey line.

Then four lines, each a reading with a green or orange dot and a link to the one place that changes it: a chevron at the right end, and the whole line lights under the pointer. No setting is made here.

| Line | Right | Not right, and where a click goes |
|---|---|---|
| **Input** | Set to Input 4 (we know what is chosen, not what is plugged in). **Keys or drums with no plugin and no input: grey, "Only needed if the keyboard has its own sounds"** (the drum module), and Player settings' Input is not orange either: one order at a time, and it is the plugin | No input chosen → Player settings, Input |
| **Sound coming in** | a meter (the channel's level before the Main mix) | "Nothing yet. Play something." Grey: silence is not a fault. Muted, it says "Muted for everyone", because this level is taken after the mute. **With nothing that could sound: "No sound until you choose a plugin"** |
| **Headphones** | Hears through Outputs 5 + 6 | No headphones chosen → the Mixes tab, Hears through |
| **Record take** | Will be recorded (during one: Being recorded) | Will not be recorded → what fixes it |

Below: [**Open Zoe's mix**]. Under the meter, when its red light has come on: "Too loud at the input. Turn that input's knob on the audio interface down a little." No tuner and no input gain: the engine has neither.

**Drummers on another drum plugin, keys on a keyboard plugin:** their plugin, as everybody. Drum pads... and Hi-hat pedal... show only with Superior Drummer, as built.
**A plugin with no window of its own:** "This plugin has no window." [**Show its controls as a list**] (its own window, as today).
**A microphone beside a guitar** is another tab with this same screen. It is always live, so it never shows Make live.

### S7. Every state

| State | In the body | Header and the rest |
|---|---|---|
| **Loading** | A turning ring (still with Reduce Motion), "**Tone King Imperial MKII X is loading.** Yash's electric is silent until it is ready. The rest of the band can play." | Plugin reads its name; Preset grey |
| **Could not be loaded** | "**Yash's electric is silent.** Tone King Imperial MKII X could not be loaded." [**Load it again**] [**Choose another...**] "If it fails again, choose another. Your settings are kept until you do." The plugin's own reason is in the help line of Load it again | Orange dot on the tab, the strip and the name tag; S3.1 |
| **Missing** (not on this Mac) | "**Yash's electric is silent.** Archetype Nolly X is not installed on this Mac." [**Choose another...**] "Install it and open Live Room again, and it comes back with its settings." | The same |
| **... while a take is recorded** | The same first sentence, then "Press Stop, then load it again." No buttons | |
| **None chosen** | S6 | Plugin reads **No plugin** |
| **In its own window** | S5 | Own window lit |
| **Changed from a phone or a scene** | Loading, then the new plugin. The player's screen stays | Help line, 6 s: "Yash's plugin was changed to Archetype Nolly X." |
| **A setting or preset changed on a phone** | The plugin shows it itself | Preset follows |
| **Another instrument goes live** | Nothing moves: the instrument shown stays | The green dot moves; S3.1's grey line comes if it was this one |
| **The instrument shown is removed** | Their live instrument's plugin | |
| **The player is removed,** or a scene leaves them out | The screen slides away | Help line: "Yash is not in this scene." |
| **Recording** | The plugin, usable | Plugin, a drum kit's Preset, Make live and Remove... grey; an amp's or effect's Preset is not. Recording itself is in the top strip and on Stop |
| **Not being recorded** | S3.1, for any player | |

**Load it again** needs nothing new in the engine, by reading: a failed plugin's settings are kept (`pendingState`), and `assignPlugin` takes them, with `restoring` so that "No input" stays. Not tried. **Missing** must be told apart from failed: JUCE can say whether the plugin still exists (`doesPluginStillExist`); the engine has to pass it on. Until it does, a missing plugin reads as failed.

Verbs follow the instrument: Yash's electric **is**, Priya's keys **are**, Mason's drums **are**, Ana's vocals **are**.

### S9. Keys

A plugin that has been clicked holds the keyboard. Measured: keys the Neural DSP plugins do not use come back to us; Superior Drummer keeps letters and Escape. So **nothing depends on a key while a plugin shows**: every action has a button in the header or toolbar.

| Key | Live room | A player's screen |
|---|---|---|
| Left / Right | Moves the focus from tag to tag, in strip order. Return opens | The player before or after, **only while Live Room has the keyboard** |
| Tab | Through every place, free ones included | Header, plugin (one stop), Player settings, strip |
| Return, Space on a tag | Opens their screen | |
| Escape | A menu or drag first | A menu first, then the live room. Works from a Neural DSP plugin, **not from Superior Drummer** |
| Space (no tag focused) | Play / Stop | Play / Stop: measured, from inside both kinds of plugin |
| Cmd Return | | Own window, and back |

- **Handed on from a plugin:** Escape, and the shell's single keys (R, K, Page Up, Page Down). **Never handed on: Delete, Return, M, arrows.** Otherwise a Backspace that a plugin had no use for would offer to remove the player.
- **Typing in a plugin's field** stays there, Space and R included (plugin-host). With no field in use, Space reaches Live Room. Delete, Return, M and arrows are still never handed on.
- **Superior Drummer keeps letters and Escape** when it was clicked last. That is why **Live room** is a button that is always in sight.

### S10. VoiceOver and the words

- The room: one button per place (Q10's live-room words; "Press: open their screen").
- Opening: "Yash, Electric. Tone King Imperial MKII X." Back: "The live room."
- The header is a toolbar named "Yash". Tabs: "Electric, live, 1 of 3". The plugin is one element, named after it; what is inside is the plugin's own affair.
- Swapping plugin and picture is not announced.

| Under the pointer | Help line |
|---|---|
| Gear, live room | ***Yash's electric,*** through Tone King Imperial MKII X. · Click: open it · Drag: move Yash to another place |
| Tag, live room | ***Yash.*** Stands at Front left. *Warning, if any.* · Click: their gear · Double-click: their sound · Drag: move |
| Live room | **Live room.** Back to the whole band. · Click |
| An instrument's tab | ***Acoustic,*** on standby. · Click: show it here (it does not go live) |
| Make live | **Make live.** The acoustic sounds instead of the electric. · Click |
| Sound | **Sound.** The plugin that makes Yash's sound: Tone King Imperial MKII X. · Click: choose another |
| Preset | **Preset.** Edge of breakup, edited. · Click: choose another |
| Open full size | **Open full size.** Superior Drummer 3 is drawn at 62 % here. · Click: open it in a window of its own |
| Yash's mix | **Yash's mix.** What Yash hears in their headphones. · Click: open it on the Mixes tab |
| Level | **In the Main mix.** How loud Yash's electric is in the Main mix. Headphones have their own mixes. · Drag |
| M | **Mute for everyone.** Nobody hears Yash's electric, in the room or in any headphones. A take still records it. · Click |
| A thin strip entry | ***John.*** *Warning, if any.* · Click: go to John |
| The plugin, the bare sides | Click Live room, top left, to go back to the band |
| The same, Superior Drummer | Superior Drummer's own record button does not record the band. To record the band: Record take, top right |

Words no longer used: Pedals (the tag), Show pedals, Yash's place (as a view), Heading, Close-up, the pedal controls' names of R12 on the desktop. The phone keeps its own.

---

## Kept from revisions T, U, V and P

### T10. Second: the Studio's effects

Today each effect opens its own window (`EffectWindow`). Instead it opens in a panel at the **bottom of the Studio, below the tracks,** so that the track being worked on stays in sight.

- **The track scrolls into view above the panel** and stays selected. The timeline never gets smaller than the ruler and that track.
- The panel: a 32 header (the track, **Bigger**, **Own window**, **Close**), and the track's effects in the order the sound passes. **One is open and shows its plugin;** the others are folded to a 30 column with their light and name. Click one to open it instead. **How one gets there:** a click on an effect's name, in the track's effects menu or its mixer strip, opens the panel with that effect. Add effect opens the new one there. This is `06-studio-lower.md` 4's chain with the real plugin in the device's body, in place of our own list of its settings.
- It starts as high as the plugin needs, up to 56 % of the window. Drag its top edge, or **Bigger**, for the most there is. A plugin that resizes is fitted. One that does not and is still too high is scrolled inside the panel: **to be tried by plugin-host.**
- Another track selected: its open effect shows, or its first. A track without effects: "No effects on Lead vocals." [**Add effect**]
- A MIDI track's plugin is its player's. It opens here as any other; Superior Drummer (always 1190 x 805) is too high, so there the panel says "Superior Drummer 3 needs more room." [**Open it on the Stage**], and the Stage's header then has **‹ Studio**.
- The plugin shows in one place only: S5's rule, for effects too.
- **As built (2026-12-11, `Source/Studio/EffectsPanel`):** the Studio has no selected track, so the panel follows the track whose header or clip was clicked last, and that header is marked. The open effect's light, name and menu stand in the header, beside the track's name. **Effects** beside **Mixer** at the foot, and **D**, open and close it; it, the mixer and the piano roll share one place. A track with only a message to show keeps the panel's height. Any MIDI track sends you to the Stage for now, not only Superior Drummer's. A plugin larger than its place that cannot be made smaller gets a bar beside it, never over it.

### U5 and U12 (revision U, 2026-12-11)

**U5. One rule for which instrument is live.** `Engine::chooseLive` holds the rule, written once. Gear's rows, the room's pieces, the live room's card rows and the phone's `live` command all call it.
- Choosing an instrument makes it the player's live one, and the player's others go to standby.
- A microphone is always live: choosing it changes nothing.
- During a take the choice is refused with "Not while recording: press Stop first."
- Standby only mutes, so nobody's mix levels change.

**U12. Direct.** An instrument with an input and no plugin has a name for its sound: **Direct**. It shows where the plugin's name would be: on the Sound card, the player card and the sidebar. Help: "Direct: the instrument as it comes in, with no amp or effects." In the plugin list the "no plugin" row is called Direct, except for drums and keys, which need a plugin to make a sound.

### V15. The Amp page: its heading

The Amp page's own look (Neural Amp Modeler: the look a *sound* has for the whole band) keeps working as it does. **Its submenu in the sound list is "How this sound looks (picture only)"**, so it is never read as a player's own choice. (Gear's amp picture and the grey line about it went with the rooms on 2026-12-18.)

### P10. Credits

CC-BY assets must be credited where a user can find them; any notice a licence asks for is shown.

- **Where:** the app menu, **Live Room > Credits...**, between About Live Room and Settings... . No key.
- **The window:** a separate window, 520 x 560 pt, resizable taller, titled "Credits". Not modal; Escape or Cmd W closes it. Scrolls when long; Cmd C copies all of it as text.
- **Contents since 2026-12-18** (the rooms and their CC BY models went): from `Assets/credits.json`, one sentence ("Live Room's pictures of amps and pedals use this free typeface. Thank you to the people who made it."), the section **Pictures** with Roboto Medium (Apache License 2.0), the line "Everything else in the pictures was made for Live Room."; then the software notices from `Assets/software_credits.json` (Design/07-built-in-amp.md A10). Each row: what it is, the work's title and author, the licence as a link, "Changed: ..." when changed, and a "Source" link.

### P11. Reduce motion

With the Mac's Reduce motion on, nothing on the Stage crossfades or eases.
