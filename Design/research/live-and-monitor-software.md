# Live hosts, monitor mixers, instrument plugins and beginner tools: what Live Room should learn from them

Research date: 2026-12-06. Scope: everything except the big DAWs' arrange and mixer conventions (covered by a separate report). This informs the Stage tab, the Mixer tab, the phone remote and the beginner experience.

## How to read this

Each claim carries a marker:

- **[V]** Confirmed this session from a manual, vendor page, store listing or published review. The source is in the list at the end.
- **[U]** Not confirmed this session. It comes from general product knowledge, or the page I tried refused the fetch. Treat it as a lead to check, not a fact.

Vendor pages describe their own products favourably. Where the only source is the vendor, I say so.

Three things I could not get at all: Apple's body text for MainStage Perform mode (the page returned only its table of contents), the current Gig Performer 5 manual (404), and the Universal Audio Console layout article (403). Those sections lean on reviews and search summaries.

---

## 1. Live-performance plugin hosts

### Apple MainStage

- Three modes with separate jobs. Layout mode is where you arrange on-screen controls and assign hardware. Edit mode is where you audition, edit and organise sounds and map screen controls to parameters. Perform mode is for playing. [V]
- Apple's own wording for Perform mode is that it "maximizes computer performance and display space for easy viewing on stage". It can run full screen or in a window. [V]
- Layout mode deliberately locks out patch editing: you cannot select or edit individual patches there. Each mode removes the tools of the others. [V]
- Structure is concert, then sets, then patches. The Patch List sits at the left in Edit mode. Channel strips can live at patch level, set level or concert level, so a vocal reverb or a click can stay constant while patches change. [V]
- Mode switches are single shortcuts (Command-1 to Command-4). [V]
- Screen controls are on-screen objects that stand for hardware controls; they come as panel, shelf and grouped types and are edited in an inspector. [V]
- What Perform mode hides in detail (inspectors, Patch List, channel strips unless placed in the layout) is not confirmed. [U]

Take-away for Live Room: the three-way split is more than the app needs, but the principle holds. A surface for playing should physically lack the controls for building.

### Gig Performer

- A rig is built in the Wiring view: plugins and audio/MIDI blocks joined by draggable virtual cables. Sound On Sound calls it "conceptually only the place where you build your live rigs". [V]
- On stage you use Panels and Setlists views. Panels use a rack-unit look with widgets: knobs, sliders, buttons, switches, labels, LEDs and meters, each mapped to a plugin parameter. The reviewer's advice is to expose only the few parameters you need while playing, which gives a large, high-visibility layout. [V]
- A rackspace is one complete rig. Many are held in one file; only one is active but others stay loaded, so switching does not cut notes or effect tails. [V]
- Variations are saved states of one rackspace (bypass this pedal for the chorus). [V]
- Setlists view: an ordered list of songs, each optionally split into parts (intro, verse, chorus), each tied to a rackspace or variation. It shows the current song and what comes next. [V]
- A Global Rackspace holds what never changes: interface hookup, shared chains. [V]
- Reviewer criticisms worth avoiding: many floating windows, styling that differs between modes, and no mixer view at all, which means more setup work for levels. [V]
- "Predictive loading" and "Rig Manager" exist as named features but I could not confirm their behaviour. [U]

### Cantabile

- Live Mode is a second saved layout of the main window, toggled with one button or F5. The manual states it "has no other side effects" beyond appearance and layout. [V]
- By default Live Mode shows the monitor panel, controller bar, ticker bar and show notes, and hides the on-screen keyboard, media timeline and metronome panel. It has its own tab set: set list grid, show notes, song tab, background rack. [V]
- Set lists are ordered song files. Song states are what players call song parts. A background rack runs under every song for things that must always work. Set lists can be pre-loaded for fast switching. [V]

Take-away: Cantabile shows the cheapest workable version of perform versus edit. It is the same window with a remembered second layout, not a separate engine mode.

### Fender Studio Pro Show page (formerly PreSonus Studio One)

- Has a named Performance View, described in the manual as large, uncluttered and readable on a laptop on stage. [V]
- It shows: setlist menu, each player and their current patch, item title, a progress bar, a large time or bars counter, the name of the next item, transport, one Mute-all button, one All Notes Off button and a single combined output meter. [V]
- A view selector at the bottom centre switches between Controls, Patches, Sections and Lyrics. Controls view shows large colour-coded knobs, faders and buttons. [V]
- During playback it refuses risky actions: you cannot drag the progress bar or change setlist item, "which prevents accidental jumps". [V]
- Escape drops to the edit view without stopping the show, and you can return. [V]

This is the closest published model to what Stage should feel like when the band is playing: each player and their current patch, one panic control, one meter, and edit one keystroke away without stopping audio.

### Ableton Live used live

- Session View drops the timeline for a grid of clips; rows are scenes that launch together. [V]
- The file is a "Set". Performers typically prepare a stripped session specifically for the stage. [V]
- Live has no separate perform mode. Performers rely on hardware (Push, controllers) and on hiding panels. [U]

### Bidule-style modular hosts

- Plogue Bidule and similar are patch-cable environments with no built-in perform surface. I found no source this session. [U]
- The lesson, already visible in the Gig Performer review, is that a wiring graph is an excellent build tool and a poor thing to look at while playing.

### Pattern across hosts

| Host | Build surface | Play surface | Unit of recall | Order of recall |
|---|---|---|---|---|
| MainStage | Layout + Edit modes | Perform mode | Patch | Patch List, sets |
| Gig Performer | Wiring view | Panels / Setlist views | Rackspace + variation | Songs and song parts |
| Cantabile | Normal layout | Live Mode layout | Song + song state | Set list |
| Studio Pro Show | Show edit view | Performance View | Patch per player | Setlist items, sections |
| Ableton Live | Same window | Same window + hardware | Scene | Scene order |

Shared points:

1. Two levels of recall everywhere: a whole-rig preset, and a lighter state inside it (variation, song state, snapshot, section).
2. A list that shows where you are and what is next.
3. A constant layer that survives every switch (concert level, global rackspace, background rack).
4. Switching must not cut sound.
5. The play surface exposes a hand-picked few parameters, large.

---

## 2. Monitor mixing and interface control software

### RME TotalMix FX

- Default layout is three rows like an inline console: hardware inputs on top, software playback in the middle, hardware outputs at the bottom. A two-row view exists for small screens. [V]
- Submix view is the default and RME calls it the quickest way to understand the mixer. You click an output in the bottom row; it brightens, the other outputs dim, and the faders in the top two rows now show what feeds that output. [V]
- So the mental model is "pick the destination, then the faders are that destination's mix". [V]
- Channel naming, colour options, snapshots and layout presets exist but were not confirmed this session. [U]

### Universal Audio Console

- The cue system is three things: cue mix buses, cue sends and cue outputs. Every input and aux return carries level, pan and mute for each active cue bus. [V]
- Each cue shows as a coloured bar in the Sends row of the channel strip. A Sends Overview switch shows the send state of all visible channels at once. [V]
- Cue sends are pre-fader, so the engineer's main faders, mutes and solos do not disturb the players' headphones. Each headphone output chooses between following the main mix or its own cue. [V]
- The Monitor Column on the right holds monitor and cue output controls. [V]
- The console-like visual treatment (strip sections top to bottom, meter bridge) was not confirmed. [U]

### Focusrite Control 2

- The Mixer tab builds several independent mixes from hardware inputs and DAW playback, each with level, pan, mute, solo and mono/stereo. Mixes can be renamed, colour-coded and copied from one to another. A separate Routing tab decides which output plays which mix. [V]
- The phone app does not talk to the interface. It talks to the desktop software over the same Wi-Fi network. This is the same architecture as Live Room's phone page. [V]
- Focusrite markets it for exactly this use: each musician manages their own headphone mix from their phone. Vendor claim, no independent review found. [V for the claim]

### MOTU CueMix 5

- Purpose stated on the store listing: a separate monitor mix for each output. [V]
- User reviews are dominated by connection failures ("Waiting for device to connect"). [V]
- Layout details not confirmed. [U]

### PreSonus UC Surface and QMix-UC

- UC Surface has Mix Select buttons with activity meters. The fader beside them is the level of the selected mix; the fader on the far side is always the main mix. [V]
- Filter DCAs group channels (Drums, Guitars) under one fader and work independently per mix. Tapping a group expands it to show its member channels. [V]
- QMix-UC is the musician's phone app. Its headline control is the **Wheel of Me**: the player marks which channels are "Me", then one large wheel raises or lowers all of them against the rest of the band. [V]
- Portrait shows the wheel. Landscape shows the individual send faders and pans. Up to four channel groups keep large mixes manageable. [V]
- Access is granted from the mixer: the engineer gives each device permission and assigns it a mix. [V]
- Reviews (2.9 of 5 from 95 ratings) are a list of what goes wrong with phone mixers: must re-grant permission after the phone sleeps, lost mix assignment after updates, levels resetting mid-performance, landscape unavailable on some phones, heavy battery drain. [V]

### Behringer X32 / X-Air apps and P16

- X32-Q gives each musician a stereo monitor mix of all inputs through MCA faders, which are a few group controls that move many sends at once. [V]
- MX-Q groups inputs into four MCA wheels. A reviewer describes using it for "more me" requests without touching the main mix. [V]
- The console's Sends on Faders mode turns the main faders into send levels for the selected bus, and the desk remembers fader positions per bus. [V]
- Every channel has a colour LCD scribble strip showing a number, a short name and an icon. Names can be picked from a preset list, and there is a clip-art library of source icons. [V]
- P16-M personal mixer: 16 lit channel select buttons, then one set of knobs (volume, pan, EQ) acting on the selected channel, solo and mute, master section, 16 presets. [V]
- Group/link and output limiter on the P16-M were not confirmed. [U]

### Allen & Heath ME and Qu-You

- ME-1: 16 backlit assignable keys, 16 user presets, a small OLED naming the selected source and level, an ambient mic input, up to 40 sources over one cable. [V]
- Qu-You phone app: up to four groups of sources assigned to thumbwheel trim controls, plus master level and mute. It controls a single mix and passes no audio. Up to seven phones at once. [V]
- Users on the vendor forum asked for the surface to change colour or flash in sends-on-faders mode, because people forget they are editing a monitor mix and not the main mix. [V]

### Aviom

- A360: 36-channel mix engine, 16 channel buttons, a Dual Profile Channel that mirrors the player's most important channel to an easy-to-reach spot, One-Touch Ambience from a built-in mic, instant mix recall, settings saved to USB. [V]
- Per-channel tone and channel labelling details not confirmed. [U]

### Zoom LiveTrak L-12

- Five headphone outputs. Each has a switch: follow the master mix, or use its own mix. The own mix is built by pressing a Fader Mode button, which repurposes the same faders. [V]
- Faders are not motorised, so LEDs beside each fader show the stored position and a fader only takes over after you move it through that point. No jumps. [V]
- Sound On Sound: cue mixing with interface software is "almost never worth the trouble", which is why five real headphone mixes make the unit "an absolutely brilliant tool for bands". [V]
- Reviewer complaint: effects returns go only to the master, so players on their own mix lose their reverb. [V]

### Mixing Station (third-party, many consoles)

- Sends on Fader with custom layers so a monitor mix shows only the channels it needs. Has a personal monitoring mode limited to one mix bus for musicians, and a restricted access mode. Source is a community guide and store changelogs. [V, weak source]

### What every one of these shares

| Idea | Seen in |
|---|---|
| Pick whose mix first, then the same faders show that mix | TotalMix submix view, UC Surface Mix Select, X32 Sends on Faders, LiveTrak Fader Mode, Focusrite mixes |
| A clear visual change while you are in someone's mix | TotalMix brightens one output and dims the rest; A&H users asked for exactly this |
| "More me" as one big control | Wheel of Me, MCA wheels, Qu-You wheels, Aviom profile channel |
| A handful of groups instead of every channel | Filter DCAs, MCAs, four Qu-You groups, four QMix groups |
| Sends are independent of the engineer's main faders | UA pre-fader cue sends |
| Follow the main mix, or go custom | UA Mix/Cue source, LiveTrak per-output switch |
| Channel identity = colour + short name + icon | X32 scribble strips, Focusrite colour-coded mixes, Jamulus instrument icons |
| Copy one mix to another as a starting point | Focusrite |
| The musician's device is locked to one mix | QMix-UC permissions, Qu-You, Mixing Station personal mode |
| One-touch ambience or talkback so in-ear players are not isolated | Aviom, ME-1 |

---

## 3. Instrument plugin standalone UIs

### Neural DSP (including Tone King Imperial MkII and Darkglass)

- One layout template across the whole range. Guitar World notes Darkglass "follows a similar template to Neural's other plugins". [V]
- A row of section icons follows the signal path left to right: stompboxes, amplifier, cab sim, EQ, post effects. Clicking one shows that stage large. [V]
- A fixed top strip holds what applies to everything: input level, gate, transpose, mono/stereo, doubler, presets, output level. [V]
- A fixed bottom strip holds utility: audio settings (gear icon, standalone only), MIDI mapping, tuner, metronome and tap tempo (standalone only). [V]
- Style: photoreal amp and pedal faces inside a flat, dark, consistent frame. The realism is confined to the gear; the frame is plain. Based on product imagery, not a quoted source. [U]
- Tone King Imperial MkII X shipped with a redesigned interface in the current generation. [V]

### Superior Drummer 3 and EZdrummer 3

- SD3 top bar: four tabs, Drums, Grooves, Mixer, Tracker, plus library and preset menus and a memory meter. [V]
- Drums tab is the kit picture with a properties panel on the right for the selected drum (level, tuning and so on). Selecting on the picture drives the panel. [V]
- Grooves, Mixer and Tracker can be detached into floating windows; the whole interface scales. [V]
- Macro controls: banks of five, each one knob mapped to several parameters. [V]
- EZdrummer 3 is the reduced sibling: scalable, a grid editor reviewers call "dead-simple", and Bandmate, which suggests grooves from dropped audio. Users are split on Bandmate; some find manual search faster. [V]

### AmpliTube 5

- Redesign moved to a split screen: the gear you are editing above, the whole chain as a strip below. MusicTech scored it 9/10 and praised the resizable window. [V]
- Drag gear from a browser into the chain; drag it off-screen to delete. Series and parallel routing, wet-dry-wet. [V]

### Helix Native

- Flat by design. The Signal Flow panel shows two paths as rows of blocks, with splits for parallel paths. [V]
- An inspector shows the selected block's parameters, eight per page. [V]
- Up to eight snapshots per preset; block bypass is stored per snapshot. [V]
- A Focus View replaces the signal flow with a simplified editor. [V]

### Pattern across instrument plugins

1. The signal path is the navigation. Left to right, one icon or block per stage.
2. Select a stage, edit it in one consistent place.
3. Global input and output level live in a fixed strip that never moves.
4. Tuner and metronome are one click away in standalone, always in the same corner.
5. Skeuomorphism is spent on the object the player already knows (the amp face, the kit) and nowhere else.
6. Two-level recall again: preset, then snapshot or scene.

Implication for Stage: an instrument tile does not need to imitate the plugin. It needs to show the chain at a glance (input, plugin, level), and offer tuner, mute and scene without opening the plugin window.

---

## 4. Beginner-oriented music software

### GarageBand (Mac and iOS)

- iOS first launch goes straight to the Sound browser: pick an instrument and play. No empty project is ever shown first. [V]
- Mac: Quick Help shows short descriptions in yellow bubbles at the pointer by default. Hovering the Quick Help button overlays a description on each working area. It can be turned off. [V]
- Mac project chooser offers templates and recents. [V]
- Smart Instruments are marketed for people who have "never played a note". Vendor wording. [V for the claim]

### Logic Pro's simplified mode

- Through versions 10 and 11, Logic shipped with advanced features hidden behind "Enable Complete Features". Hidden items reportedly included the mixer, event list and detailed editors. A control bar button showed the current mode. Projects using advanced features still played in simple mode. [V]
- Berklee describes the simple mode as a transition for people coming from GarageBand. [V]
- Community posts say Logic Pro 12 removed the switch and always shows everything. I could not confirm this from Apple's release notes. [U]
- One user thread complains Logic asked "simplified or complete" on every launch. A mode question at startup is an irritation if it repeats. [V]

### BandLab

- Reviewers consistently call it usable by an absolute beginner, crediting presets. [V]
- A 2025 design critique praises the single red plus button as a focal point and the Create page for splitting creation into "track type" and "tools". It criticises the "open studio" button for floating off to the side and collapsing on scroll, and its icon for being unreadable. [V]
- Auto-save and one-tap mastering are core features. [U]

### Soundtrap

- Browser-based, built-in chat and video for collaboration, widely described as beginner-friendly. [V]
- One reviewer says the interface "feels like a toy". Beginner-friendly and professional-looking are separate achievements. [V]

### Spire Studio

- Three steps: New Song, Soundcheck, Record. Soundcheck listens for about ten seconds and sets the input level itself. Manual adjustment remains available. [V]
- The current app's Soundcheck also identifies voice versus instrument and shapes tone. [V]

Note on scope: Spire's level-setting is relevant. Its tone-shaping is not a recommendation for Live Room; automatic tones have already been ruled out for this project.

### Zoom LiveTrak and Tascam Model 12

- LiveTrak record-arm button states: unlit = hear input, red = recording, green = hear the recorded track. One button, three plain states. [V]
- With overdub off, every press of Record makes a new project, so nothing is ever recorded over by accident. [V]
- Files are always TRACK01, TRACK02; the reviewer says this confuses after many takes. [V]
- Two seconds of pre-record, markers, built-in metronome, talkback slated to tape. [V]
- Tascam Model 12: 12-track recording to SD card, click output with tap tempo, Bluetooth input for backing tracks. [V]
- Companion app details for either were not confirmed. [U]

### What beginner tools do

| Technique | Example |
|---|---|
| Never start on an empty screen | GarageBand iOS opens on the Sound browser |
| One obvious primary action | BandLab's plus; Spire's three hardware buttons |
| The app sets levels for you | Spire Soundcheck |
| Help is in place and can be turned off | GarageBand Quick Help |
| Hide depth, do not remove it | Logic simple mode still plays advanced projects |
| Make data loss impossible by default | LiveTrak new project per take |
| Three-state lights with plain meanings | LiveTrak rec/play button |

---

## 5. What makes audio software look professional, not like a generic dark dashboard

Sources here are thinner than I wanted. The Production Expert article and the MusicRadar designer round-up are solid. The UX Collective article and the Mycroft/Reiss/Stockman paper on mixing interface clutter both refused the fetch. Several principles below are therefore my synthesis from the products reviewed above and are marked [U] where no source states them.

### What the sources say

- Rotary knobs are awkward with a mouse; controls should suit the pointer. Linear drags are easier than circular ones. [V]
- Faders earn their place because they show relative levels at a glance. [V]
- Users must be able to hide information they do not need (FabFilter compact mode is the cited example). [V]
- Windows should be resizable; wildly inconsistent sizes between related windows are a named annoyance. [V]
- Meter ballistics matter: fast peak meters are useful, but slower averaged movement connects better to what is heard. Gain-reduction history plots are praised. [V]
- Unlit skeuomorphic buttons are hard to read. On/off must be obvious. [V]
- Busy, attention-seeking GUIs are criticised by name. [V]
- Designers quoted in 2025 report a return to simpler aesthetics, a move from hardware imitation to flat, and reduced cognitive load as the priority, because users no longer have time to learn every control. [V]
- A KVR poll respondent's summary: clarity, readability, simplicity, organisation; 2D or 3D matters much less. FabFilter is praised for blending both. [V, forum source]
- Good design "should steer users toward a result without endless tweaking" (Klevgrand). [V]

### Why the current look reads as generic, and what pro audio does instead

| Generic dark dashboard | Professional audio convention | Status |
|---|---|---|
| Everything in a rounded card with generous padding | Strips and rows butted together, separated by hairlines; density is the point | [U] synthesis; consistent with TotalMix, UA Console, X32 |
| Pill buttons | Small square or slightly rounded latching buttons that look lit when on (M, S, record arm) | [U] |
| One accent colour used for decoration | Colour reserved for meaning: red = record/clip, yellow or amber = solo/caution, green = signal/OK, plus one identity colour per channel | [V] for LiveTrak red/green and Jamulus green/yellow/red; rest [U] |
| Uppercase letter-spaced captions | Short mixed-case names in a scribble strip; numbers in a tabular (fixed-width digit) face with units | [V] scribble strip content; typography [U] |
| Progress-bar style level indicators | Segmented or gradient meters with a peak-hold line, a clip latch and a dB scale | [V] LiveTrak 12-segment meters beside faders; rest [U] |
| Sliders with a round thumb | Fader with a cap, a scale beside it, a unity mark at 0 dB and a numeric readout beneath | [U] |
| Identity carried by a title in the card | Colour bar + icon + name, repeated identically wherever the channel appears | [V] X32 scribble strips |
| Large radii | 0 to 3 px | [U] |
| Empty space as "premium" | Information per square centimetre as "premium", with the option to collapse sections | [V] hide-what-you-do-not-need principle |

### Principles to adopt

1. **Colour means state or identity, never decoration.** If orange stays, give it one job (for example "selected" or "this is your own channel") and take it off everything else.
2. **Replace cards with strips.** A band member is a group of adjacent channel strips under one header, not a floating card.
3. **Every level control has a number.** dB beneath the fader, editable by typing. Double-click resets to unity.
4. **Meters look like meters.** Scale, peak hold, a clip indicator that stays lit until clicked. Calm ballistics by default.
5. **Lit versus unlit.** A mute button that is on must be unmistakable from across the room: filled, bright, coloured. Off is an outline.
6. **Mixed-case names, tabular numerals.** Drop the letter-spaced uppercase captions. They are the single strongest "template" tell in the current design.
7. **Hardware metaphor only where the musician already owns the hardware idea.** Scribble strip, fader, LED, record light. Not wood panels or screws.
8. **Density with an escape hatch.** Dense by default on desktop, with collapsible sections and a larger "performance" scale.
9. **Drag vertically.** Any knob should respond to vertical drag and scroll wheel, show its value while moving, and reset on double-click.
10. **Resizable and scalable.** Whole-interface scale factor, as SD3, EZdrummer and AmpliTube all now provide. [V]

---

## 6. Rehearsal and band-specific tools

### Jamulus

- The main window is "your local mix": one fader per connected musician, including yourself. The manual's sentence is the whole concept: the faders "adjust the level of what you hear without affecting what others hear". [V]
- Each strip shows name, instrument icon and country flag from the player's profile; skill level tints the name tag. [V]
- Per strip: level meter, pan, mute, solo, and a group button (up to 8 groups; grouped faders move together). [V]
- A small icon above a strip tells you that musician cannot hear you. [V]
- "Mute Myself" (stop sending) is kept visually separate from muting your own strip (stop hearing yourself). [V]
- Status lights for delay and jitter use green, yellow, red. [V]
- When the server records, a notice appears above the mixer. [V]

### SonoBus

- Can record the whole session, with multitrack options and separate files for your own inputs. Whether each remote user lands on a separate track was not confirmed. [V partial]

### JamKazam

- Has session recording with named, dated recordings and a choice of recording the mix only. [V]
- Personal mix versus master mix distinction, and backing-track playback, not confirmed; the features page returned no text. [U]

### Hardware band recorders

- Covered in section 4: LiveTrak and Model 12 are the reference for "record the rehearsal". The pattern is one record button, every input to its own track, a new take each time, markers, pre-record.

### Gap in the market

I found no software built specifically for "record the rehearsal, then listen back together in the room". Network jamming tools record as a side feature; hardware recorders record well but playback is basic. No source claims this space. [U, absence of evidence]

What listen-back seems to need, assembled from the above:

1. One record control for the whole room; all inputs captured to separate tracks without arming.
2. Each press is a new take, named by date and time and optionally by song.
3. Markers dropped live with one tap, from any phone ("good one", "start again").
4. Pre-record buffer, so the take that started before anyone pressed the button is not lost.
5. Playback through each player's existing monitor mix, so listening back needs no setup.
6. A take list with length, date and markers, playable from the phone.

Live Room already distinguishes wet tracks (as heard after plugins) and dry tracks (raw input). Listen-back should default to wet, since that is what the band heard.

---

## Synthesis

### (a) Patterns musicians already understand from monitor-mix tools

1. **Choose the mix, then mix.** One selector says whose headphones you are editing. The faders then mean that mix.
2. **The surface changes colour when you are in someone's mix.** TotalMix dims everything else. A&H users asked for flashing. People forget otherwise.
3. **"More me".** One large control that raises my own channels against everyone else.
4. **Groups before channels.** Drums, guitars, vocals as single faders that expand on demand.
5. **Follow the main mix or go custom**, as a per-player switch.
6. **Sends are independent.** Changing the room or main mix does not change my ears.
7. **Channel identity is colour + icon + short name** and it is the same everywhere.
8. **Copy a mix** as the starting point for another player.
9. **A phone is locked to one mix.** A player cannot wreck someone else's ears by accident.
10. **A matrix is the engineer's view, not the musician's.** No personal-mix product reviewed shows a musician a send matrix. They show one column of it as faders.

Point 10 matters most for the Mixer tab. The matrix of sends is a valid overview for the person at the Mac, but the primary editing view should be "select a player, see their mix as a row of faders", with the matrix as an alternative view.

### (b) How the best tools separate a calm perform surface from a deep edit surface

1. **A named mode with a single key.** Cantabile F5, MainStage Command-number, Studio Pro Escape.
2. **Switching modes never interrupts audio.** Cantabile states it has no side effects. Studio Pro edits mid-show.
3. **The perform surface removes tools; it does not grey them out.** MainStage's modes each drop the others' controls.
4. **Perform shows a curated few parameters, large.** Gig Performer widgets, Studio Pro Controls view.
5. **Perform shows now and next.** Current song or scene, and the following one.
6. **Perform blocks destructive actions.** Studio Pro refuses jumps during playback.
7. **One panic control and one overall meter are always visible.**
8. **A constant layer survives switching.** Global rackspace, background rack, concert-level strips.
9. **Two levels of recall.** Preset and scene, song and part.
10. **The build surface can be as technical as it likes** (wiring graphs), because nobody has to read it mid-song.

For Live Room this suggests: Stage is the perform surface by default and stays calm. Editing an instrument (input, plugin, routing) opens in an inspector or drill-in that can be closed again, and a lock control prevents accidental changes while playing.

### (c) Ranked UX gaps a rehearsal-room app commonly has

Ranked by how much each hurts a real rehearsal. These are common gaps relative to the products above, not an audit of the current build; each should be checked against the app.

1. **No "more me" control.** The player must find and move several sends to hear themselves better.
2. **Send matrix as the main monitor view.** Powerful, unreadable for a guitarist, and unlike any personal-mix product.
3. **No unmistakable "whose mix am I editing" state.** The classic sends-on-faders error.
4. **Weak channel identity.** Name only, or colour used differently on each tab and on the phone.
5. **Meters that are bars, not meters.** No scale, peak hold or latched clip light, so nobody can tell whether an input is too hot.
6. **No numeric readouts or reset-to-unity.** Levels cannot be communicated ("put me at minus six") or undone.
7. **No calm perform state or lock.** Setup controls sit beside play controls and get hit mid-song.
8. **No guided input setup.** No "play for ten seconds and I will set your gain" step, no signal-present light at the point of choosing an input.
9. **Empty states that explain nothing.** A new band sees blank tiles, not "add your first player".
10. **No one-button rehearsal record with automatic takes.** Recording needs arming, naming or a trip to the DAW tab.
11. **No easy listen-back.** Takes cannot be played to everyone's headphones from the phone.
12. **Phone reconnect is fragile.** Sleep or a Wi-Fi blip loses the session or the player's identity. This is the top complaint about QMix-UC.
13. **No groups in personal mixes.** Twelve drum channels as twelve faders on a phone.
14. **No scene list showing now and next.** Presets exist but not in rehearsal order.
15. **No copy-mix or "start from the main mix".** Every player builds from silence.
16. **No panic or mute-all, and no always-visible tuner.**
17. **No talkback or ambience path** for players on closed headphones or in-ears.
18. **No interface scale or large-type mode** for a laptop two metres away on an amp.
19. **Monitor mixes lack the reverb or effects the main mix has.** The LiveTrak criticism.
20. **Plugin windows float unmanaged.** The Gig Performer criticism; no consistent place where "the instrument's editor" lives.

### (d) Shared across Stage, Mixer and Studio versus unique to each

**Share everywhere (one component, one data source):**

- **Channel identity block:** colour bar, icon, short name, owner (which band member). Identical on all three tabs and on the phone.
- **Meter:** same scale, colours, ballistics, peak hold and clip latch.
- **Mute / solo / record-arm buttons:** same shape, letters, lit colours, position order.
- **Fader and knob behaviour:** drag direction, fine-adjust modifier, double-click reset, type-in value, dB formatting.
- **Colour semantics:** red, amber, green, and the one "selected" accent.
- **Typography and numerals.**
- **Global strip:** transport or record state, master level and limiter activity, CPU or audio health, tuner, panic. Always in the same place.
- **Selection:** selecting a channel on one tab selects it on the others.
- **Scene / preset naming:** one vocabulary. Pick "scene" or "preset" and use it everywhere.

**Unique to Stage (perform, per person):**

- Organised by band member, not by channel number.
- Large tiles readable at distance; current scene and next scene.
- Instrument chain summary (input, plugin, level) and quick actions: mute, tuner, scene change, open plugin.
- Lock against edits. Setup lives in a drill-in, not on the tile face.

**Unique to Mixer (hear, per destination):**

- Organised by destination: pick a player's mix or the main mix.
- Fader row for the selected mix, with groups, "more me" and copy-mix.
- Matrix as a secondary overview.
- Master and limiter section, clearly separate from personal mixes.
- Strong "you are editing X's mix" colouring.

**Unique to Studio (capture and edit, per time):**

- Organised by timeline. Takes, regions, editing tools.
- Density and conventions follow the DAW report; only the shared identity, meter and button components carry over.
- The simple rehearsal record and take list should be reachable without entering Studio. Studio is where you go to edit a take, not to make one.

### (e) Phone remote design principles

1. **One job per screen.** My Mix, My Tone, My Kit, and Takes if recording is exposed. Bottom tab bar, no nested menus.
2. **The first screen is "more me".** One large control for my level against the band, plus overall volume. Most players will never need more.
3. **Second level is groups, third is channels.** Four to six group faders; tap a group to expand it. Follows QMix-UC, Qu-You and Filter DCAs.
4. **Portrait first.** QMix-UC's landscape-only fader view failed on some phones and locked people out of features. Everything must work in portrait; landscape may add fader length.
5. **Thumb reach.** Primary controls in the lower half; navigation at the bottom; nothing essential in the top corners. About half of observed phone use is one-handed (Hoober, via secondary sources). [V secondary]
6. **Targets at least 44 pt (Apple) or 48 dp (Material); larger for anything touched while holding an instrument.** [V]
7. **Faders are tall, with relative drag.** Touching the track must not jump the level; the thumb moves the value from where it is. Show the dB value in large type while dragging. The LiveTrak "no jump" rule applied to touch. [V for the rule; touch application U]
8. **The phone is bound to one player.** Their name and colour stay on screen. Changing identity takes a deliberate action.
9. **Reconnect silently.** Survive sleep and Wi-Fi drops, restore the same player and screen, and never reset levels on reconnect. Show a plain connection light with green, amber, red.
10. **Levels live on the Mac, not the phone.** The phone displays state; it never pushes stale values on reconnect. This addresses the QMix "levels reset mid-performance" review.
11. **Dark, high-contrast, large type.** Readable on a music stand in a dim room. Keep the screen awake while the page is open, and say so, since battery drain is a known complaint.
12. **Same identity as the desktop.** The colour and icon for the bass on the Mac are the colour and icon for the bass on the phone.
13. **Undo for every change** and a "reset my mix to the main mix" action, so experimenting is safe.
14. **No setup on the phone.** Input choice, plugin loading and routing stay on the Mac. The phone is a perform surface.
15. **Always-reachable mute-me and tuner.**

---

## Open questions to verify before design decisions rest on them

- What MainStage Perform mode hides, exactly. Check on a Mac with MainStage installed.
- Gig Performer 5 Panels view and predictive loading; the current manual was unreachable.
- UA Console's visual layout and colour use; screenshots needed.
- Whether Logic Pro 12 really removed simplified mode. If Apple dropped it, that is evidence against a global beginner/expert switch and in favour of progressive disclosure per panel.
- Typography and radius conventions in section 5 are my synthesis; the other researcher's DAW report may confirm or correct them with measurements.
- The Mycroft, Reiss and Stockman paper on visual clutter in mixing interfaces (dhi.ac.uk) is directly relevant to matrix-versus-strip and should be read by hand.

---

## Sources

Live hosts
- Apple, MainStage User Guide, interface overview: https://support.apple.com/en-au/guide/mainstage/mstg17d3eba4/mac
- Apple, MainStage User Guide, Layout mode: https://support.apple.com/en-mt/guide/mainstage/mstg5aae5839/mac
- Apple, MainStage User Guide, Perform mode (body not retrieved): https://support.apple.com/en-am/guide/mainstage/mstg83736df9/mac
- Apple, MainStage User Guide, workflow: https://support.apple.com/en-bh/guide/mainstage/mstg77636284/mac
- Sound On Sound, Gig Performer 4 review: https://www.soundonsound.com/reviews/gig-performer-4
- Cantabile, Live Mode guide: https://www.cantabilesoftware.com/guides/liveMode
- Cantabile, Set Lists and States guides: https://cantabilesoftware.com/guides/setLists , https://www.cantabilesoftware.com/guides/states
- Fender Studio Pro manual, Performance View: https://fenderstudiopromanual.fender.com/en/Content/Show_Topics/Show_Perform.htm
- Ableton, Session View manual: https://www.ableton.com/en/live-manual/12/session-view/
- Sound On Sound, Ableton Live Session and Arrangement views: https://www.soundonsound.com/techniques/ableton-live-session-arrangement-views

Monitor mixing
- RME, TotalMix user interface: https://docs.rme-audio.de/aoxd/810-1c_totalmix_user_interface/
- Universal Audio, Setting up Cue Mixes in Console: https://help.uaudio.com/hc/en-us/articles/360046998992-Setting-up-Cue-Mixes-in-Console-and-Your-DAW
- Universal Audio, Monitor Column (fetch refused): https://help.uaudio.com/hc/en-us/articles/25351900668564
- Focusrite Control 2: https://focusrite.com/software/focusrite-control-2
- Mix, Focusrite Control 2 sidebar: https://www.mixonline.com/technology/reviews/others/sidebar-focusrite-control-2-software
- MOTU CueMix 5, App Store: https://apps.apple.com/us/app/cuemix-5/id1517431570
- PreSonus QMix-UC, App Store listing and reviews: https://apps.apple.com/us/app/id703208043
- PreSonus UC Surface reference manual: https://www.ccisolutions.com/StoreFront/jsp/pdf/PRE-UC_Surface_userGuide.pdf
- Behringer X32-Q, App Store: https://apps.apple.com/us/app/id587363794
- Behringer X32 manual (scribble strips, sends on faders): https://www.manualslib.com/manual/1231581/Behringer-X32.html?page=4
- Midas M32 manual, scribble strip: https://www.manualslib.com/manual/819691/Midas-M32.html?page=37
- Behringer P16-M product page: https://www.behringer.com/products/0609-AAB
- Allen & Heath, What is Qu-You (fetch refused; details via search summary): https://support.allen-heath.com/hc/en-gb/articles/4402946307089-Qu-What-is-Qu-You
- ProSoundWeb, Qu-You announcement: https://www.prosoundweb.com/allen-heath-adds-wireless-personal-monitoring-via-new-app-for-qu-series-mixers/
- Allen & Heath, Personal Monitoring Solutions: https://www.allen-heath.com/content/uploads/2023/06/Personal-Monitoring-Solutions.pdf
- Allen & Heath, ME-1 datasheet: https://www.allen-heath.com/content/uploads/2023/06/ME-1-Datasheet-WEB.pdf
- Allen & Heath forum, sends-on-faders flashing request: https://community.allen-heath.com/forums/topic/make-lr-mix-select-flash-when-using-sends-on-faders
- Aviom A360 manual: https://www.manualslib.com/manual/791551/Aviom-A360.html
- Live Design, Aviom A360 closer look: https://www.livedesignonline.com/sound/closer-look-aviom-a360-personal-mixer
- Sound On Sound, Zoom LiveTrak L-12 review: https://www.soundonsound.com/reviews/zoom-livetrak-l12
- Mixing Station guide: https://artsvictoria.ca/article/6049/view

Instrument plugins
- Neural DSP, plugin quick start guide: https://neuraldsp.com/getting-started/plugin-quick-start-guide
- Guitar World, Darkglass Ultimate review: https://www.guitarworld.com/gear/plugins-apps/neural-dsp-darkglass-ultimate-review
- Mixdown, Tone King Imperial MkII X: https://mixdownmag.com.au/news/neural-dsp-unveils-tone-king-imperial-mkii-x-with-new-creative-tools-and-a-redesigned-interface/
- Sound On Sound, Superior Drummer 3 review: https://www.soundonsound.com/reviews/toontrack-superior-drummer-3
- Sound On Sound, EZdrummer 3 review: https://www.soundonsound.com/reviews/toontrack-ezdrummer-3
- MusicTech, AmpliTube 5 review: https://musictech.com/reviews/plug-ins/ik-multimedia-amplitube-5-review/
- Sound On Sound, AmpliTube 5 review: https://www.soundonsound.com/reviews/ik-multimedia-amplitube-5
- Line 6, Helix Stadium Native manual: https://manuals.line6.com/helix-stadium-native/live/the-plugin-window

Beginner tools
- Apple, GarageBand for iPhone guide: https://support.apple.com/guide/garageband-iphone/chsff8c943/ios
- Apple, GarageBand for Mac guide: https://support.apple.com/guide/garageband/gbndd0893c9b/mac
- Apple, Logic Pro advanced settings: https://support.apple.com/guide/logicpro/lgcp5cbf192f/mac
- Berklee Online, Complete Features in Logic: https://online.berklee.edu/help/en_US/logic/1617594-how-to-turn-on-complete-features-in-logic-pro
- Apple Communities, Logic 12 and Complete Features: https://discussions.apple.com/thread/256269832
- Pratt IXD, BandLab mobile design critique: https://ixd.prattsi.org/2025/09/design-critique-bandlab-music-making-studio-mobile/
- Capterra, BandLab reviews: https://www.capterra.com/p/10004016/BandLab/reviews
- G2, Soundtrap reviews: https://www.g2.com/products/soundtrap/reviews
- Common Sense Education, Soundtrap: https://www.commonsense.org/education/website/soundtrap
- Sound On Sound, iZotope Spire Studio review: https://www.soundonsound.com/reviews/izotope-spire-studio
- Spire app, App Store: https://apps.apple.com/app/id1013021109
- Tascam Model 12: https://tascam.com/us/product/model_12

Audio UI design
- Production Expert, Plugin designs: why we love some and hate others: https://www.production-expert.com/production-expert-1/plugin-designs-why-we-love-some-and-hate-others
- MusicRadar, Predicting the future evolution of plugin design: https://www.musicradar.com/music-tech/plugins/the-biggest-driver-right-now-is-people-wanting-everything-fast-predicting-the-future-evolution-of-plugin-design
- UX Collective, Why is skeuomorphism not dead yet in music production UI (fetch refused): https://uxdesign.cc/why-is-skeuomorphism-hard-to-die-in-music-production-interface-design-a634efa3e089
- The Outline, Why are there so many knobs in GarageBand: https://theoutline.com/post/2157/why-are-there-so-many-knobs-in-garage-band
- KVR forum, flat or 3D design: https://www.kvraudio.com/forum/viewtopic.php?p=7545507
- Mycroft, Reiss, Stockman, audio mixing interfaces (fetch refused): https://dhi.ac.uk/books/icmem2015/audio-mixing
- Apple, UI design tips (44 pt targets): https://developer.apple.com/design/tips
- Smashing Magazine, The Thumb Zone: https://smashingmagazine.com/2016/09/the-thumb-zone-designing-for-mobile-users

Rehearsal tools
- Jamulus software manual: https://jamulus.app/wiki/Software-Manual
- SonoBus user guide: https://sonobus.net/sonobus_userguide.html
- JamKazam recording help: https://jamkazam.freshdesk.com/support/solutions/articles/66000124838
