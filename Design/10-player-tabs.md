# 10. The Stage as player tabs

Status: design, 2026-12-17, branch `stage-tabs`. Replaces the Stage of `03-stage.md` (revisions P to U: the room picture, the equipment room, Gear) and the Mixes tab of `04-mixer-and-phone.md` Part 1. `02-direction.md` still binds (one home per setting, glossary words, nothing drawn the engine cannot back) except where section 3 below sets new visual tokens for the Stage.

Mock-up: `Design/mockups/player-tabs.html` (interactive: click the tabs, the instrument chips and the pages; keys 0 to 9 and I, P, X, O; the review bar sets the window size and the states). Tokens: `Design/mockups/tokens-tabs.css`. Screenshots at 1440 x 900 in `Design/mockups/img/player-tabs-*.png` (section 12).

## Revision A (2026-12-17): the beginner-advocate's review, built in step a

Built into step a of `docs/stage-tabs-plan.md`; where the sections below disagree, this wins.

| # | Change | Why |
|---|---|---|
| A1 | The page-row switch reads **Mute for everyone** (the instrument's name stays as the caption over it). A strip's **M** in a player's mix stays M, "Muted in this mix". Key **M** means one thing on every page: mute for everyone, the selected instrument. A channel is muted in one mix by a click on its M only | One letter, one meaning: "Mute" beside a mix's own M read as the same thing |
| A2 | **▶ Play / ■ Stop** left of Record take (Space backs it). After Stop the help line says "Take 4 kept." and the link **▶ Play it back** (plays the song from its start) | Record, then hear it back, without finding the Studio |
| A3 | The scene bar: a small **SCENE** caption over the field, as SONG over the song; ‹ › joined to the field; **Update scene** and **Save as new scene** (narrow windows: **Update**, **Save as new**; the setlist menu always has both) | "Update" and "Save as" alone did not say what they act on |
| A4 | Selecting a chip never makes it live. A selected chip on standby shows one bar under the page row, on every page: "Acoustic is on standby: Mike is heard on Electric." with **Make live** | Looking at an instrument must not change what the band hears |
| A5 | Footer: **2 phones connected** (short form **Phones: 2**); **No phones connected** when none (final pass: a bare "No phones" beside headphone warnings read as headphones) | "Phones 2" read as a setting |
| A6 | **1 not recorded** (was "1 left out" until the final pass) stays beside the clock during a take | It matters most then |
| A7 | **Ear protection: always on** (final pass; first "Safety limiter"), not LIM | A beginner does not know LIM |
| A8 | Main mix tab: second line **Speakers**; page line "What the room hears. Takes start at these levels." | "What a band take is mixed from" was wrong: takes record each player's tracks |
| A9 | Add player: "...with the + beside their name"; the dashed + chip's help "Add an instrument or microphone for *Name*" | Says where the + is |
| A10 | A **Pan** caption at the left of the first strip | Names the row once |
| A11 | Final pass (beginner-advocate, 2026-12-17): a tab's warning is never cut. Hearing nothing comes first; the tab reads **No headphones chosen** where it fits and that is the cause, else **Hears nothing**, with the whole sentence in its hover help. Other warnings fall back the same way ("No plugin", "Plugin failed") | "OUTPUTS 3-4 NOT C..."; Ana showed "No plugin chosen" with her headphones Off |
| A12 | Final pass: the Main mix's level is **Speaker volume** on the Stage (the Studio's strip keeps Output master); the speakers' single outputs read "left and right together"; "Click is off for everyone (K)"; This instrument's live line "It stays ready but silent."; a first instrument's Remove reads **Remove Mike from the band...**; the Input page hides "Play something" while it says why nothing can come in; the help line ends on a whole sentence or word | Plain words; a contradiction on the drums page; "Gain is set on t..." |
| A11 | **Copy mix from...** is a menu button with those words | A bare menu read as a setting |

## 1. What the owner asked, and what was decided

The owner (2026-12-16): the room and gear renders are not needed; a light app with no pictures outside the plugin windows. The plain card version "just doesn't look enticing"; keep it in the style of the amp-plugin interfaces the band uses. "Just like this" for one tab per player, like the mixer's tabs. A player's chain row becomes four sections: input, plugin (edit, and add plugins to the chain), the player's own mix, output. "Players mix should move to their tab", and the main mix is ours to decide. Kill the warehouse rendering.

The owner's correction (2026-12-17): a player can have several instruments, with different plugins, from different inputs. Decided with the coordinator: **Input and Plugins belong to an instrument; Mix and Output belong to the player.**

Decisions, with the reason for each:

| # | Decision | Why |
|---|---|---|
| D1 | Two top-level tabs, **Stage** and **Studio**. The Mixes tab goes | Every mix now lives on a tab of the Stage: the Main mix on its own tab, each player's mix on that player's tab. A third tab would be a second home |
| D2 | The Stage's tab row: **Main mix** first (neutral, white), then one tab per player, then **+ Add player** | The Main mix is the band's, not a player's, so it is never coloured like one; first because it is what the room hears (where a beginner looks first) and key 0 has always meant it |
| D3 | A player's tab has a **page row**: the player's name with one **chip per instrument** at the left; in the middle the selected instrument's **Input › Plugins**, a divider, then the player's **Mix › Output**; at the right the selected instrument's **Mute** and **In the Main mix** level | The engine stores every instrument as its own `Member` (input, plugin, mute, Main mix level are each instrument's); the headphone mix and its output are the player's (`mixIndex`, `mixOutput`, `mixLevelDb`, `sends` on the owner). The two groups are captioned with whose they are ("Electric guitar", "Mike's headphones") so the split is read, not guessed |
| D4 | Choosing another chip switches Input and Plugins (and the right-hand Mute for everyone and level) to that instrument; the page shown stays. Choosing a chip never makes it live (revision A, A4) | Changing instrument is a different question from changing section: someone comparing the electric's plugin with the acoustic's wants to stay on Plugins |
| D5 | The **Main mix** tab has two pages, **Mix › Output**. Mix: every channel's level and pan in the Main mix. Output: where it plays, the Output master and its limiter light | This is the Mixes tab's Main mix moved here, plus the shell's Output master, which is the Main mix's last level (one engine value: `setMasterDb`) |
| D6 | No room, gear, instrument or amp pictures anywhere on the Stage. The plugin's own window is the only artwork | The owner's direction. What makes it look good is drawn: section 3 |
| D7 | The look follows the flat-charcoal, white-line style of current amp-plugin interfaces (section 3), not the warm amber of the first rough mock-ups | The owner's last word was "keep the style much closer" to those plugins. Their current chrome is neutral charcoal, white line icons and thin white arcs; colour comes from the product art. Ours comes from the players' plugins and the identity colours, so the chrome stays out of their way |
| D8 | The centred "preset bar" in the top bar is the **scene** bar (‹ › previous and next scene, the scene menu, Update, Save as), not the song | A scene is the band's preset: a saved setup recalled by name, stepped with arrows, updated and saved as, exactly what a plugin's preset bar does. The engine already does all of it (`stepScene`, `recallScene`, `updateScene`, `addScene`). The **Song** stays where Record take is, as the glossary has it ("Record take records into this song"); putting the song in the preset bar would make a beginner think arrows change songs mid-rehearsal |
| D9 | The tempo, click, beat lights, phones, audio status and settings go to a **footer** bar | The plugins put tuner, MIDI, tap and metronome in a black footer. It frees the top bar for scene, song and Record take, and the footer carries the hover-help line, which already lives at the bottom |
| D10 | Rooms (Big, Small, Solo), places, name tags, the picker at first start and Change room are not shown. Every band is treated as the Big room | A room was only a picture plus how many players it holds. With no picture, a limit of four in "the Small room" would refuse a fifth player for no reason anyone could see. The engine keeps its room data; the Stage calls `setRoom (stage::bigRoom().roomId)` (the existing move, which never changes the sound) when a band in another room is opened, so `canAddPlayer` never refuses. The architect's plan (`docs/stage-tabs-plan.md`, step c2) then takes rooms and places out of the engine and the phone protocol altogether; this is the stop-gap until then |
| D11 | Tonight's build has **one plugin per instrument**. The chain list shows it, with the plugin's own pages (Pedals, Amp, Cab) where Live Room knows them. Adding, ordering and switching off several plugins is **Phase 2** (section 10), shown in the mock-up only behind its review switch | `Member` holds one `std::optional<PluginDescription> plugin` and one `pluginNode`. A chain needs graph, state, scene, phone and Studio work (section 10). Drawing it tonight would break the rule "do not draw a control the engine cannot back" |

## 2. Layout

### 2.1 The window, top to bottom (heights from `tokens-tabs.css`)

| Bar | Height | Holds |
|---|---|---|
| **Top bar** | 52 | Wordmark; **Stage / Studio** switch (a pill); the **scene bar** centred (a small SCENE caption over the field, ‹ › joined to it, the scene's number and name with the setlist icon, **Update scene**, **Save as new scene**); at the right **1 left out** (when it applies, also during a take, beside the clock), the clock (while recording), **▶ Play / ■ Stop**, **Song** menu, **Record take** (revision A) |
| **Tab row** | 64 (tabs 52, the selected one 56 and joined to the page below) | **Main mix** · one tab per player · **+ Add player** |
| **Page row** | 96 | Left: the tab's name (20 pt, uppercase); under it the instrument chips (player tabs). Centre: the pages. Right: the selected instrument's Mute for everyone and In the Main mix (player tabs) or Output master (Main mix tab); the player menu ⋮ |
| **Content** | the rest | The page (section 4 and 5), in panels with an 8 px corner, 16 px from the window's sides |
| **Footer** | 28 | **Click ▶** · **Tap 120.0 BPM** · **4/4** and beat lights · **2 phones connected** · the hover-help line · audio status (light, interface, rate, latency) · **Settings** |

Fixed chrome is 52 + 64 + 96 + 28 = 240 px. On the Plugins page at 1440 x 900 that leaves the plugin 622 px of height, enough to draw a 1280 x 978 plugin at 64 %; **Open full size** (`openEditor`, Cmd Return) opens it in its own window.

### 2.2 At each window size

| | 1240 x 760 (smallest usual) | 1440 x 900 (design size) | 1920 x 1080 |
|---|---|---|---|
| Top bar | Scene field 170 wide; the Song caption hides (the menu stays); "1 left out" reads "● 1" with the words in its help | All shown | All shown; spare width goes either side of the scene bar |
| Tabs | Compact (icon and name, no second line or meter) as soon as four players do not fit whole; then ‹ › scroll arrows | Full tabs up to about six players, then compact; scroll from ten | Full tabs up to about eight |
| Page row | Instrument chips show icon, meter and warning only, the name in the help; page sub-lines drop to their short forms ("No headphones") | All shown | All shown |
| Plugins page | Chain column 270; plugin drawn at about 52 % | about 64-66 % | about 90 % |
| Mix pages | Strips narrow to 64 px, then scroll sideways | 96-160 px strips | 160 px strips; spare width stays on the right |

Never cut short: a player's or instrument's name in the page row, Record take, the clock, a warning's words in the page where it is fixed. Cut with an ellipsis only in a tab's second line and a page sub-line, where the whole text is in the help and in the page.

## 3. The look

### 3.1 What makes the reference look (from the current interfaces of the amp plugins the band uses, studied 2026-12-16)

- **Chrome:** one flat charcoal (about #1c1c1c) for the whole window; no gradients, no bevels, no texture. A near-black footer (#0d0d0d). Panels are a step lighter with a small corner.
- **Top bar:** a rounded grey pill at the left (undo, history, redo); at the top centre a row of six **white line icons**, one per page of the plugin (pre-effects, amp, cab, pitch, EQ, post-effects), the selected one marked only by a **small white dot under it**. No words on the page icons.
- **Utility row** under it: groups of knobs with **uppercase bold labels above** (INPUT, GATE, TRANSPOSE, DOUBLER, OUTPUT), the value **below in white with the unit small and grey** ("0.0 dB"); thin **vertical white meters** at the far left (input) and far right (output); **thin vertical lines** between groups.
- **Preset bar** in the middle of that row: a dark grey rounded field with the preset's name and a chevron, a square folder button beside it, ← → arrows and **uppercase text buttons** (EDIT, DELETE, SAVE, SAVE AS) above it, a ⋮ menu.
- **Knobs:** a dark disc with a thin **grey 270-degree track** and a **white value arc**, a white pointer line; no skirt, no shadow. Toggles are white outline pills.
- **Lists and choices:** dark drop-downs; the chosen item in green with a green tick. Outlined uppercase buttons (PHASE). Power-symbol buttons to switch a block off.
- **Type:** one neo-grotesque sans; labels uppercase semi-bold with little letter-spacing; values semi-bold.
- **Colour:** almost none in the chrome. Colour comes from the product artwork; the chrome is white on charcoal.

### 3.2 How Live Room takes it

| Reference trait | Ours |
|---|---|
| Flat charcoal window, near-black footer | `--pt-bg-2` body, `--pt-bg-0` footer, `--pt-bg-3` panels with an 8 px corner |
| White line icons, selected by a dot | The four pages and the Main mix's two: 28 px white line icons at 1.75 px stroke, the selected one white with a 5 px dot under it, the others `--pt-text-3`. **Unlike the reference we add the page's name and one line of what it holds under each icon** ("PLUGINS / Neural Amp Modeler"): plain language first, and a beginner cannot learn six unlabelled icons |
| Uppercase labels above, value and small unit below | Every knob and field: `.lbl` above (12 pt, 600, +0.04 em), the value 600 in white, the unit 11 pt grey |
| Thin white meters | Every meter is white (`--pt-meter`), with the top 6 dB below full scale in amber (`--pt-meter-hot`) and the top in red (`--pt-meter-clip`); the latching clip light is red. White because the reference's meters are, and because green-yellow-red bars across a whole mixer were the loudest thing on the old screens; amber and red now mean only "near the top" and "too loud" |
| Knob: grey track, white arc, pointer | `knob()` in the mock-up: `--pt-knob-face`, `--pt-knob-track` 3 px, `--pt-knob-value` 3 px arc from the knob's zero (centre for More me and pan-like values), 2.5 px pointer |
| Faders | Not in the reference's top chrome, but its graphic EQ has them: a dark slot and a **lit white cap**. Ours: an 8 px `--pt-fader-slot`, a 30 x 14 white cap with a soft glow (`--pt-fader-cap`) |
| Preset bar with ← →, a dark field, uppercase text buttons | The **scene bar** (D8) and, on the Plugins page, the plugin's **preset bar** (← →, the preset field with "edited", Save and Save as for the built-in amp's band presets) |
| Footer: TUNER · MIDI · TAP 120.0 BPM · METRONOME · SETTINGS | Our footer: CLICK ▶ · TAP 120.0 BPM · 4/4 ●○○○ · PHONES 2 · help · audio · SETTINGS (no tuner: the engine has none) |
| Green tick on the chosen item | Hears through and Output lists: the chosen row lit with a white radio and a green tick |
| White outline toggles | Hears the click, Mute (blue when on: mute keeps its meaning colour), Kit module's own sound |
| No colour in the chrome | Colour only where it means something: the player's **identity colour** as a 2 px line (selected tab, mix group heads, strip plates, the instrument caption's dot) and on the instrument icons; **red** record and clip; **blue** mute; **amber** something to fix and the limiter; **green** live and "sound is coming in" |

Not copied: logos, product names, artwork, the exact icons or layouts of any plugin. The icons are drawn for Live Room (jack, three modules, three faders, headphones, speaker). No maker's name appears anywhere in the design.

### 3.3 Tokens

`Design/mockups/tokens-tabs.css` is the source. For the code, add a `pt` namespace beside `ui` in `MainComponent.h` (or a new `Source/StageLook.h`) with the same names and values:

| Token | Value | Use |
|---|---|---|
| `bg0` .. `bg5` | #0d0d0d, #141414, #1b1b1b, #222222, #2b2b2b, #353535 | footer and wells; tab row; body and selected tab; panels; fields, buttons, tabs; hover and selected rows |
| `line`, `line2`, `tick` | #2a2a2a, #3a3a3a, #4a4a4a | outlines; group dividers, knob track, outlined buttons; scale ticks |
| `text1`, `text2`, `text3`, `textOff` | #f2f2f2, #bdbdbd, #8a8a8a, #555555 | labels, values, lit icons; ordinary text; captions and units; disabled |
| `ok`, `rec`, `mute`, `warn` | #3fd26b, #ff3b30, #4c8dff, #ff9f2e | as tokens.css, brighter to sit on the darker chrome |
| `meter`, `meterHot`, `meterClip`, `meterWell` | #e9e9e9, #ffb35c, #ff3b30, #0a0a0a | meters (hot from 6 dB below full scale) |
| `knobFace`, `knobTrack`, `knobValue` | #2a2a2a, #3a3a3a, #f2f2f2 | knobs |
| `faderSlot`, `faderCap` | #090909, #f4f4f4 | faders |
| identity colours | as tokens.css | 2 px lines and instrument icons only |
| sizes | top 52, tabs 64, pages 96, footer 28, controls 30, corners 6 and 8 | |
| type | labels 12/600/+0.04 em upper; captions 11/500; body 13; names 14; tab names 13/700/+0.08 em upper; page title 20/700/+0.10 em upper; one big read-out per page 28/600 | |

## 4. A player's tab

### 4.1 The tab

Icon of the player's live instrument (the identity colour), the name (uppercase), a second line: what is live ("Electric guitar", "Keys + Voice") or the first warning in amber ("No headphones chosen", "Kit is silent"), and **one thin meter per live instrument** (the louder side of each, `Member::level` read as today), so a player with keys and a voice shows two bars. A red dot on the icon while a take records them; an amber dot when something needs fixing. Selected: `bg2`, joined to the page row, a 2 px identity line on top. Compact (many players or a narrow window): icon and name only. Click: that player's tab. Right-click: Rename..., Keep a copy for later, Remove *Name*... (the ⋮ menu's commands). Drag: reorder (the order the tabs and mix groups use).

### 4.2 The page row

**Left: name and instrument chips.** One chip per instrument the player has, in their order: the instrument's icon, its short name (Electric, Acoustic, Bass, Kit, Keys, Voice, or the name the player gave it), its own small meter, a blue **M** while muted for everyone, an amber dot when something of it needs fixing. A standby instrument's chip is dimmed and says **standby** in place of the meter. The selected chip has a white outline. Click: select it (Input and Plugins follow, the page stays). Double-click a standby chip: Make live. Right-click: Rename..., Make live / Put on standby, Remove... Last, a dashed **+** chip: Add an instrument, a microphone or an audio source for *Name* (the existing attach menu). Several instruments can be live at once (keys and voice): a microphone or an audio source is always live; of the other instruments one is live (`setActive`).

**Centre: the pages.** Two groups, each under a caption with a line either side:
- **[Instrument's name]** (with its identity dot): **Input › Plugins**. Sub-lines: the input ("Input 1", "Keystation 49", "Input 5 + 6") and the plugin ("Neural Amp Modeler", "Direct", "No plugin" in amber, "Missing" in amber).
- **[Name]'s headphones**: **Mix › Output**. Sub-lines: "Mike's mix" and the output ("Outputs 3-4", "No headphones" in amber).

An amber dot on a page icon means something on that page needs fixing; an amber ring on Output means "Too loud: lower Mix level" (as the ring on the Mixes tab's mix button did).

**Right: the selected instrument's own two settings**, under its short name as a caption: **Mute for everyone** (a switch, `setMuted`; blue when on; revision A1) and **In the Main mix** (a knob with its dB, `setGainDb`; the same value as that channel's fader on the Main mix tab, the one exception the owner allowed on 2026-12-10). Then **⋮**: Rename *Name*..., Keep a copy of *Name* for later, Remove *Name*...

### 4.3 Input (the selected instrument)

An audio instrument:
- **Comes in on**: the interface input (`setInput`), or a pair for a stereo source or a kit module (Left, Right: `setInputPair`). Inputs of a second device are listed after the interface's (`secondInputChannelNames`). "The socket on the audio interface the electric guitar is plugged into."
- **Loudest**: the big read-out, and the **meter**: a long horizontal bar, −60 to 0 dB, a peak-hold line, an **Aim here** band from −18 to −6 dB, the latching **Clip** light.
- **The gain is the knob on the interface**: a drawn hardware knob and "Turn **Gain 1** on the front of the interface while Mike plays as loud as they will. Stop when the loudest notes land in AIM HERE. If CLIP lights, turn it back a little. Live Room has no gain of its own for an input." There is no software input gain in the engine (the built-in amp's own Input knob is the plugin's, on its page).
- **The last 30 seconds**: the loudest moment of each half second, drawn from the same meter readings by the screen (nothing new in the engine), with the Aim band, so a player can see their peaks after playing.
- Status: "● Sound is coming in." (green) or "Play something: the bar should move." (amber); on standby "On standby: nothing comes in until it is made live."

A MIDI instrument (keys, kit): **Played from** (the MIDI device: `setMidiInput`, "All MIDI devices" when there are two or more), **Notes arriving** (a light and "last note just now"), **MIDI monitor...**; for a kit also **Drum pads...**, **Hi-hat pedal...** and **Kit module's own sound** (`setModuleSound`; while it is on, the kit is heard from the module's input pair and its page is an audio instrument's: **Comes in on** the pair, **Loudest**, Aim here and the gain words, "The bar shows the kit module's own sound as it comes in."); then **Sound after the plugin** (the meter after the plugin) and, with no plugin, "No sound yet: Ana's keys need a plugin. **Choose a plugin**".

A panel **This instrument** at the right: **Name** (`setInstrumentName`; "Clear it to go back to the usual name."), **Sounding**: LIVE, or **Make live** (`setActive`; "Mike's electric guitar then goes to standby."), **Put on standby**, and for a microphone "A microphone is always live."; at the foot **Remove *instrument*...** (`removeMember` on the instrument). Nothing changes while a take is recorded: these show "Not while recording: press Stop first." as today.

**The meter's source (engine note; agrees with `docs/stage-tabs-plan.md`).** The engine reads an instrument's interface input before the plugin only inside the built-in amp (`Amp::readInputPeak`). The minimum for tonight, as the architect's plan has it, is `Member::sendLevel` under the caption **Sound after the plugin** for every instrument. Where time allows, the full Input meter is: the built-in amp's input peak when that is the instrument's plugin, otherwise the instrument's level as the mixes are given it (`Member::sendLevel`: after the plugin, before the Main mix level), with the Aim band and the gain words shown **only** for the built-in amp or Direct (where that level is the input). With another plugin the bar is captioned **Sound after the plugin** and the gain hint reads "If the sound is weak or crackles, check the Gain knob for Input 1 on the interface." Phase 1b (small, needs architect review, audio thread): a peak atomic in `MemberFeed::processBlock`, which already sits between the input and the plugin; then every audio instrument gets the true input meter.

**Phase 1b as built (audio-engine, 2026-12-17).** Every instrument that comes in on an interface input has the true input meter, plugin or not: **Loudest**, the bar, **Aim here**, the last 30 seconds and the **Clip** light all read `Member::inputLevel` and `Member::inputClipped`, taken from the samples as they come in, before the plugin and before any level or mute (`studio::MemberFeed::readInputPeak`; for an input pair that goes past the feed, `GainProcessor::readInputPeak`). So "Mute for everyone" and the plugin's own knobs do not move the bar. With a plugin, the words in the gain box end "The bar shows the electric guitar as it comes in, before Neural Amp Modeler: nothing in the plugin moves it." in place of "Live Room has no gain of its own for an input." The Clip light is the engine's and stays lit until it is clicked, as a strip's does on a Mix page ("If CLIP lights, turn it back a little and click the light to clear it."; its help line says the same); it no longer goes out when another instrument is chosen, and it does go out when another input is chosen for the instrument (the light is about the socket). **Sound after the plugin** is now the caption for an instrument played over MIDI only (it has no input to meter). An audio instrument with no input chosen shows the empty bar and "No input is chosen: choose the socket above, and the bar shows what comes in." The sound after the plugin is not shown a second time on Input: the chip's own small meter beside the instrument's name is that. On standby the bar still shows nothing ("On standby: nothing comes in until it is made live."), and the Clip light is not lit by what comes in then. Not reviewed by the beginner-advocate yet: the click to clear and the new sentence.

### 4.4 Plugins (the selected instrument)

**Left, the chain column (270):** the instrument's group: its input as a node, a wire, **the plugin card** (name, kind tag AMP / DRUMS / KEYS / EFFECT, the preset with "(edited)", and for plugins whose pages Live Room knows, **Pedals · Amp · Cab** buttons that turn the plugin to that page: `showPluginPage`), a wire, "To the mixes". A Direct card reads "As it comes in, no amp or effects". A standby instrument's card is dimmed under **STANDBY**. Under it: "Each instrument has its own plugin. Choose another of Mike's instruments above to see its plugin."; while recording, in amber, "Recording: plugins can't be changed. Presets can."

**Right, the plugin:**
- A head row: the plugin's name and "Electric guitar · drawn at 66 %"; **Change...** (the plugin list for this instrument: `choosePlugin`; grey with its help while recording); the **preset bar** (← → and the preset field: the plugin's presets as the phones read them, `presets::load`, `keepEdited`, `putEditedBack`; "edited" in grey italics; for the built-in amp also **Save** and **Save as**: `PlayerScreen::saveChangesToPreset`, `saveNewPreset`, `stepPreset`); **Open full size** (`openEditor`, Cmd Return).
- The plugin's own window, as large as fits, centred, nothing drawn over it (`PluginEditors`, as today's Stage).
- States: **No plugin** shows the plugin list in place of the window: "Choose a plugin for Ana's keys", a search field, Made for keys, Other, No plugin ("settings kept" where `pluginSettingsKept`). **Direct** shows "Direct", the sentence and **Choose a plugin...**. **Missing or failed**: "Yash's kit is silent", why, **Load it again** (`loadPluginAgain`), **Choose another...**, "If it fails again, choose another." **Loading**: the plugin's name and "Loading..." with a thin bar. **In its own window**: "Superior Drummer 3 is open in its own window. It is still playing. **Bring it to the front**". **The sound changed** and **Put *plugin* back** after a change: a line under the head row, as on today's Sound card. A **standby** instrument's plugin is shown (it is loaded) under a line "On standby: Mike plays the electric. This sound is loaded but silent. **Make live**".

### 4.5 Mix (the player's headphones)

Header: "**Mike's mix** What Mike hears in their headphones. **Nobody else's mix changes.**"

The strips, one group per player in tab order (head: 2 px identity line and the name), then the **Song** group (the song's playback in these headphones). **Each instrument is its own channel**, this player's own ones included, as the Mixes tab does: the plate reads "Electric · own", "Acoustic · standby own". Per strip, top to bottom: the state note ("Muted in this mix", "Muted for everyone ›" linking to that player's tab), the pan read-out and bar (`setSendPan`; "off" when the mix plays from one output), **M** (mute in this mix: `setSendMuted`), the fader with its scale and the pre-fader meter (`setSendDb`), the dB value, the plate. All behaviour is `04-mixer-and-phone.md` 1.4 unchanged, in the new look.

Right panel (250): **More me** (a knob centred at 0, its dB below: the Mixes tab's More me, with its rule of at most 6 dB a move), **Hears the click** (toggle, `setMixClick`; "When the band's click is on (K)"), **Copy mix from** (Main mix, each other player's mix; **Undo copy**: `MixerPanel::copyMix`, `undoCopy`).

### 4.6 Output (the player's headphones)

Left: **Hears through**, "where Mike's headphones are plugged in": a list (not a menu: it is the whole page's question) of **Off** ("Mike hears nothing"), each stereo pair and each single output ("same sound in both ears"), each with who else plays there ("also Sam's mix", "also Main mix"); missing outputs "(unavailable)" in amber. `setMixOutput`. With none: "No headphones chosen: Mike hears nothing until an output is chosen."

Right: **Mix level**, "how loud Mike's headphones are": a 150 px knob and its dB (`setMixLevelDb`), the stereo meter (`mixMeter`), the **Safety limiter** light (outline while the mix's limiter works, filled amber with "Too loud: lower Mix level" while it holds 3 dB or more: `mixLimiterDb`, `mixTooLoud`), and "Turn the interface's headphone knob for this output to set how loud it can go; set the balance of the band in Mix."

## 5. The Main mix tab

Page row: **MAIN MIX**, "What the room hears. Takes start at these levels." (revision A8); pages **Mix › Output**; at the right **Output master** (knob and dB).

**Mix:** "Main mix · What the room hears · 6 channels · 1 on standby · The song plays through the speakers too". Every channel, grouped by player: state note ("Muted for everyone ›", the link to the player's tab and that instrument), pan (`setPan`), fader (`setGainDb`) and the meter after the Main mix level, dB value, plate (channel name, player's name or "standby"). No M on these strips (the mute for everyone is the instrument's, on its player's tab: one home) and **no solo** (the live mix has none: section 9).

**Output:** **Output**, "where the room's speakers are plugged in" (`setMainOutput`, same list rules as Hears through); **Output master**, "the last level before the speakers" (`setMasterDb`), its stereo meter and **LIM** ("A safety limiter after it. It is always on.": `readReduction`). The top bar no longer carries the Output master: this is its one home, and the right end of the page row shows it on the Main mix tab.

## 6. Add player, and the empty band

**+ Add player** opens a temporary tab **NEW PLAYER** selected at the end of the row: "What do they play?" with six tiles (Guitar, Bass, Drums, Keys, Vocals, Audio source: `addPlayer`) and the saved players as links (`addSavedMember`), and **Cancel**. Choosing makes the player, names them as today (`defaultMemberName`) and opens their tab on **Input**, with the amber dots on the pages that still need something (input, plugin, headphones) and the page row's sub-lines saying what. "Play something: the bar should move." until sound comes in, then "Sam is ready to play." in the help line. No step is forced: the tab works with anything missing, and the tab's amber second line says the first thing missing.

**Empty band:** only the Main mix tab and a prominent **+ Add player**; the Main mix page reads "**No players yet.** Add the first player: say what they play, then plug them in." with **Add player**. (Screenshot 11.) The **Band** tab, which opens first, says the same in the middle of its page with a large white **Add player** (the owner, 2026-12-22; `Tests/stage_empty_band.py`); Cancel on New player, and the last player leaving, come back to it.

## 7. States

| State | What shows |
|---|---|
| No plugin yet | Plugins page is the plugin list (4.4); amber dot on Plugins and on the chip; "1 left out" in the top bar (a take would leave them out) |
| Plugin failed or missing | "…is silent", Load it again, Choose another (4.4); amber on Plugins, the chip and the tab's second line |
| Standby instrument | Dimmed chip with "standby"; its Input and Plugins pages show it with a standby line and **Make live**; its channel dimmed in every mix, its level kept and settable |
| 8 or more players | Tabs go compact (icon and name), then scroll with ‹ › at each end; keys 1-9 still reach the first nine; strips narrow to 64 px then scroll sideways |
| Empty band | Section 6 |
| Recording | Record take becomes red **Stop · Take 4**, the clock red; a red dot on each recorded player's tab icon; Change... and the plugin list grey with "Not while recording: press Stop first."; presets still load (`presetLoadAllowed`); instrument changes refused as today |
| Too loud | Output page's Safety limiter light filled amber with the words; an amber ring on the Output page icon; the tab's second line unchanged (it is not broken) |
| No headphones | Amber on Output, its sub-line "No headphones", the tab's second line "No headphones chosen" |
| Plugin in its own window | Plugins page says so with Bring it to the front |

## 8. Keyboard

| Key | Does |
|---|---|
| Cmd 1, Cmd 2, Cmd 3 | Stage; the Stage on the Main mix tab (View > Main mix, as the architect's plan has it, so Cmd 2 still means "the mixes"); Studio. View > Mixes is gone |
| 0 | The Main mix tab |
| 1 to 9 | The first nine players' tabs |
| Ctrl Tab, Ctrl Shift Tab | Next and previous tab |
| I, P, X, O | Input, Plugins, Mix, Output on a player's tab (Mix and Output on the Main mix tab) |
| [ and ] | Previous and next instrument of this player |
| M | Mute for everyone, the selected instrument, on every page (a channel in a mix is muted in that mix by a click on its M only; revision A1) |
| Cmd Return | Open full size (the selected instrument's plugin) |
| Page Up, Page Down | Previous and next scene; Cmd S Update scene; Shift Cmd S Save as new scene |
| Space, R, K, Shift T | Play/stop the song (the top bar's ▶ Play / ■ Stop), Record take, the click, tap tempo |
| Left, Right, Up, Down | On a Mix page: channel, and its level (as the Mixes tab) |

None of these act while the plugin holds the keyboard (as today); clicking a tab or page always works. VoiceOver: tabs are a tab list ("Mike, electric guitar, 2 of 6"); chips a list of toggle buttons; pages a tab list.

## 9. Every control and what backs it

All names are in `Source/Engine.h` unless another file is named. **Left out** means not drawn.

| Control | Backed by |
|---|---|
| Stage / Studio switch | `MainComponent` tab switch (Mixes removed) |
| Scene ‹ › | `stepScene` |
| Scene field and its menu (setlist) | `recallScene`, `renameScene`, `deleteScene`, `moveScene` (`StagePanel::showScenes`) |
| Update / Save as | `updateScene` / `addScene` (`StagePanel::updateScene`, `saveNewScene`) |
| 1 left out | `Studio::wouldRecordInBandTake`, `PlayerNeeds` |
| Song menu, New song... | the Record take control (`RecordBandControl`) as today |
| Clock, Record take, Stop | `startRecording`, `stopRecording`, `isRecording`, `recordingSeconds` |
| Tabs: order | the band's member order (drag: as today's strip order) |
| Tab meter (one bar per live instrument) | `Member::level` of each live instrument |
| Tab red dot while recording | `Studio::isRecordingMember` |
| Instrument chip select | UI selection only |
| Chip: Make live / Put on standby | `setActive` (`-1` for none) |
| Chip meter | `Member::level` |
| + chip: add instrument, microphone, audio source | `attach` |
| Rename instrument | `setInstrumentName` |
| Remove instrument / player | `removeMember` |
| Rename player | the player's `name`, as Gear's Name row does (`GearSidebar`) |
| Keep a copy for later | `saveMember`; Saved players `addSavedMember`, `forgetSavedMember` |
| Mute (instrument) | `setMuted` |
| In the Main mix (instrument) | `setGainDb` |
| Comes in on | `setInput`, `setInputPair`; names `inputName`; second device `setSecondInput` (Settings) |
| Input meter, Loudest, Clip | `Member::inputLevel`, `Member::inputClipped`: the input before the plugin (`MemberFeed::readInputPeak`, Phase 1b, built 2026-12-17: 4.3). A MIDI instrument: `Member::sendLevel`, "Sound after the plugin"; a kit heard as its module (`Member::hearsModule`) is metered at its input pair |
| The last 30 seconds | the same meter readings, kept by the screen |
| Gain hint | words only |
| Played from (MIDI), Notes arriving | `setMidiInput`, `midiInputAway`; arrivals as the MIDI monitor counts them |
| Drum pads..., Hi-hat pedal..., MIDI monitor... | the existing windows (`DrumNotesPanel`, hi-hat pedal, MIDI monitor) |
| Kit module's own sound | `setModuleSound` |
| Plugin card, Change..., plugin list | `pluginChoices`, `choosePlugin`, `pluginSettingsKept`, `pluginChangesAllowed` |
| Pedals · Amp · Cab | `showPluginPage` (`PluginPage::pedals/amp/cab`) where `presets::pageNumber` knows the plugin |
| Preset ‹ › and menu, edited, put back | `presets` (phones' list), `presetLoadAllowed`, `keepEdited`, `putEditedBack`; `PlayerScreen::stepPreset` |
| Save / Save as (built-in amp) | `PlayerScreen::saveChangesToPreset`, `saveNewPreset` |
| Open full size | `openEditor` (`PluginEditors::openOwnWindow`) |
| Load it again | `loadPluginAgain` |
| Plugin window in the page | `PluginEditors` (as today's Stage) |
| Mix strips: level, pan, M | `setSendDb`, `setSendPan`, `setSendMuted` |
| Pre-fader meter in a player's mix | `Member::sendLevel` |
| Song strip in a player's mix | the Song group's send, as on the Mixes tab |
| More me | `MixerPanel`'s More me (sets the player's own sends) |
| Hears the click | `setMixClick` |
| Copy mix from / Undo copy | `MixerPanel::copyMix`, `undoCopy` |
| Hears through | `setMixOutput`, `outputName`, `isStereoOutput` |
| Mix level, its meter, Safety limiter, Too loud | `setMixLevelDb`, `mixMeter`, `mixLimiterDb`, `mixTooLoud` |
| Main mix strips: level, pan | `setGainDb`, `setPan`; `mainIsMono` for "off" |
| Output (Main mix) | `setMainOutput` |
| Output master, Safety limiter | `setMasterDb`, `MasterProcessor::readReduction`, `readPeak` |
| Footer: Click, Tap, BPM, 4/4, beats | `setClick`, `tapTempo`, `setBpm`, `setBeatsPerBar` |
| Footer: 2 phones connected | `Remote::phonesSeen` (phones heard from in the last 10 s; this computer's own requests not counted); a click opens the Room and phones window |
| Footer: audio status | the engine status read-out of the shell, moved |
| Footer: Settings | the Settings window |
| Rooms | `setRoom (stage::bigRoom().roomId)` once for a band in another room (D10); nothing drawn |

**Left out (the engine cannot back them, or nothing needs them):**

| Asked or in the rough mock-ups | Why | What would back it |
|---|---|---|
| A **chain** of several plugins per instrument: add, reorder, switch off, remove one | One plugin per `Member` | Phase 2, section 10 |
| **Solo** in the Main mix | The live mixes have none (decided 2026-12-08, `docs/mixes-headroom-plan.md`) | Not proposed |
| **Record arm** per player on the Stage | Record take records every live player; there is no per-player arm on the Stage | Not proposed (the Studio's tracks have arm) |
| **Tuner** | The engine has none | A tuner node (audio-engine) |
| A **phone light per player tab** | The desktop does not know whose phone is whose: phones are seen by address only (`Remote::seen`) | The phone telling the desktop which player it is (companion-sync, `docs/protocol.md`) |
| A **software input gain** | None in the engine; the interface's knob is the gain | Not proposed (the built-in amp has its own Input) |
| **Input meter before the plugin** for plugins other than the built-in amp | Built 2026-12-17 (Phase 1b, 4.3): `Member::inputLevel` | Nothing |

## 10. Phase 2: a chain of plugins per instrument (the owner's "add plugins to the chain")

Shown in the mock-up behind "Phase 2" (screenshot 14), not to be built tonight. The column becomes the instrument's chain: cards with a drag grip, the kind tag, a power button (on: green; off: grey, the plugin kept and silent), **+ Add plugin** at the end and between cards on hover; right-click Replace..., Remove. The page shows the selected card's plugin.

What the engine would need (for the architect, plugin-host and audio-engine): `Member` holding an ordered list of plugins (description, state, node, bypass) in place of one; the graph wiring them in order between `feedNode` and `gainNode`; latency summed for the take's shift; each plugin's state in bands, scenes, saved players and kept settings; the phones' plugin controls per slot (`docs/phone-plugin-controls-plan.md`); the Studio's MIDI tracks playing through the whole chain; the dry and wet takes unchanged (wet after the last). Bypass must be a real bypass node or the plugin's own bypass parameter, decided by plugin-host.

## 11. What is removed, and where each thing went

| Removed | Where it went |
|---|---|
| The live room picture, name tags, places, dragging players to places, the band strip | Nothing: the tab row is the band (order by dragging tabs) |
| The equipment room, Gear's pictures, "How it looks (picture only)", amp pictures and colours, Hide amp, instrument pictures, the plugin picture capture | Nothing: no pictures (D6). Their engine data is kept and unused, so a band file opens the same on `devel` |
| Rooms: the first-start picker, Change room..., "Not in the room", "full" | Nothing on screen; every band in the Big room (D10) |
| Gear sidebar: Instruments list | The instrument chips (4.2) |
| Gear: Make live, standby, Rename, Remove instrument, Add instrument | Chips' clicks and right-click; Input page's This instrument panel; the + chip |
| Gear: Input, MIDI device, Drum pads, Hi-hat pedal, MIDI monitor, module sound | Input page (4.3) |
| Gear: Sound card (plugin, Change, preset, Open, Load it again, Put back, The sound changed) | Plugins page (4.4) |
| Gear: Headphones | Output page, Hears through (4.6) |
| Gear: Name, Keep a copy for later, Remove player | ⋮ menu and the tab's right-click |
| The player screen's header: Live room back button, instrument tabs with M, Sound/Gear switch, In the Main mix, Own window | Tabs (no back needed); chips; Mute and In the Main mix at the page row's right; Open full size on the Plugins page |
| Stage toolbar: Perform/Edit, Add player, scenes, click, tempo, beat lights | Edit mode is gone (everything is always editable, as the tabs show it); + Add player in the tab row; scenes in the top bar; click, tempo, beats in the footer |
| Mixes tab: Main mix | Main mix tab, Mix page (5) |
| Mixes tab: a player's mix, More me, Copy mix from, Hears the click | That player's Mix page (4.5) |
| Mixes tab: Hears through, the pinned Mix strip (level, Lim, Too loud) | That player's Output page (4.6) |
| Mixes tab: Output (Main mix) | Main mix tab, Output page |
| Shell strip: Output master fader and Lim | Main mix tab, Output page, and its knob at the right of the Main mix tab's page row |
| Shell strip: engine status, phones, settings | Footer |
| Shell strip: recording state and Stop | The top bar's Record take (Stop · Take n) and red clock |
| The Mix link and "No headphones chosen" on markers | The Output page's amber dot and the tab's second line |

## 12. Screenshots (1440 x 900 unless named; looked at)

| File | Shows |
|---|---|
| `img/player-tabs-01-main-mix.png` | Main mix, Mix page |
| `img/player-tabs-02-main-output.png` | Main mix, Output page |
| `img/player-tabs-03-input.png` | Mike's electric, Input |
| `img/player-tabs-04-plugins.png` | Mike's electric, Plugins (the built-in amp, its pages) |
| `img/player-tabs-05-mix.png` | Mike's mix (own channels Electric and Acoustic, standby own; muted in this mix) |
| `img/player-tabs-06-output-too-loud.png` | Yash's Output with Too loud |
| `img/player-tabs-07-no-plugin.png` | Ana's keys with no plugin: the plugin list |
| `img/player-tabs-08-plugin-missing.png` | Yash's kit is silent |
| `img/player-tabs-09-drums-input.png` | Yash's kit, Input (MIDI) |
| `img/player-tabs-10-ten-players.png` | Ten players: compact, scrolling tabs; Sam's mix |
| `img/player-tabs-11-empty-band.png` | Empty band |
| `img/player-tabs-12-recording.png` | During a take |
| `img/player-tabs-13-add-player.png` | Add player: What do they play? |
| `img/player-tabs-14-chain-phase2.png` | Phase 2 chain (not for tonight) |
| `img/player-tabs-15-standby.png` | Mike's acoustic on standby, Plugins (Direct) |
| `img/player-tabs-16-second-instrument.png` | Ana's voice selected: Input of her second instrument |
| `img/player-tabs-size-1240x760.png` | 1240 x 760: compact tabs, chips without names |
| `img/player-tabs-size-1920x1080.png` | 1920 x 1080, Mike's mix |

## 13. For the beginner-advocate

Please review: (1) whether the caption split "Electric guitar: Input › Plugins | Mike's headphones: Mix › Output" is read without help, and whether a player with one instrument needs the chips at all (we show the one chip so "+" is found); (2) the Input page's gain words, and the honesty of the meter caption when it is after the plugin (4.3); (3) whether the scene bar in the middle of the top bar is mistaken for the song; (4) white meters with amber and red only near the top; (5) that Mute and In the Main mix at the right belong to the selected instrument, not the player (the caption says which); (6) the Main mix strips having no M; (7) the Add player tab.

## 14. Build order for tonight (to studio-features / ux-designer code)

1. `StageLook.h` tokens and the drawn controls (knob, lit-cap fader, white meter, line icons, toggle, chip).
2. The tab row and page row over the existing engine; Main mix tab from `MixerPanel` (Main mix) restyled; player Mix from `MixerPanel` (player mix) restyled; Output page from the toolbar's output menu and the pinned strip.
3. Plugins page: today's `PlayerScreen` plugin area and preset code, without the room; the chain column.
4. Input page from `GearSidebar`'s Input and MIDI rows.
5. Remove the room drawing (`StageRoom`, `StageArt`, `GearRoom`, `Looks` pictures) from the Stage's paint path; keep their data code until a cleanup step.
6. Footer; Mixes tab and shell items removed. `setRoom (stage::bigRoom().roomId)` on open.

Real-time changes: none in 1 to 6. Phase 1b (input peak) and Phase 2 (chain) need the architect.

## Revision B (2026-12-17): fuller pages, mock-up

The owner on the built Stage: "A lot of these tabs feel very empty." Mock-up only, nothing built: `Design/mockups/stage-fuller.html` (review bar: screen, window size, "Ana also on outputs 3-4", "Interface unplugged"). Screenshots at 2x in `Design/mockups/img/stage-fuller-*.png`: `main-mix`, `main-output`, `mike-input`, `mike-mix`, `mike-output`, `mike-output-shared`, `mike-output-unplugged`, `yash-input-no-plugin` (1440 x 900), `main-mix-1240x760`, `mike-input-1240x760`. All looked at. The Plugins page is unchanged.

| # | Change | Reads (engine values that exist today) |
|---|---|---|
| B1 | Every page is one panel of fixed proportions, 1160 x 560 at 100 %, centred like a plugin window and drawn at the size that fits the content area (clamped 85 % to 125 %: 114 % at 1440 x 900, 89 % at 1240 x 760). Nothing stretches; the band chrome (top bar, tabs, page row, footer) is as built | Nothing new |
| B2 | **Input** (an instrument on an input): the page is the signal path, left to right, four steps with a meter each. **1 Input**: socket drawing, Comes in on, a vertical meter with AIM HERE and peak line, Loudest, "In AIM HERE: good", Clip light. **2 Plugin**: name, kind tag, preset, a meter "Sound after the plugin" with its dB now, Plugins link. **3 Goes to**: Main mix (meter, level and pan, Mute for everyone as read-outs) and the player's headphones (meter of their mix, the instrument's level in it, Hears through), each with Open. **4 A take keeps**: Wet, Dry, MIDI (MIDI greyed for an instrument without it) as plain text, and "Recorded into *song*, starting at *name*'s Main mix level". Below: The last 30 seconds as a 40-pt strip; the gain words and This instrument side by side, compact | `Member::inputLevel`, `inputClipped` (step 1); `sendLevel` (step 2); `level`, the Main mix volume and pan (`setMainPan`), `muted` (step 3, Main mix); `mixMeter`, `sends[id].db`, `mixOutput` (step 3, headphones); the take's wet/dry/MIDI rule and the Record take song (step 4); the screen's own 30 s history |
| B3 | Step 3's Main mix level and Mute for everyone are read-outs, not second controls: their home stays the page row (one home per setting) | as B2 |
| B4 | **Drums with no plugin**: the Plugin step is the plugin list itself (search, the instrument plugins found on this Mac with Choose; Superior Drummer 3 first), not an empty meter and graph. Played from shows the MIDI device, "Notes are arriving", the last four hits (note, velocity), MIDI monitor..., Kit module's own sound. Goes to and A take keeps are dimmed: "Nothing yet: not recorded until a plugin is chosen. Then: Wet and MIDI." | the plugin choices offered to MIDI instruments; `DrumHits` (last hits); `midiInput`; the module-sound switch; the "not recorded" rule |
| B5 | **Output** (player and Main mix): the list becomes a drawing of an audio interface (our own, no brand): inputs 1-8 read-only with who is plugged in, outputs as five pairs with a plate under each: SPEAKERS / a player's name / Free; the chosen one outlined white with a tick; two mixes on one pair amber, "MIKE + ANA, both mixes play here"; outputs the device lacks dashed amber, "not on this device", with the reason over the drawing. Click a pair to choose it; one socket alone is a single output (same sound in both ears); **Off** is the last plate (players only). Under it: Mix level (or Speaker volume) knob at 92 pt with its meter and the Ear protection light, and "*Name* hears ...", the help, and every mix's outputs | `outputChoices()` (what the device offers, singles and pairs), `mixOutput` per player, `mainOutput`, `sharersOf()`, the device's channel count; `mixLevelDb`/`mixMeter`/`mixLimiterDb`/`mixTooLoud`; `masterDb`/`masterLevel`/`limiterDb`; member inputs |
| B6 | **Main mix**: strips at a fixed width (108 pt) grouped by player, a dashed **+ Add player** slot after them, and a master section on the right: Speaker volume fader with its meter, the value, Ear protection, Outputs 1-2 link, and the two sentences "The song plays through the speakers too" and "A take records each player's own tracks, not this mix". The page row's Speaker volume knob gives way to a read-out (Speakers, Outputs 1-2, Speaker volume) and the Ear protection light | the Main mix's level, pan, `level` per channel; `masterDb`, `masterLevel`, `limiterDb`, `mainOutput` |
| B7 | **A player's Mix**: the same 108-pt strips (pan, M, fader, meter, plate) and the Song strip; the side column keeps More me, Hears the click, Copy mix from, and gains "Out to": Hears through, the mix's meter and Mix level, with a link to Output | `sends` (db, pan, muted), the Song send (`studioChannelId`), `moreMe`, `mixClick`, Copy mix from; `mixOutput`, `mixMeter`, `mixLevelDb` |

**Left out because the engine cannot back it (later ideas, not on screen):**
- A song playback strip in the Main mix: the song is in the Main mix already (the Studio's output goes into the master; corrected 2026-12-21, Design/05-studio.md U13), with no strip of its own there; its level is the Studio's. The facts line says the speakers play it.
- A true stereo meter for the speakers and each headphone mix: the engine keeps one peak per mix (`masterLevel`, `mixMeter`), so the meter shows one reading (the built strips show it twice, as now). Left and right peaks would need `readPeak` per side.
- Per-instrument choice of what a take keeps (wet/dry/MIDI switches): every take keeps all that apply; shown as text.
- Plugin categories ("made for drums"): the list is one list, as the engine offers it.
- Off for the Main mix: not drawn, as the Main mix Output page never offered it.

**Scaling:** at more than 8 or so channels the console scrolls sideways inside the panel; the panel does not grow.

**For the beginner-advocate:** (1) whether the four numbered steps on Input read as "where my sound goes" without help; (2) the read-outs in step 3 next to the real controls in the page row; (3) whether the interface drawing is read as "my interface" though it is not a picture of theirs (no brand, 10 outputs drawn from what the device reports); (4) the amber shared plate's words; (5) the plugin list replacing the Drums Input page's meter.

## Revision C (2026-12-17): one home for choosing a plugin; quick cards

Mock-up only, nothing built: `Design/mockups/stage-fuller.html` (review bar: new screens "Yash: Plugins, no plugin" and "Band: quick cards", and "Six players"; the cards were simplified the same day, C2). Screenshots at 2x, all looked at: `Design/mockups/img/stage-fuller-yash-input-no-plugin.png`, `stage-fuller-yash-plugins-empty.png`, `stage-fuller-mike-input.png`, `stage-fuller-main-mix.png` (redone), `quick-cards-4.png`, `quick-cards-6.png` (1440 x 900), `quick-cards-1240x760.png`.

### C1. Choosing a plugin has one home: the Plugins page

The owner on Revision B: "If on the input you choose the plugin, what does the plugins page do?" Decided: the plugin list lives on the Plugins page only (B4 is withdrawn).
- **Input, no plugin** (Drums): step 2 is a small card, "No plugin yet", "The plugin is the sound of the kit. Until one is chosen, Yash's drums make no sound." and **Choose on Plugins ›**, beside an empty meter. Step 1 (Played from, the last hits, Kit module's own sound, MIDI monitor...) unchanged; steps 3 Goes to and 4 A take keeps are now separate, as on Mike's page (4 reads "Nothing yet: not recorded until a plugin is chosen", Wet and MIDI greyed).
- **Plugins, no plugin** (new screen, the 4.4 "No plugin" state in the Revision B look): left, the chain with the MIDI device, a dashed amber **No plugin** card, "To the Main mix and every headphone mix" and "Choosing a plugin is done here only". Right, "Choose a plugin for Yash's drums": search, **Look for new plugins** (`Engine::startScan`), **Made for drums** then **Other instrument plugins** (`pluginChoices` with its `madeFor` count; this corrects B's "left out: categories"), **Or no plugin**: Kit module's own sound, which links to the Input page where its switch is. A side card describes the hovered plugin (what a take keeps, where it starts in the Main mix).
- Small fixes: "as loud as they will"; the Main mix page row no longer shows Ear protection (it stays in the Speakers section).

### C2. The Band tab: one quick card per player (simplified 2026-12-17)

The owner on the first cards: "These cards have too much on them, make them simpler and easier to look at. Everything on them should be interpretable with as few words as possible." Redone: icons, states and a word or two; every explanation is a hover tooltip, never on the card. Pictures (all looked at): `quick-cards-4.png`, `quick-cards-6.png` (1440 x 900), `quick-cards-1240x760.png` (six players).

**Where:** a **Band** tab, first, before Main mix (the Main mix is the room's sound; the cards are mostly each player's own ears and mute). Page row: **BAND** and counters, icon and number only (players, no headphones, no plugin, clipped, muted, too loud; each names itself on hover). Footer help: "Hover anything for what it does. Click a name for the rest."

**Layout:** fixed 300 pt cards, about 215 pt tall, centred: 4 in one row, 5-6 as rows of 3 (fits 1240 x 760); more players add rows (the page scrolls).

**A card, four rows:**

| Row | Shows | Backed by |
|---|---|---|
| Icon, NAME › | click opens the player's tab | `StageTabs` tab switch |
| Status (right of the name) | one dot and at most two words, most urgent first: NO HEADPHONES, NO PLUGIN (orange), CLIPPED (red), MUTED (blue), TOO LOUD (orange); all fine: a green dot alone | `mixOutput`, `needs::of`, `inputClipped`, `muted`, `mixTooLoud` |
| Instruments: one segmented row of chips | lit chip = live, dim = standby; a click on a dim chip makes it live (the live one goes on standby; refused while recording). A live chip has a thin input meter, a red clip dot only when clipped (click clears), and an **M**: Mute for everyone for that instrument (blue when on). Ana's Keys and Mic are both live, each with its own M: mute is per instrument in the engine | `Engine::chooseLive`, `Engine::setMuted`, `inputLevel` (MIDI: `sendLevel`) |
| Headphones | headphone icon, a horizontal Mix level slider with the mix meter under it, the dB number (orange when Too loud). No headphones: icon crossed in orange, the row and the next dimmed | `setMixLevelDb`, `mixMeter`, `mixTooLoud` |
| More me knob with its value; metronome button | metronome lit = hears the click | MixerPanel's ganged move of own sends; `Engine::setMixClick` |

Gone from the card: section titles, "Hears through Outputs", Ear protection, the More me and click explanations, "Click is off for everyone (K)", Make live buttons and STANDBY labels, the vertical fader, the Choose-on-Plugins link (the status's tooltip and the name lead there).

**Left out on purpose:** tuner, solo, plugin knobs, presets, gain, the player's mix strips, Main mix level and pan, choosing outputs, Remove. The band's click and tempo stay in the footer.

**For the beginner-advocate:** (1) a click on a dim chip makes it live here, while on a player's tab a chip only selects (glossary Live / Standby): is the difference clear, or should the card need a double-click too? (2) a bare **M** on the card means Mute for everyone (the glossary uses a small blue M on a chip for it, but a strip's M means Muted in this mix); (3) whether the counters need words; (4) More me as the only spelled label.

## Revision D (2026-12-17): AMP or DI, and effects

Mock-up only, nothing built: `Design/mockups/stage-fuller.html` (review bar: "Sam: Plugins, DI", "Mike: Plugins, AMP", "Sam: Input, DI"). Pictures at 2x, all looked at: `Design/mockups/img/di-sam-plugins.png`, `amp-mike-plugins.png`, `di-sam-input.png`, `di-band-cards.png`; `stage-fuller-mike-input.png` redone (step 2 now lists the effects).

The owner: how is a guitar's DI shown? Decided: "either the input page or the plugin page needs that as a selectable option which locks you out of an amp sim. I do think you should be able to add plugins like reverb or other effects to a DI input."

**Needs engine work.** Today an instrument has one plugin. An effects chain after it (and a DI mode that keeps the amp's state while bypassing it) is being planned by the architect; these screens are the target, not something to draw before the engine backs it.

### D1. The choice lives on Plugins, at the top of the chain

- **AMP | DI**, a two-way switch at the head of the chain column, for a guitar or bass on an input. Not shown for a microphone or other audio source (no amp slot: effects only) or for MIDI instruments (their plugin is the instrument).
- **AMP:** Input 1 › the amp slot (Neural Amp Modeler or another amp plugin, its preset under the name, tag AMP; right-click: another amp) › **Effects** › To the mixes.
- **DI:** the amp slot becomes a locked block, **DI · No amp · plain bass**, with a lock (hover: "No amp in DI. Switch to AMP for one."). The amp list is not offered anywhere while in DI.
- **Effects:** cards with a drag grip (reorder), the power light (off: kept, silent) and × (remove). **+ Add effect** opens a menu of effect plugins only (Reverb, Delay, Chorus, EQ, Compressor plugin...); in DI its last row is greyed, "Amps: switch to AMP".
- The selected card's plugin window fills the right side, with ← → presets and Open full size, as today.
- Switching AMP → DI keeps the amp and its settings: the line at the foot of the column reads "AMP brings back Neural Amp Modeler, as it was." (in AMP: "DI: no amp. The effects stay."); the switch's hover says the same. Not while recording.
- Page row: Plugins reads "DI · 2 effects"; the player tab reads "Bass · DI".

### D2. Input page

- Step 1: **Input 2** with a small **DI** tag in the field (hover: set on Plugins). Gain box starts **"Press INST on Input 2."** On the UMC1820 only Inputs 1 and 2 have INST, so the made-up band's bass moved to Input 2 (Mike's acoustic to Input 3). Open: where the interface's model is known and the input has no INST switch, say "Use Input 1 or 2: they have INST" (judgement; needs a table of interfaces, or leave it out).
- Step 2 is **Plugins**: "DI no amp", "Then Compressor, Reverb", Now, "Sound after the effects." (AMP: the amp, its preset, "Then Delay, Reverb".)
- Step 4: Wet "as heard, after the effects"; **Dry (DI)** "the plain bass, before the effects". The Dry copy is the same in both modes.

### D3. Band card

A tiny **DI** tag after the instrument's name on its live chip (hover: "DI: plain bass, no amp"). Nothing for AMP.

### D4. Proposed glossary wording (not yet in `docs/glossary.md`)

- **DI**: allowed as a short label only on the AMP | DI switch, the locked slot, and as a tag (chip, Input field, tab line, "Dry (DI)"). Meaning: a guitar or bass with no amp; effects may follow. Help: "DI: the guitar as it comes in, no amp. Effects go after it." Remove DI from Direct's avoid column for these places only.
- **Direct** stays the word for an instrument with nothing at all after it (DI and no effects, or a mic with no effects).
- **Dry** keeps its meaning (the plain copy a take keeps); "Dry (DI)" on a DI instrument says that copy is the same plain sound.

**For the beginner-advocate:** is "DI" clear to a beginner with the help line, or should the switch read AMP | NO AMP; does the lock read as "not allowed" or "broken"; is "Press INST" enough without a picture of the switch.

## Revision E (2026-12-17): few words

The owner on Revisions C-D: "Can we mock up the cards and player tabs to have as few words as possible while having everything be immediately obvious what it is. If that means drawing simple versions of signal chains, fine." Mock-up only, nothing built: `Design/mockups/simple.html` (review bar: screen, window size, six players). Pictures at 2x, all looked at: `Design/mockups/img/simple-mike-amp.png`, `simple-sam-input.png`, `simple-mike-headphones.png`, `simple-band-4.png`, `simple-band-6.png` (1440 x 900), `simple-band-1240x760.png` (six players).

### E1. A player's tab is its signal chain

- Under the name and instrument chips, one drawn chain for the selected instrument, left to right: **IN 1** (socket icon, input meter with its aim band, clip light) → **AMP** (amp icon, plugin name) or **DI** (DI-box icon, lock) → one small block per effect (icon and one word: Delay, Reverb, Compressor) and a dashed **+** → a round **mute** node (Mute for everyone: blue when on, the lines after it turn blue and dashed) → a fork to **MAIN MIX** (speaker, the instrument's Main mix level, knob) and **HEADPHONES** (the instrument's level in the player's own mix, knob).
- The chain replaces the Input / Plugins / Mix / Output icon row and the numbered step panels. Decided because the chain *is* the order of those pages, drawn once; four page names plus a chain would say it twice. The page row's Mute for everyone switch and In the Main mix knob move into the chain (one home each).
- A click on a block shows its detail in the panel under the chain, with a notch pointing at the chosen block: **amp/effect**: AMP | DI switch, plugin name, preset ← → and list, on/bypass, open full size, the plugin's window; **input**: the input choice (In 2), a wide meter with an AIM bracket and the CLIP light, and a drawing of the interface's input (socket 2, INST lit, a Gain knob with a red turn-down arrow when clipped); **headphones**: the player's mix strips (icon, player name, fader, meter, value, M = Muted in this mix), the Song strip, and the player's own column: headphone volume (Mix level) with meter, More me (icon + knob), click, OUT 3-4. **Main mix** opens the instrument's Main mix level and pan (not drawn).
- Status only where something is wrong, under the block it concerns: CLIPPED under IN 2, MUTED under the node. Nothing when all is well.
- Standby instrument: a dim chip with a **▶ Live** pill (makes it live; the chip itself still only selects).
  - Changed 2026-12-17 (owner: "does clicking live make it live or does having live mean it is live?"): the standby chip's button reads **Use this**, outlined; the live chip, when another is on standby, carries a green dot and **LIVE**, a state that cannot be pressed. Band cards the same.

### E2. Band cards use the same drawing

Per card: player colour, icon and name; status (dot + one or two words) only when something is wrong; per live instrument a mini chain (name; socket + number + meter + clip light, or MIDI → amp icon / **DI** / instrument-plugin icon / dashed orange **?** for no plugin / nothing for direct → speaker and headphones icons, the headphones crossed in orange when none are chosen); standby instruments as a dim row with **Use this** (the live one beside it marked **LIVE**); one big **Mute** (mutes all the player's live instruments for everyone; blue **Muted**); the headphone fader with its meter and dB; More me as an icon over a knob; the click as a metronome button. Four across fill 1440 x 900; six fit across 1440 x 900 and 1240 x 760.

### E3. Moved behind a click or "Advanced" (top right of a player's tab)

Behind a block's click: preset list, bypass, open full size, the plugin window; the input choice and the gain drawing; the mix strips, More me, click and output on the headphones block. Behind **Advanced**: pan (Main mix and each strip), Hears through details, the interface drawing with every output, what a take keeps (wet, dry, MIDI), the last 30 seconds strip, gain help sentences, Copy mix from, MIDI monitor and the last hits, Kit module's own sound. Gone from the screen, kept as hover tips: every help sentence, the step numbers, the page names and captions, Ear protection's label (the orange held line on the meter stays).

### E4. Backed by

Today's engine: `inputLevel`, `inputClipped`, `muted` (`setMuted`, per instrument; the card's Mute calls it for each live instrument), the Main mix level, `sends[id].db` and `muted` per mix, `mixLevelDb`, `mixMeter`, `mixTooLoud`, More me, `setMixClick`, `mixOutput`, `chooseLive`, `needs::of`, the plugin and its presets. **Planned (Revision D, architect):** the effects blocks, the + after them, the AMP | DI switch and DI keeping the amp's state. Effect icons come from the plugin's VST3/AU category (Fx|Delay, Fx|Reverb, Fx|Dynamics); a plugin with no known category gets a plain plugin icon and its own name.

### E5. Glossary proposals (not yet in `docs/glossary.md`)

- **Mute** on a Band card (alone, with the mute icon) = Mute for everyone, of that player's live instruments; the glossary lists "Mute (alone)" as a word to avoid. Proposed: allow it on the card and on the chain's mute node (icon only, hover "Mute for everyone (M)"), as the phone's dock already says "Mute me".
- **Headphones** as the block's label for the instrument's level in the player's own mix; **Live** on the ▶ pill for Make live.

### For the beginner-advocate

(1) Is the chain read as "where my sound goes" with no words, and is a click on a block found? (2) The mute node in the middle of the chain: found, and understood as "nobody hears it"? (3) The headphones block shows this instrument's level in my mix, while the headphones' overall volume is inside it: confusing? (4) Mute on the card mutes all of Ana's live instruments at once: right for a quick card? (5) Are the AIM bracket and the turn-down arrow enough without "Play your loudest" on screen?

### Revision E2: output in the Headphones block (2026-12-17)

The owner: "the output selection should be where headphones is"; then: a small label naming it as the player's output, and the word Input on the input block. No separate OUT blocks after the fork. (Not to be confused with section E2 above, the Band cards.)

- **Headphones block = the player's output.** Small label **MIKE'S OUTPUT** (player colour) at its top; headphones icon; **HEADPHONES** and the player's headphone level (the same number as the fader below, -4.0 dB; it no longer shows the instrument's level in the mix); a socket icon with the pair it plays from (**3-4**). Problems as a dot + one word under the pair: **Missing** (pair unavailable, interface unplugged; the pair struck through), **Shared** (another player on the same pair), **Off** (none chosen; crossed headphones in orange). Review bar: "Mike's output".
- **Click it**: one panel. Across the top, a drawing of the interface's output sockets (generic), each pair labelled by who is on it: Speakers 1-2, Mike 3-4 (ringed, green tick), Sam 5-6, Yash 7-8, Free 9-10 (dashed), Off. Click a pair to choose. Below it the mix strips, headphone fader, More me and click, compact; the old "OUT 3-4" line is gone. At 1240 x 760 the socket strip shrinks (numbers beside the sockets).
- **Main mix block**: small label **SPEAKERS OUTPUT**, the instrument's Main mix level, and **1-2** read-only (hover: the speakers are set on the Main mix tab). Its knob went; the number is dragged.
- **Input block**: small label **INPUT** at its top, the socket icon and the number (the "IN" before the number went: said once).
- **Interface unplugged** (`simple-output-missing.png`): Input, Main mix and Headphones all show **Missing** (Input added: an unplugged interface takes the inputs too); Mike's pair in the socket strip is dashed orange "Missing", the rest dimmed; the footer reads MacBook speakers.
- **Band cards**: a small **OUTPUT** label over the headphone fader, the headphones icon and the socket pair (3-4); Ana's crossed orange headphones, no pair.
- Fixes: the mute node shows a plain speaker when not muted (crossed and blue only when muted); mix strips named by instrument (Electric, Acoustic, Bass, Drums, Keys, Mic, Song) in the player's colour; **MORE ME** under its icon; the DI block shows a small plain waveform and "plain bass".
- Pictures, all looked at: `simple-mike-amp.png`, `simple-sam-input.png`, `simple-mike-headphones.png`, `simple-band-4.png`, `simple-band-6.png`, `simple-band-1240x760.png`, `simple-output-missing.png`; the headphones panel also checked at 1240 x 760 (picture not kept).
- Backed by today's engine: `mixOutput` (a pair or off), `mixLevelDb`, the device's output count. **Not yet in the engine:** "Shared" and "Missing" as states the screen can read (two mixes on one pair gives no warning today; a pair gone with the interface). Glossary proposal: **Output** as a visible word (the sockets a player's headphones or the speakers play from); "Speakers output" for the Main mix's sockets.
- For the beginner-advocate: is "Mike's output" read as "where Mike's headphones plug in", not "Mike is out"? Is a click on the block found as the way to change sockets?

## Revision F: chain down the left (2026-12-17)

The owner on the built Stage: "I don't like that the amp sims are no longer full screen in the app"; then: "Can we do the chain down the left hand side and have a window to the right for all of the things that currently go below?" Mock-up only, nothing built: `Design/mockups/chain-left.html` (review bar: screen, window size, Mike's output state). Pictures at 2x, all looked at: `Design/mockups/img/chainleft-mike-amp.png`, `chainleft-mike-input.png`, `chainleft-mike-output.png`, `chainleft-sam-di.png` (Sam's DI, Compressor chosen), `chainleft-mike-amp-1240x760.png`; Mike's output also checked at 1240 x 760 (picture not kept).

- **Left column** (236 pt; 220 below 1400 wide), top to bottom with arrows: **INPUT** (socket, number, a thin live meter with its aim band, clip light; Clipped / Missing beside the label) → **AMP** (icon, plugin name) or **DI** (DI box, "plain bass", lock) → one row per effect (icon, word) → dashed **+** → the mute node → a fork down a spine into **SPEAKERS OUTPUT** (level, 1-2) and **NAME'S OUTPUT** (headphones, level, the pair; Off / Missing / Shared beside the label). Everything Revision E2 put in the blocks stays; only the direction changed.
- **Right: one window** filling the rest of the width and height. The chosen block is joined to it like a tab (same surface, white edge on its left), so there is no notch to aim.
  - **AMP**: the thin AMP | DI, plugin, preset, on, full-size bar, then the plugin's own window. At 1440 x 900 the window is about 560 pt of 900 tall (was about 300 in the build); at 1240 x 760 about 450 of 760 (was about 250).
  - **Effect**: its window, with preset, **On** switch (off: kept, silent) and **Remove**.
  - **DI**: AMP | DI with "No amp" and the lock; the panel otherwise says DI, plain bass.
  - **Input**: the interface's input sockets in a strip, each labelled by the instrument on it (Electric, Bass, Acoustic dim on standby, Mic, Free), the wide meter with AIM and CLIP, the front-panel drawing with INST and Gain (turn-down arrow only when clipped). Same picker as the output sockets, so both read the same way.
  - **Output**: unchanged from E2 (socket strip, strips by instrument, headphone fader, More me, click), now with the full height.
- Unchanged: top bar, player tabs, name and instrument chips, Advanced, the Band tab.
- Backed by: as Revision E/E2. Choosing an input from a strip of sockets is `Engine` input choice as today; a socket's "who is on it" label reads the band's instruments. Effects, DI and Remove are still the planned chain (Revision D).
- For the beginner-advocate: does the column still read as "where my sound goes" top to bottom? Is the joined tab found as "this block is what's on the right"? Is a spine fork into two outputs as clear as the left-to-right fork was?

### Revision F2: the effect chooser in the window (2026-12-18)

The owner: "clicking the + for another plugin make a plugin list in a very strange spot. When you click the + let's do that plugin addition in the plugin window itself in a more stylized manner". Built (no separate mock-up, owner-approved small change): `StageTabs::ChooserPage`, `Tests/effect_chooser.py`. Pictures, looked at: `Design/build/effect-chooser/01-chooser-from-plus-*.png`, `02-right-after-a-choice-*.png`, `03-the-effect-loaded-*.png`, `04-chooser-as-change-*.png` (1440x900 and 1240x760).

- **+** (and an effect's **Change...**) no longer pops a menu at the +. The window at the right shows the chooser in place of what it showed; the chain shows **+** as the chosen block ("ADD AN EFFECT", joined to the window like a tab), or the effect being changed.
- **The bar:** the + icon (or the effect's icon) and "Add an effect after the amp" ("...after the input" in DI) or "Change *Reverb* to"; at the right a **Search** field (it has the keyboard when the chooser opens; it matches name, maker and kind) and **Cancel** (Escape).
- **The well:** a grid of tiles, at least 230 pt wide each (4 across at 1440, 3 at 1240). A tile: the kind's icon in a dark badge, the name, the maker in grey; **IN USE** (the one being changed: outlined white; choosing it again changes nothing) or **IN THE CHAIN** (already on this instrument). Grouped by kind in the order the sound usually goes, each with a small heading: **Drive, Compressor, EQ and filter, Delay, Reverb, Other effects** (the kind is read from the plugin's name and category, as the chain's icons are). One kind only: no heading.
- **Keyboard:** typing searches and lights the first tile; Up and Down move by row (across sections), Left and Right by tile while the search is empty; Return chooses the lit tile (or the only one); Escape cancels.
- **A tile chosen:** the chooser goes at once and the new effect's window shows **Loading *name*...** in its place; the plugin is made 60 ms later (`Engine::addEffect`, `startEffectLoad (byHand)`, as `assignPlugin` since 0b21979), so that state is drawn before a VST3 holds the message thread. **Load it again** and a phone's add start the same way; a band or scene put back loads at once.
- **Cancel:** Escape, Cancel, or a click on another block (or tab, or instrument) brings back what was shown.
- **Unchanged rules:** not while recording (the chooser closes if a take starts, "Not while recording: effects are added and changed between takes."), at most four, "No effect plugins are installed" (with **Look for new plugins**, `Engine::startScan`) when there are none, "No effect by that name" for a search with no match. Only `Engine::effectChoicesFor` is offered.
- For the beginner-advocate: are the kind headings (Drive, Compressor, EQ and filter...) the words a beginner looks for? Is "IN THE CHAIN" clear on a tile? Is "Change *Reverb* to" clear as a title?

## Revision G1: the Band card's bottom section in a short window (2026-12-18)

The owner: "the 'more me' knobs on the cards aren't resizing enough causing more me to get covered by the knob when making the window smaller". At the window's smallest (1240 x 660) the section under Mute was about 134 pt: the More me knob got no height (only "0.0 dB" under the words) and the fader's scale printed over itself. Built in `StageTabs::BandPage`'s card (`resized`, `paint`, `Fader`), no mock-up:

- **Stacked form** (unchanged look) when the section has room for a knob of at least 60 pt: OUTPUT with the headphones and pair over the fader | the More me icon, MORE ME, the knob with its dB, the click.
- **Compact form** below that: the More me icon sits beside MORE ME on OUTPUT's row, the knob and its dB fill the space, the click button is 34 pt; the headphones row is 24 pt and the fader's dB read-out smaller. The knob is larger than a squeezed stacked one would be (about 65 pt across at 1240 x 700, 50 at 1240 x 660).
- **Tight card:** when even the stacked section would be short, the card gives it 20 pt: head 64 (was 72), Mute 36 (was 42), gaps 8 (were 10). Every card is the same height, so Mute buttons and faders still line up across the band.
- **Fader scale:** 0 and -40 always, then -20, +6 and -10 only where each has room; a short fader drops the middle figures instead of overprinting them.
- Pictures (made-up band, all looked at): 1240 x 660 and 1240 x 700 compact; 1240 x 760, 1440 x 900 and 1920 x 1080 stacked. Not handled: a player with three or more live instruments at 1240 x 660 still leaves the section too little room (the tiles take it).
- For the beginner-advocate: is MORE ME beside its icon (rather than under it) still read as the knob's name?
