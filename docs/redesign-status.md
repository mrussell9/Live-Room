# Redesign status

Where the redesign stands, what is decided, what is next. Update this file whenever a stage lands or a decision is made. Last updated 2026-12-10 (a player's screen).

## Branches

| Branch | Holds | State |
|---|---|---|
| `studio` | The app the band uses, plus the `Design/` folder. Pushed to GitHub as `main` (`git push origin studio:main`). | The installed app is built from this |
| `redesign` | The redesign as it is built, stage by stage. Branched from `studio`. | Local only, not pushed, not installed |

Nothing from `redesign` has been installed. The owner's running app is the old interface.

## What exists

### Research and design (finished, on `studio` and GitHub)

- `Design/research/`: three reports (professional recording programs; live, headphone-mix and beginner software; an audit of the old interface).
- `Design/01-findings.md`: the summary for the owner.
- `Design/02-direction.md`: the binding rules (structure, colour tokens, components, state rules, glossary, keyboard map).
- `Design/03-stage.md`, `04-mixer-and-phone.md`, `05-studio.md`, `06-studio-lower.md`: a spec per part. Each maps every existing function to its new home and ends with open questions.
- `Design/mockups/`: static HTML mockups (`shell`, `stage`, `mixer`, `phone`, `studio`, `studio-lower`) on one shared `tokens.css`.
- `Design/README.md`: the walkthrough. `Design/previews/`: rendered images. `Design/current/`: the old screens.

### Built

| Stage | What | State |
|---|---|---|
| 1 | Shared look and app frame | Committed on `redesign` (d4bf58f). Seven regression tests pass |
| 2 | Shared channel strip and Mixer tab | Committed on `redesign` (b5f2ad9 to 31a1a3b), scoped to what the engine backs. `Tests/mixer_shots.py` and `Tests/mixer_tab.py` pass; the seven Studio regression tests pass. Not yet checked by hand (see below) |
| 3 | Stage tab | Committed on `redesign` (9f89e65 to the close commit), steps 1 to 9; step 10 cut. `Tests/stage_shots.py`, `Tests/mixer_shots.py` and `Tests/mixer_tab.py` pass. Not yet checked by hand (see below) |
| 3b | One home per setting: Stage and Mixes trimmed (owner's review, 2026-12-07) | Built on `redesign` (c2f35b2 docs, a0c590c to e018a71 steps 1 to 9, 7095ab0 the Mixes toolbar's give-way order, 00a542a tests). Independent QA pass 1a76b71 (`Tests/one_home.py`). Fixes from the beginner-advocate's final pass and QA in ed219e7, bb851f1, 12a900b: the mix buttons become one "Mix: … ▾" menu when a name would be cut; the output only in the toolbar; the Mix link stays grey with no headphones; Player settings' list says live or standby on every row (click to switch); the player's colour runs to the top of each strip; markers take as many lanes as needed (checked to 12 players) and the room picture moves up when lanes leave too little floor; the live light, the list word and the phone's live command refuse while recording; a standby channel's fader sets and keeps its level. Spec `Design/03-stage.md`, `Design/04-mixer-and-phone.md` part 1, `Design/02-direction.md` section 2; build list `docs/stage3b-plan.md`. Tests: `stage_tab` 175, `stage_shots` 184, `mixer_tab` 80, `mixer_shots` 94, `one_home` 267 ok, all 0 failed; the Studio regression tests pass. Not done: the room zooming out at the smallest window; the phone page still shows no message when Live is refused while recording; the architect has not reviewed the room picture moving up; the beginner-advocate has not seen the Mix menu, the list's state word or the 11 to 12 player room. Needs the owner's look in a running copy. Follow-up fixes from the beginner-advocate and QA on the owner's review (2026-12-08): the Mixes plate's player line is never cut ("own" alone on own channels, "standby" kept whole); group heads follow the strip-name rule (two lines together, then a distinct short form, whole name on hover); the playback group is headed "Song" (was "Room"); "Song" is the last caption to give way on both toolbars (Mix menu and a metronome for Hears the click first); Hears through never cuts a word ("Outputs 5-6" alone in orange, the band warning whole); the marker help says "Click to open their settings" while Player settings is closed; leaders drawn under the markers; the Studio ruler's marker names stop before the next bar number (a number under a flag gives way); `Tests/lr.py` start() no longer waits for a drummer with wait_for_kit=False and stops every copy it started on a failure. Tests: stage_tab 189, stage_shots 477, mixer_tab 90, mixer_shots 293, one_home 268, stage_edges 39, studio_text_fit 7 ok, all 0 failed; the seven Studio regression tests pass. Not yet seen by the beginner-advocate: the short-form heads ("GE 2", "Chr"), the metronome Hears the click (not reached at 1240 in the tests), the hidden bar numbers under ruler markers |
| 3c | A player's screen (Stage spec, revision S) | Live Room's part built on `redesign` (9dc05f4, 499a53f, 964a30c): header, thin strip, screens without a plugin, warning line, sign and list, Add player. `Tests/stage_screen.py` passes. Closed off in b74aff1. **Open:** the plugin's own view (plugin-host, behind `Source/PluginPlace.h`), the new room pictures (stage-artist), the beginner-advocate's pass on the built thing |
| 3d | Gear and Sound (Stage spec, revision T): a click on a player opens the equipment room with the sidebar, a double-click or Sound opens their plugin at the full width; Add player in the same place | Built on `redesign` (`Source/GearSidebar.*`, `Source/GearRoom.*`, joined in `PlayerScreen` and `StagePanel`). `Tests/stage_gear.py`, the Stage's tests, and `Tests/stage_journey.py`: room, gear, the real plugin (c99375f), back, for every player of the band. Player settings and the Add player sheet are gone from this path. The equipment room is drawn from the stage-artist's pictures (`Source/GearRoom.cpp`, `stage::layoutEquipment`; `Tests/stage_gear_pictures.py`), with plain blocks and names only where there is no catalogue; a piece without a picture yet is left out, and the sidebar still has it. Changing a plugin asks nothing: its settings are kept (0763eb7). How it looks is undone with the moves. **Open:** the rest of the pictures and the sidebar's small ones, a sound check of "ready to play", the beginner-advocate's pass |
| 3e | A track's effects at the bottom of the Studio (Stage spec, T10) | Live Room's part built on `redesign` (`Source/Studio/EffectsPanel.*`, joined in `StudioView`): header, folded effects, height, opening from the effects menu and the song mixer, the way to the Stage and back for a drummer's MIDI track. The effect's real view stands in it (plugin-host, 64c1762, 87010b5), with bars when it is larger than its place; Track effects (D) is in the View menu. `Tests/studio_effects_panel.py` (placeholder) and `Tests/plugin_effects.py` (real plugins). **Open:** a MIDI track's plugin other than Superior Drummer in the panel (it opens on the Stage now), the beginner-advocate's pass |
| 4 | Studio: toolbar, headers, inspector, browser, lower zone | Not started |
| 5 | Phone page | Not started |

Stage 1 in detail:

- `namespace ui` (Source/MainComponent.h) holds the new tokens; `BandLook` (Source/Main.cpp) draws the new controls; the amber accent is gone.
- A macOS menu bar, the slim shared strip (tabs, recording state, judged engine status, one output level), a per-tab toolbar on Stage and Mixer, and a help line along the bottom.
- Space plays the song on every tab; K is the click; Cmd-1/2/3 switch tabs.
- Visible text says "player" and "Record take"; code identifiers are unchanged.
- The layouts inside Stage, Mixer and Studio are still the old ones, in the new colours.
- Screenshots: `Design/build/stage1/`.

Stage 1 is not fully verified. The menu bar, the keyboard shortcuts and the help line compile, but nobody has exercised them in a running copy (the test driver cannot click menus). Check them by hand before anything is installed. Known loose ends: the Stage still has its old hint band above the help line; the Studio shows two bottom rows; R triggers Record take on every tab, which wants a second look; the audio settings window is JUCE's stock one, recoloured.

Stage 2 in detail (plan: `docs/stage2-plan.md`):

- The new `MixerPanel` (Source/MixerPanel.h/.cpp) replaces the old one and its `FaderStrip`, on the shared `ChannelStrip`. Its own toolbar: mix selector (0-9), More me, Copy mix from, Strips / Send overview (G), Wide / Narrow, Inspector (I), Record take.
- Built: groups per player that fold, Input and Effects slots (the Stage's own menus), Sends (Main mix, closed at first), the Song strip, the coloured "Editing Yash's mix" state with "me" tags, one pinned strip (Output master in the Main mix, the mix's own strip in a player's mix), output warnings (off, shared, unavailable), Send overview, Inspector, keyboard, empty state.
- More me is a ganged move of the player's own send levels (no stored offset): no double-click reset, at most 6 dB per change. Copy mix from has its own one-step "Undo copy"; Cmd Z on the Mixer tab explains that undo is a Studio thing.
- Left out because the engine cannot back them: pan, solo, mute within one player's mix, mix mute, Stereo / Mono switch (mono is only implied by a single output), effect bypass and a second effect, phone marks, the Click strip, kit pieces, editable short names, the input Signal meter. The Mixer tab has no Cmd Z history.
- Wording follows two beginner-advocate passes. The band says "What the room hears", not "and what is recorded" (the Main mix is not recorded as such).
- Fixed on the way: a returning player kept no Song level (`Engine::addSavedMember`, d8d84d0).
- Screenshots: `Design/build/stage2/` (gitignored). All taken on MacBook speakers, so every player's output shows "(unavailable)".
- Not checked: real mouse drags, real pop-up menus (input, plugin, output) applying a choice, double-click opening a plugin window, meters, clip lights and peaks with sound, the output table on the UMC1820, recording and playing states, the help line clearing after 8 s or a pointer move. Check by hand with the band's interface before installing.
- Stage 1's "seven regression tests" were never named; the qa-tester reran these seven Studio tests, which need no kit or sound: `studio_tracks`, `track_colours`, `nested_folders`, `track_buses`, `track_effects`, `track_effect_timing`, `track_main_level`. Rerun them and the two mixer tests after each stage.

Stage 3 in detail (plan and what was cut: `docs/stage3-plan.md`, its last two sections):

- `StagePanel` (Source/StagePanel.h/.cpp) owns the Stage: its own toolbar (Perform / Edit, Add player, scenes with Next, Update, Save as new, click, tempo, time signature, Tap, beat lights), the room, one marker per player on the floor (a compact `ChannelStrip` row per instrument with live light, M, R while recording, fader, value, meter, and a sound line that says what is missing in orange), the inspector at the right in Edit (I), the setlist popover from the scene selector, and the Add player sheet. `TransportControls`, `SetlistBar`, `MemberStrip` and `RigRow` are gone; the WAV recorder is in the gear menu.
- Perform is the default. Faders are locked in Perform (View > Lock levels in Perform switches that off); touching one explains why in the help line and pulses the Perform / Edit switch. Perform / Edit, Lock and the inspector's width are kept in `<data>/stage-view.xml`, not in the band's session.
- The Mixer's inspector and the Stage's are one `InspectorList`; the selected instrument goes with a switch between the two tabs.
- The beginner-advocate's final pass (all done): a level is the Main mix only (the inspector row is "Main mix"; sends are before it); while a take is recorded, one sentence over the back of the room and an orange line on each row names the live instruments left out of it, until Stop; a player whose mix plays from no output has "Hears nothing: choose Hears through" on their marker (a click goes to Edit and opens the inspector's Hears through menu), and an unset output reads "Nowhere yet"; the setlist popover has no Update in Perform; missing inputs on standby instruments are grey; "No drum kit chosen" / "No keyboard chosen"; the "own" tag; "Choose later", "Amp shown", "Back to saved". A mode switch clears what was said in the other mode.
- Owner's decision after stage 3 (done): a drum kit or keyboard with its plugin and no MIDI device chosen is left out of a band take, not recorded as a silent track. The rule is `playsInBandTake` (Source/Studio/Studio.cpp); the Stage follows it through `wouldRecordInBandTake`: no R, "No drum kit chosen: not being recorded" on the row, and the sentence names it "(no drum kit chosen)". A kit heard as its module's own sound is still recorded; so is a chosen device that is not connected now.
- Owner's decision, the same for an amp (done): an instrument with its amp or effect plugin and no input chosen is left out of a band take too, like a microphone with no input, not recorded as silent wet and dry tracks. `playsInBandTake` no longer counts a plugin as enough: an instrument played over MIDI needs its MIDI device chosen, everything else its input. The Stage row reads "No input chosen: not being recorded" with no R and no wash, the sentence names it "(no input chosen)", and Record take's refusal names it the same way ("Nothing can be recorded yet: Mason's drums (no drum kit chosen), Sam's bass (no input chosen)."). The reason's words are written once, `Studio::notChosen`, read by the Stage (row, inspector Source, sentence) and by the refusal. The Mixer's input slot keeps its own shorter "No input" / "No MIDI".
- Screenshots: `Design/build/stage3/` (gitignored), on MacBook speakers. `recording-notice.png` is the Stage shown as while recording (a test hook, `pick unrecorded on`), without recording: the Record take button is not lit in it.
- Fixed on the way: an instrument saved on "No input" with an amp or effect plugin came back on Input 1 after a restart, a scene recall or a saved player (`Engine::assignPlugin`, 8fabe6e); the test driver's done.txt race that made `mixer_shots` flaky (cf5b8bf, Source/Studio/StudioTest.cpp).
- Tests: `Tests/stage_tab.py` (behaviour, 128 checks) and `Tests/stage_shots.py` (pictures). With them, `mixer_shots` (3 runs), `mixer_tab`, the seven Studio tests, `hat_window`, `midi_input`, `audio_source` and `no_stand_in` pass. `drum_sound` fails one check (the phone's "Kit's own sound (USB)" is enabled with no stereo input); stage 3 does not touch that code, so it is older, but this was not proven by building an older commit.
- Done after stage 3, at the owner's word: the Mixer tags a player's own channel "own" like the Stage (9c75b64); Record take explains when nobody can be recorded (9b99b46); a band take leaves out a MIDI instrument with no device chosen and an amp or effect instrument with no input, instead of recording silent tracks (7c28ae5, da36c82).
- Done after stage 3, at the owner's word (after the ux-designer and the beginner-advocate advised keeping it a tab of its own): the Mixer tab is called **Mixes** on screen (tab, View > Mixes Cmd 2, tooltips, help, the inspector's "Open in Mixes"); code names stay `MixerPanel`, `cmdMixer`, `mixertab`; the Studio's Song mixer keeps its name. Each player with a mix of their own has a small headphones link, "Mix", in their marker's header (Perform and Edit), opening the Mixes tab on their mix and changing nothing else; the "Hears nothing" line stays the way to Hears through. `Assets/remote.html` has no "Mixer" in it, so stage 5 has nothing to rename there. Tests: `stage_tab` (the link in Perform and Edit, levels unchanged, none for a ninth player), `stage_shots` (the link fits at 340 and 196 px, `narrow.png`, `narrow-perform.png`, `mixes-from-link.png`), `mixer_tab` (the name on the tab and in the menus).
- After the beginner-advocate's review of that: the inspector's link is **Open Main mix** and sits in Level right after the Main mix row (it opens the Main mix, so it no longer sits under the player mixes); the marker line is **No headphones chosen** (it was cut off on 196 px markers; same click); while a player hears nothing their Mix link is orange too, and its help names that line instead of "the line below".
- Open after stage 3: for stage 5, the phone page labels its volume fader "Volume for everyone" though it sets only the Main mix level, and labels a player's own sends "Me" (`Assets/remote.html`, near line 1500; the desktop now says "own"); the top strip's "48 kHz · 50.2 ms", "Lim" and "Into Untitled" are jargon for a beginner; the "Hears nothing" line on narrow markers is unchecked.
- Not checked: real mouse drags and clicks (the test drives the same handlers), real pop-up menus applying a choice (input, plugin, amp, Hears through, Remove), a confirmation answered Remove or Delete (the test calls what the answer does), the popover as a real modal box in the app in front, meters, clip lights and the R lights while recording, double-click opening a plugin window, the drum window buttons, the narrow window. Check by hand before installing.

Above the Mixes faders, the engine part (plan: `docs/mixes-headroom-plan.md`, all recommendations approved by the owner 2026-12-08):

- Built, with no screen and no phone command yet: a pan for every channel in the Main mix (`Engine::setPan`) and in each player's mix (`setSendPan`), on the Studio's pan law, now in `Source/PanLaw.h` (`panSides`); mute in a player's mix (`setSendMuted`); a limiter read-out for each player's mix (`Member::mixLimiterDb`); a channel meter taken before the Main mix volume and pan (`Member::sendLevel`). `Member::sends` holds level, pan and mute together (`Member::Send`). A mix on a single output keeps its pans and uses the centre (`mixIsMono`, `mainIsMono`). Recorded tracks play back with their player's Main mix pan (`TrackState::mainGainL/R`). Copy mix from carries pan and mute, and Undo copy puts them back. No solo.
- Saved: `pan` on `Member`, `pan` and `muted` on each `Send` (session.xml, scenes, members.xml), `pan` on each `Level` (levels.xml); an attribute is written only when it is not the centre or is muted, so a band that sets none keeps the file it had.
- No latency added (no new buffer, node or delay). Audio thread: one more ramped gain per channel, two gains instead of one per send, two more peak reads per channel, one atomic per mix.
- Tests: `Tests/mixer_pan.py` (161 checks, 27 of them the app's own --test-mix lines; with it `mixer_tab` 90, `mixer_shots` 293, `one_home` 268, the seven Studio tests (`studio_tracks` 21, `track_colours` 9, `nested_folders` 16, `track_buses` 27, `track_effects` 15, `track_effect_timing` 4, `track_main_level` 6), `drum_sound` 10, `audio_source` 12 and `midi_input` 20 pass, 0 failed, on MacBook speakers (the interface was not connected)). It hears each mix through the Studio's test capture (`{mix: a player's id}`) and sets values through `do engine ...` (Source/Studio/StudioTest.cpp). `--test-mix` (Main.cpp) checks the two audio-thread stages sample for sample with no device.
- Built since (2026-12-08): the phone protocol (17df860, f0d3730: `sendPan`, `sendMute`, `/state` `mix.mono`, `mix.limiting`, `sends[].pan`, `mutedHere`, `stereo`, pre-fader `level`; one shared Too loud rule `Member::mixTooLoud`; the infinite-sample meter fix; `Tests/phone_pan.py` 68 ok) and the Mixes tab's controls (8d18911, then the beginner-advocate's final pass in 63290e2): pan bar with Centre / L30 / R100, M (mute in this mix) with a menu when the channel is muted for everyone, state notes, a meter before this mix's fader with a fader-level line, Lim and "Too loud: lower Mix level", rings on loud mixes' buttons, faders taking the full height (no 500 px cap on Mixes), "Muted in your mix" on Stage markers. Tests: mixer_tab 173, mixer_shots 324, mixer_pan 161, one_home 271, stage_tab 189, stage_shots 477, 0 failed. Left for stage 5: the phone page itself; the stereo pan help (the engine cannot tell real stereo from a two-output amp sim). Not checked: by ear, a real mouse, the UMC1820.
- Photoreal Stage: research (a6ae405, 201927b: Design/research/studio-live-rooms.md, a room after the Sound Emporium A kind), plan (b7edd9a: docs/stage-photoreal-plan.md, fixed stations, per-spot renders), owner's decisions and the stage-artist agent (f804b17). Proof (44775c4, 78d3765): a Strat and a Tone King rendered in two spots of today's room in Blender 3.6 on Metal, composited at runtime; composite against a full render: mean difference 1.8 and 2.5 of 255; in a test copy (`LIVEROOM_STAGE_ART`, test only) the room is sharp on Retina, outlines follow the gear, a click on a stand's foot selects it; composite 50 to 68 ms; about 480 MB more memory than without the art, only about 115 MB of it explained: to look into before phase 1. Next: phase 1 (the room from the brief, the spot model, the catalogue)
- **Photoreal Stage, where it stands (2026-12-10).** After the proof above came: phase 2, the 14-place room composited from layered pictures in test copies (`Source/StageArt.*`, `StagePlaces.*`, the 47 MB catalogue in `Assets/stage/catalogue`); the owner's change to a small room with eight places and a head-on home view (plan section 8, `Design/03-stage.md` revision Q); then a live 3D room on Filament with a moving camera and pedals to turn (plan section 9, revision R), built as a prototype behind `LIVEROOM_STAGE_LIVE` in test copies only (`Source/StageLive*`, last commit ab2e60c). **The owner stopped the live room on 2026-12-10**, with the camera moves and the drawn rig screens: measured, it cost 388 MB over the app after use with one rig in the room (the limit was 600 for eight players, estimated at 490 to 560 and more while moving), and its full-quality frames were not shown to leave the audio alone (21 late blocks in three minutes of moving; the long audio proof was never obtained). **Decided instead:** the room is a still picture as the home screen, drawn from layered pictures as phase 2 did, and a click on a player shows their real plugin window inside the Stage (plugin-host's trial, 216844a, off unless `LIVEROOM_EMBED_TRIAL=1`). The plan is `docs/stage-photoreal-plan.md` section 10: what `StageArt` already does and needs, 255 pictures of gear in place (about 45 to 60 MB, one night of rendering, both estimated), a memory budget of 150 MB at 1440 x 900, the render list, the order of work, and what is to be taken out (10.7). Nothing is built or rendered for it yet, and nothing of the live room is removed yet: removal waits for the coordinator's yes and a tag. Open for the owner: which home camera (18 mm as approved, or the 17 mm candidate), the rebuilt amps, a tag before removal. None of this is installed; the band's app has the older drawn room.
- Architect's real-time review of `c391ae0` (2026-12-08): safe, no code change. Read against `docs/realtime-rules.md`; nothing was run for the review. What is accepted and why is in `realtime-rules.md` 3.1 (a pan's two sides are two atomics, the meters' load-compare-store, `updateMixer` storing every gain on each call, the test-only `monitorSink`); the mix model with pan, mute in a mix, the meters and what the Main mix pan reaches is in `architecture.md` sections 2 and 3. Left open by the review: (1) a channel meter stays at full for the rest of the session if a plugin ever puts out an infinite sample (`Engine::updateMeters` keeps `jmax (peak, level * 0.85)`; `Member::level` has always done this and `sendLevel` now does too; message thread only, audio-engine); (2) while the Main mix plays from a single output its pans are not applied, so an export or a take's playback made then is centred (owner: accept, or apply the pans to what is written to a file); (3) a scene saved before pan recalls every pan to the centre and clears every mute in a mix, and a saved player returns with the mutes they had in their own mix: the Mixes tab and the phone must show a mute in a mix plainly (ux-designer, beginner-advocate); (4) still not measured: thread sanitizer, late blocks with eight mixes on the UMC1820, by ear on the interface.
- Not checked: anything by ear on the interface (left is left in real headphones), a real stereo plugin panned (the test tone is the same on both sides; `--test-mix` checks a stereo signal in the mix stage only), late blocks and underruns with eight mixes active on the UMC1820 (0 late blocks and 0 underruns over the test run on the device the copy found).

## Decisions

### Made

- **Every setting has exactly one home** (owner, 2026-12-07, after reviewing stages 2 and 3 in a running copy). Stage: who is in the band and what they play. Mixes: who hears what, one mix at a time. Studio: recordings and its Song mixer. Perform / Edit, the level lock, the Stage's levels and Output to mixes, the Mixes tab's Send overview, inspector, Wide / Narrow, Input / Effects / Sends slots and strip M are to go (`docs/stage3b-plan.md`). This replaces the decisions below about Add player in Edit only and a mix's output on its strip.
- **Owner's review of stage 3b (2026-12-08).** Player settings closes (its ×, a click on empty floor, Escape) and opens when a player is selected; the app opens with it closed. Mixes strip names are larger (14 pt semibold), never cut (two lines when needed), with "own" on the player line; each player's group has a head in their colour and a 4 px gutter after it. Record take's song menu is captioned "Song" (was "Into"), its New song field reads "New song's name". All type one point larger (`ui::typeStep`). Specs: `Design/02` 3.2, `Design/03` revision, `Design/04` revision, glossary.
- Space plays the song on every tab; the click is K. (The owner did not object when told; easy to reverse.)
- The Main mix fader and the Output master stay one engine value for now. Draw one pinned strip, not two.
- The name plate sits at the bottom of every strip.
- Track colour settings are a Studio page in the one Settings window.
- Effects opens with D. Double-clicking an audio clip opens it in the Editor.
- Add player appears only in Edit mode on the Stage.
- A mix's output and click live on its strip and in the inspector, not in the toolbar.
- The smallest window width is 1240.
- The typeface is the Mac's system font for now. The design calls for Inter, which must be downloaded; that needs the owner's yes. The font is chosen in one function, `ui::font()`.

### Still the owner's to make

1. (Decided: locked in Perform, with a View switch to unlock.)
2. (Decided: half brightness, as designed. Also decided for stage 3: no tuner for now, no docked drum kit editor since Superior Drummer 3 has its own, no preset chooser.)
3. Dry and MIDI copies in a band take: slim rows under each player, or folded away until asked for.
4. Every song gets a Song master automatically, or only when added (as today).
5. Default colours: bass blue and drums pink sit close to mute blue and record red.
6. Whether room setup and "other rooms" stay on the phone page.
7. Build order for the things that need new engine work (below).

### Needs new engine work, not just new screens

Drawn in the designs but not in the engine today. Do not draw dead controls for these; build the engine part first or leave them out.

- A tuner.
- Input monitoring (I) in the Studio.
- Solo inside player mixes (the owner's decision, 2026-12-08: not now). Pan and mute in a player's mix are in the engine since the mixes-headroom engine step (below); their controls are not drawn yet.
- A stored "more me" (a ganged fader move may be possible without engine work).
- Splitting the Main mix from the Output master.
- The audio clip editor view; in-device plugin settings and presets; scale highlight in the piano roll.
- Recording automation moves (touch, latch).
- A count of connected phones for the shared strip.
- Export formats beyond today's.

## How to carry on

1. Stages 2 and 3 are in (above). Next: the Studio (large: split the main window from the lower zone) and the phone page, each from its spec.
3. One stage at a time. Each stage builds in `build-drums`, passes the regression tests, is checked against the mockup in screenshots, and is committed on `redesign` before the next begins.
4. When all stages are in and checked by hand, ask the owner before merging into `studio` and installing.

## Also open, outside the redesign

- Hi-hat pedal: at the kit, run `Tests/hat_record.py` to see whether the EFNOTE pedal streams its position or only sends it with hits. Unproven either way.
- EFNOTE reconnect behaviour.
- A desktop screen for kit setup (the redesign's drum kit editor covers this).
- A Width control offer for the monitor feed; phone playback scrubbing.
- If drums sound uneven in headphones, check the monitor path first: a headphone amp fed from one UMC output has caused this before.

## Found while writing the docs (not yet acted on)

- The app saves 3-6 s after a change (`ticks % 90` in MainComponent.cpp). A copy stopped by SIGTERM loses a change made just before; whether Cmd-Q saves first is not checked.
- `Tests/lr.py`'s `start()` retries without stopping the earlier copy if the drummer never loads, which can leave orphan test copies.

- The server does not check which phone acts for which player: any phone on the Wi-Fi can send commands for any player, and the room password travels over plain HTTP. See `docs/protocol.md`.
- Some diagnostic routes (`/drumstate`, `/hattrace`, `/log`) and `LIVEROOM_REMOTE_PAGE` work in the installed app, not only in test copies.
- A phone cannot set the Studio's level in a player's mix.
- Two places may allocate on the audio thread: `MasterProcessor` when a block is larger than prepared, and `MidiBuffer::addEvent` in `MemberFeed`. Not measured. See `docs/realtime-rules.md`.
- CLAUDE.md's opening paragraph says the Main mix is what a full-band take records. In the code a take records each player's own tracks (wet, plus dry or MIDI); the Main mix is not recorded as such.
