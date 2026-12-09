# Mixes tab: what goes in the space above the faders (plan)

Architect's plan, 2026-12-08. Built since: the engine part (pan, mute in a mix, each mix's limiter read-out, the meter before the Main mix volume; commit `c391ae0`), reviewed for real-time safety the same day (`docs/realtime-rules.md` 3.1) and written into `docs/architecture.md` sections 2 and 3. Not built: the controls, the phone commands (`docs/protocol.md` waits for them). The owner wrote: "There is a ton of space above the slider panels in mixer. Maybe we can add a 'pan' knob and something else useful."

Read for this plan: `docs/architecture.md`, `docs/realtime-rules.md`, `docs/protocol.md`, `docs/product-direction.md`, `Design/04-mixer-and-phone.md` (with its revisions), `Design/02-direction.md` 6.1, and the code in `Source/Engine.h/.cpp` (`GainProcessor`, `MasterProcessor`, `updateMixer`, `writeMember`/`readMember`, `levels.xml`), `Source/ChannelStrip.h/.cpp`, `Source/MixerPanel.h/.cpp`, `Source/Remote.cpp`, `Source/Studio/Timeline.cpp`, `Source/Studio/Studio.cpp`. Not checked: nothing was run. What is said about other products (Aviom, Behringer P16 and X32, Allen & Heath ME, Pro Tools, Logic) is from memory of how they work, not re-read for this plan.

## 0. Recommendation

1. **Pan: one per channel in each mix.** The Main mix has its own pan for every channel, and each player's mix has its own. Not one pan shared by all mixes. Centre everywhere until someone moves it.
2. **With it, M: mute in this mix**, in players' mixes. The owner already agreed (Design/04, Part 4, question 1) that Mixes gets an M as soon as a mix can mute a channel on its own. The engine work is a few lines and none of it is on the audio thread.
3. **Two small honest-meter fixes** found on the way: a limiter light for each player's mix on the pinned Mix strip, and a channel meter in a player's mix that does not follow the Main mix fader.
4. Not now: solo, headphone tone, headphone reverb. Not at all on this tab: a listen bus, phase invert, a larger meter, anything about input or plugin.

Pan and M together turn the top of the strip into the order every DAW uses (pan, buttons, fader: `Design/02-direction.md` 6.1), which is also what the owner asked to see there.

## 1. Pan

### 1.1 One pan per channel per mix

| Product | Where pan lives |
|---|---|
| Aviom, Behringer P16-M, Allen & Heath ME-1 | Every listener's mixer has its own level and pan for every channel. Nothing a listener does changes anyone else's ears. |
| Behringer X32, sends to a stereo bus | Each send has its own pan. |
| Pro Tools, Logic | A send to a stereo bus has its own pan; "follow main pan" is an option on the send, not the rule. |

Reasons for per-mix:
- It is what the tab already promises. A strip here is "one level in one mix", and a player's mix says "Changes here affect nobody else". A shared pan would break that sentence: Yash moving the bass left in his headphones would move it in the room and in John's ears.
- The point of pan in headphones is separation, and each player wants a different picture (themselves in the middle, the others to the sides). A shared pan cannot give that.
- It respects one home per setting: each pan is a separate setting with one home, the strip in the mix it belongs to. The Stage's room positions (`Member::pos`, `ampX`) are a picture, not a pan; they must not drive it (that would be a second home).
- "Follow the Main mix" needs no linked mode: **Copy mix from > Main mix** copies the pans with the levels (1.5).
- Cost: 9 x 24 values instead of 24. For the engine this is free (1.4).

Trade-off: more values than a beginner will ever set. Centre is the default and a centred pan changes nothing, so a band that never touches it hears exactly what it hears today.

Which strips: every channel strip. Not the Song strip (it is a finished stereo mix), not a folded group, not the pinned Mix strip. A standby channel's pan can be set and is kept, like its level.

### 1.2 Mono instrument, stereo plugin, pan law

Every channel is already a stereo pair when it reaches the volume stage: a mono plugin output or a bare input is put on both sides (`Engine::rewire`), a stereo plugin (Superior Drummer, an amp sim with stereo effects) arrives as left and right. So one rule serves both, with no "is it mono" test:

```
left  = min (1, 1 - pan)        pan -1 (left) .. 0 .. +1 (right)
right = min (1, 1 + pan)
```

This is the law the Studio's tracks already use (`sideGains` in `Studio/Timeline.cpp`). For a mono instrument it places it; for a stereo sound it is a balance (turning fully left drops the right side; it does not fold the right into the left). The help line should say so for a stereo channel.

Why this law and not the textbook constant-power one (-3 dB at the centre):
- Centre is exactly today's sound. No saved mix, scene or take changes level.
- It never boosts, so it cannot push a mix into its limiter.
- It is right for stereo plugin outputs, which most channels are.
- One function shared with the Studio, so a take plays back as it was heard.

Trade-off, stated plainly: a mono instrument panned fully to one side is about 3 dB quieter through speakers than at the centre (in headphones it is simply in one ear). A professional may notice; a beginner will not. A pan-law setting can be added later without changing the file format. This puts stability and simplicity ahead of convention.

**A mix that plays from a single output is mono** (`mixMono`, `mainMono`: both sides are averaged). A pan there would only act as a hidden volume (fully left = 6 dB down). Rule: on a mono mix the engine uses centre, the pan control is drawn disabled, and its help says "This mix plays from one output, so it is the same in both ears." The stored value is kept and comes back when a stereo pair is chosen.

### 1.3 Where it sits in the signal path

```
plugin out (stereo pair)
  -> wetSink            takes are recorded here: no volume, no pan (unchanged)
  -> track trim         a MIDI track's own volume and pan (unchanged)
  -> send copy          pre-fader AND pre-pan, gated by "muted for everyone" (unchanged)
  |       \-> MasterProcessor, for each player's mix:
  |             x send level x THAT MIX'S PAN (left, right)   (0 on both sides if muted in that mix)
  |             -> sum -> mix level -> mono fold -> click -> limiter
  -> Main mix volume x MAIN MIX PAN (left, right)
  -> meter, stemSink -> master in 0-1
```

- Sends stay pre-fader, and are also pre-pan: the Main mix pan never reaches anyone's headphones.
- A player's pan is part of their send (two gains instead of one), so it is independent of the Main mix fader and pan.
- Nothing recorded changes: a take is still wet, dry and MIDI from before any volume or pan.
- **Playback of takes follows the Main mix pan**, as it already follows the Main mix level (`TrackState::mainGain`; glossary: "recorded tracks play back at their player's Main mix level"). MIDI tracks do this by themselves, because they play through the player's volume stage; audio tracks must match, so `mainGain` becomes a left and a right value. The Studio track's own pan stays on top of it. (Owner decision 2 below.)

### 1.4 The engine, real-time safe

No new buffer, no new node, no added latency, no lock. Everything is computed on the message thread and handed over as plain atomics; the audio thread only ramps, as it does for levels today.

- **`Source/PanLaw.h`** (new, header only): `inline void panSides (float pan, float& left, float& right) noexcept`. `sideGains` in `Timeline.cpp` calls it; so does the engine. One law in one place.
- **`GainProcessor`** (Main mix): `setGain (float left, float right)` storing two atomics; two `SmoothedValue`s (30 ms, as now) ramp channel 0 and 1 separately. The send copy stays before them. Mute still drives both targets to 0.
- **`MasterProcessor`** (players' mixes): `sendTargets` and `sendNow` double to `[mix][slot][side]`; `setSend (mix, slot, left, right)`. The loop calls `addFromWithRamp` with the left pair of gains on the left and the right pair on the right, where today it uses one pair for both. Same cost, same per-block ramp that makes fader moves click-free.
- **`Engine`** (message thread):
  - `Member::pan` (Main mix, -1..1) and, on the listener, a pan and a mute beside each send level. Recommended: `std::map<int, Send> sends` with `struct Send { float db = 0, pan = 0; bool muted = false; }`, so the three cannot drift apart.
  - `float pan (const Member&)`, `void setPan (Member&, float)`; `float sendPan (const Member& owner, int channelId)`, `void setSendPan (Member& owner, int channelId, float)`; `bool sendMuted (...)`, `void setSendMuted (...)`; `bool mixIsMono (const Member& owner)`, `bool mainIsMono()`. Values are clamped; `setSendPan` refuses `studioChannelId`.
  - One helper pushes a channel's Main mix gains (`gain x panSides`, centre when the main output is mono) and replaces the direct `setGain` call in `setGainDb`; `updateMixer` calls it too, because the main output can change between mono and stereo.
  - `updateMixer` computes each send's two targets: `level x panSides (mono mix ? 0 : pan)`, or 0, 0 when muted in that mix.
- **Studio**: `TrackState::mainGain` becomes `mainGainL`, `mainGainR`; `Studio::Impl::mainGainOf` returns both from the same engine helper; `StudioMix::renderTrack` multiplies each side by its own.

For the real-time review:
- The two sides of one pan are two atomic stores. The audio thread can see a new left with an old right for one block; both are ramped and the next block corrects it. Accepted (`setMix` already stores four values this way). Do not add a lock or a packed value for it.
- The skip test in the mix loop (`target > 0 || now > 0`) must look at both sides.
- `--test-mix` (`Main.cpp`) grows three cases: a slot panned fully left in one mix comes out of that mix's left only and unchanged in every other mix; a muted send is silent in that mix only; a mono mix ignores pan.
- Export runs the same code offline; nothing extra.

### 1.5 Saving, scenes, Copy mix from

- `session.xml`: `pan` on the `Member` element (Main mix); `pan` and `muted` on each `Send` element under the listener. An absent attribute means centre and not muted, so every existing file loads as it is and no version mark is needed. An older build reading a newer file ignores them.
- A `Send` element must now be written when a pan or mute is set even if its level was never moved (the single `sends` map takes care of this).
- Scenes hold the band as written by `writeMember`, so pans and mutes are saved in and recalled from scenes with no further work. The same for saved players (`members.xml`); `addSavedMember` renumbers `to` on the element and keeps the other attributes.
- `levels.xml` (the level two people last used between them): add `pan` beside `db`, so a returning player comes back where they were placed. Mute is not remembered there: a player who returns muted in someone's ears is a trap.
- **Copy mix from** copies level, pan and mute-in-this-mix of every channel. From the Main mix: its levels and pans, with every mute-in-this-mix cleared. The Song strip keeps its level, as today. **Undo copy** puts all three back (`undoSends` holds the whole `Send`).
- More me is unchanged: it moves levels only.

### 1.6 The phone

Phones should get it: a player's own mix is the phone's job, and every personal mixer has pan. The protocol lands with the engine; the page (`Assets/remote.html`) changes in stage 5 with the rest of the phone redesign, not now.

| `a` | Fields | Effect |
|---|---|---|
| `sendPan` | `owner`, `id`, `pan` (-1..1, clamped) | `setSendPan`: that instrument's position in the owner's mix |
| `sendMute` | `owner`, `id`, `on` | `setSendMuted`: silent in the owner's mix only |

`/state` adds `mix.mono` (the mix plays from a single output: the page disables pan and says why) and, in each of `mix.sends`, `pan` and `mutedHere` (named so it is not confused with `rig[].muted`, which is for everyone). The same rules as `send`: `owner` must be a person, an unknown id does nothing, the page throttles a drag to one command per 70 ms and ignores the server's value for 1.2 s after a touch.

No phone command for the Main mix pan: the Main mix is leaving the phone (Design/04 1.12, "Volume for everyone" is removed in stage 5). It is set on the Mac only.

### 1.7 Undo

The Mixes tab has no undo history (Cmd Z says undo is a Studio thing and points to Undo copy). Pan gets none either, like the faders. Double-click puts a pan back to the centre; Undo copy restores pans after a copy. Do not build an undo stack for this.

### 1.8 Files that change

| File | Change | Owner |
|---|---|---|
| `Source/PanLaw.h` (new) | The one pan law | audio-engine |
| `Source/Engine.h`, `Engine.cpp` | `GainProcessor`, `MasterProcessor`, `Member`, setters, `updateMixer`, `writeMember`/`readMember`, `rememberLevels`/`recallLevels`/`levels.xml` | audio-engine |
| `Source/Studio/Timeline.h`, `Timeline.cpp`, `Studio.cpp` | `mainGainL/R`, `sideGains` on the shared law | audio-engine |
| `Source/Main.cpp` | `--test-mix` cases | audio-engine |
| `Source/Remote.cpp` | `sendPan`, `sendMute`, the `/state` fields | companion-sync |
| `Source/ChannelStrip.h`, `ChannelStrip.cpp` | The pan control placed above the fader with the letter button; centre detent; typed value; disabled look | ux-designer |
| `Source/MixerPanel.h`, `MixerPanel.cpp` | Fill and set pan and M for the chosen mix; `copyMix`/`undoCopy`; the `words` table; `do mixertab` hooks and dump fields | ux-designer |
| `Design/04-mixer-and-phone.md`, `Design/mockups/src/build_mixer.py`, `docs/glossary.md` | Spec revision, mockup, the words | ux-designer |
| `docs/architecture.md`, `docs/protocol.md`, `docs/realtime-rules.md` | Mix model, commands, the cross-thread table | architect, when the engine step lands |
| `Tests/mixer_pan.py` (new), `mixer_tab.py`, `mixer_shots.py`, `one_home.py`, `track_main_level.py` | Section 3 | qa-tester |

Notes for the ux-designer, from the code:
- `ChannelStrip` already has `Row::Kind::pan`: a 12 px bar with a centre line, dragged sideways, double-click for centre (the `.lr-pan` token; the Studio's track pan is the same idea, `MiniSlider`). The owner said "knob". The desktop design system has no round knob; a bar is what the Studio shows for the same thing. Recommend the bar; ask the owner (decision 3).
- Sections are laid out from the top of the strip, so a pan put in a section would sit far above the fader with the blank between them. It should be anchored just above the letter-button row, which is already reserved above every fader (26 px, empty today).
- Share `look::panText` ("C", "L37", "R100") for the read-out; give the bar the Lanes' centre detent (within 0.04 snaps to centre).
- Key M was retired on this tab with the old mute; whether it returns as "mute in this mix" is the designer's call.

## 2. "Something else useful", ranked

| # | Candidate | One home? | Engine work | Beginner | Professional |
|---|---|---|---|---|---|
| 1 | **M: mute in this mix** (players' mixes) | Yes. A new setting, separate from the Stage's M ("muted for everyone"); agreed in principle by the owner | Tiny: a flag per send; `updateMixer` sends 0. Message thread only, ramped by the existing code | "I do not want John's voice in my ears right now" without losing the level. Needs clear words beside "muted for everyone" | Expected on every personal mixer |
| 2 | **Lim light for a player's mix**, on the pinned Mix strip | Yes: a light, not a setting. The shell's Lim is the Main mix's only | Small: each mix already has its limiter (`mixEnvelope`); add one atomic per mix read like `readReduction` | Explains "my headphones sound squashed": the mix is too loud, pull the Mix level down | Expected |
| 3 | **S: solo in this mix** | Yes, a new setting per mix | As small as M (implied mutes worked out in `updateMixer`) | Risky on the Mac: soloing in Yash's mix from the computer takes everything else out of Yash's ears while he plays | Useful for finding a channel. Better on the player's own phone first; on the Mac only with a loud "Yash hears only..." state |
| 4 | **Headphone tone** (low cut, or bass and treble) per player's mix, on the pinned strip | Yes if it is the mix's own. A per-channel EQ would be the instrument's sound, which is the Stage's (the plugin) | Medium: new filters on the audio thread for 8 mixes, smoothed coefficients, full real-time review | "My headphones are boomy" | Minor; P16 and ME-1 have it |
| 5 | **Reverb in headphones** (comfort reverb for singers, not recorded) | Yes as a level per channel per mix; the reverb's own settings need a home | Largest: a reverb on the audio thread, a second send matrix, returns per mix. Singers' plugins already have a reverb, but that one is heard by all and recorded | Singers like it | Expected in a monitor rig, not urgent here |

Not recommended:
- **Listen / PFL for an engineer.** It needs "the engineer's own output", which the mix model does not have: at the Mac the operator is one of the players and hears their own mix. A new bus, a new output choice and a new idea for little gain in a three-piece band.
- **Phase invert.** It is a property of the instrument's signal, so its home would be the Stage (Player settings > Input), not Mixes. It only matters with two microphones on one source, which this band does not have.
- **A larger meter.** The meter already runs the fader's full length, and the 500 px cap on both is a design decision. Longer meters would bring back the full-height strips the cap removed.
- **A peak or clip indicator.** Already there: clip light that latches, peak read-out.
- **Input gain, input choice, plugin or preset.** The Stage's. Not allowed here.

Found while reading the code (worth fixing with step 2, whatever else is chosen):
- **The channel meter in a player's mix is the Main mix's meter.** `GainProcessor` measures its peak after the Main mix volume, and the Mixes tab shows that same value in every mix. With the kit turned down in the room, the drummer's channel shows no signal in anyone's headphone mix although they all hear it. Fix: a second peak taken on the send copy (pre-fader, after the mute gate), shown in players' mixes and sent to phones as `sends[].level`. One atomic, one `getMagnitude`. Read from the code, not reproduced in a running copy.

## 3. Owners and order of work

1. **Owner** answers the decisions in section 4.
2. **ux-designer**: revise Design/04 1.4 (pan and M above the fader, the mono state, the pinned strip's Lim, help lines, the words for the two mutes) and the mockup. **beginner-advocate** reviews it, above all "muted in this mix" beside "muted for everyone", and the word on screen for pan.
3. **audio-engine**, step 1 (can start alongside 2; the interface is section 1.4): pan in the engine, saving, the Studio's `mainGainL/R`, `--test-mix`. No screen.
4. **architect**: real-time review of step 1 against `docs/realtime-rules.md` section 8: no allocation or lock in the two `processBlock`s; both sides ramped; the skip test; mute and standby still silence both sides; the send copy still before pan; centre is bit-for-bit today's gain; the offline path. Then update `architecture.md`, `protocol.md`, `realtime-rules.md`.
5. **audio-engine**, step 2: mute in a mix (message thread only), the per-mix limiter read-out and the pre-fader peak (two new atomics written on the audio thread). **architect** reviews the two atomics.
6. **companion-sync**: `sendPan`, `sendMute`, the `/state` fields. **mobile-app** adds the controls to the page in stage 5, not before.
7. **ux-designer**: build the strip and `MixerPanel` parts from the agreed spec, with the test hooks.
8. **qa-tester**:
   - `Tests/mixer_pan.py`: a pan set through `do mixertab` and through the phone command survives a restart, a scene recall and a saved player leaving and returning; Copy mix from and Undo copy carry pan and mute; a mono output disables pan and leaves the level alone; a pan in one mix changes no other mix (with `lr.sent` / `loudness`, muted output); centre gives the same loudness as before the change.
   - Rerun `mixer_tab`, `mixer_shots` (strip heights, faders still in line at 1240 with eight players), `one_home`, `track_main_level`, and the seven Studio tests.
   - Late blocks, underruns and dropped samples unchanged with eight mixes active.
   - A listening check on the interface (left is left in real headphones) needs the owner's OK and cannot be done by a silent test copy.
9. **beginner-advocate**: final pass in screenshots.

## 4. Decisions for the owner

1. **Pan per mix** (recommended) or one pan shared by all mixes.
2. **Playback of takes follows the Main mix pan**, as it follows the Main mix level (recommended), or the Main mix pan is for live sound only.
3. **A bar or a round knob.** The bar exists, matches the Studio's pan and the design system; a knob would be a new desktop component.
4. **M in players' mixes now** (recommended). An M in the Main mix that mutes only the room is equally cheap, but it would also silence that player's takes on playback (playback follows the Main mix) and make three kinds of mute. Recommended: not yet.
5. **Solo**: leave out for now (recommended), or build it for the phone first.
