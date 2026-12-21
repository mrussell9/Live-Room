# Amps of our own: the plan for Neural Amp Modeler

Written by the architect on 2026-12-12 for the owner's request: "I want to figure out how to get Neural Amp Modeler support in here so we aren't reliant on only paid plugins. I do not like the NAM interface so we need to find a way to revamp that in some fashion to make it more similar to the Neural DSP interface. We will likely need to get some generic amp heads and cabs to be used with NAM since the interface does not show when like Neural DSP does. This is the next big push for the stage portion of this app."

Nothing here is built. Nothing was downloaded or installed to write it: the code and docs were read, and public web pages were read (section 9 lists them, and what was not checked). Where a number comes from somebody else's page and not from our own measurement, it says so.

Working name used below: **Live Room Amp**. The name is the owner's to choose (section 8).

**Getting sounds from TONE3000 from inside Live Room** (the owner's yes to planning it, 2026-12-14) is planned in `docs/tone3000-plan.md`; nothing of it is built. Point 4 below still holds: nothing from TONE3000 is bundled or put in the repository.

## 1. The recommendations in one page

1. **Build the Neural Amp Modeler engine into Live Room. Do not host the NAM plugin.** The engine (NeuralAmpModelerCore, MIT licence) becomes a built-in amp that Live Room treats exactly like a plugin: it appears in the plugin list for guitars and basses, is saved with the band and in scenes, and is reached from phones, with almost no change to what is already built. It is free, always installed, and never "missing on this Mac".
2. **The page is ours, in the Neural DSP manner:** three pages (Pedals, Amp, Cab) under a row of small pictures, with one strip along the top for input level, gate and output level. Every knob drawn is backed by real processing. A NAM sound is a snapshot of one amp at one setting, so the tone knobs are our own equaliser after it, and the page says nothing it cannot keep.
3. **The room follows it:** the generic head and cab chosen in the page are the ones standing in the live room and the equipment room. Clicking the amp opens the Amp page, clicking the pedals opens the Pedals page, with no interruption of the sound and also during a take (it is our own view, so nothing is handed to a plugin).
4. **Sounds: nothing may be bundled from the well-known libraries as they stand.** TONE3000 (which ToneHunt now redirects to) forbids bundling or redistributing its tones without written permission from both the author and TONE3000. The large GitHub collection is GPL-3 and full of brand names. No popular free cab pack was found with a licence that plainly allows redistribution. So the starter set is **captured by us, or bundled with the author's written permission**, under generic names. This is the slowest part of the plan and it is the owner's to steer.
5. **So that the band is not kept waiting for a starter set, players can add their own sound files** (`.nam` amp sounds and `.wav` cab files) from the first release. What a player downloads for their own use stays in their own data folder and never enters the repository.
6. **CPU and latency are not a worry on paper, and get measured first.** No added latency at 48 kHz. By the makers' own figures six amps cost roughly a tenth of one core on a recent Mac. Phase 0 measures this on the band's Mac at 48 kHz and 64 samples before anything else is built, with models made by a script: no sound file has to be downloaded to do it.

The trade, said plainly: we take on an amp of our own (its page, its presets, its pictures, its sounds) in exchange for not depending on paid plugins. The engine part is small. The sounds and the pictures are the bulk of the work.

## 2. How to run NAM

### 2.1 The two ways, compared

| | (a) Host the NAM plugin, our page over its parameters | (b) Build the NAM engine in, as our own amp |
|---|---|---|
| Installing | The player downloads and installs the NAM plugin. It can be missing, like any plugin | Nothing to install. Always there |
| Choosing the amp sound and the cab | **Not possible from a host.** The plugin's parameters are Input, Threshold, Bass, Middle, Treble, Output and a few switches. The model and the cab file are not parameters: they are chosen only in its own file browser, and saved in its state as file paths. We would have to forge its private state, as we do to turn a Neural DSP page | Ours: a call on our own processor |
| Its interface | Its own window still exists and is the one the owner dislikes. Ours would sit over it | Only ours |
| Saved with the band | File paths on this Mac. A band moved to another Mac loses its sounds | Our own small state; the sound is named by its contents, so it is found wherever the file is |
| Real-time rules | Its swap takes a try-lock and frees the old model on the audio thread (read in its source, section 9). Rule 1 of `docs/realtime-rules.md` forbids exactly that, and we cannot change it | Ours to do properly (2.5) |
| Phones | Knobs only. No amp or cab choice | Everything |
| Work | Less code, but most of what the owner asked for cannot be done | More code, all of it ours and testable |

**Recommendation: (b).** Option (a) cannot choose an amp without its own window, which is the thing to be replaced.

### 2.2 What gets built in, and the licences

| Part | Licence | What it is for | Notes |
|---|---|---|---|
| NeuralAmpModelerCore, pinned at v0.6.2 | MIT | Reads `.nam` files and runs them | Needs the MIT notice in Credits. The library changes fast (two releases with breaking changes among the last six, the newest two days old), so it is pinned and wrapped in one class of ours; it is updated on purpose, never by accident |
| Eigen (the version Core pins) | MPL-2.0 | The arithmetic Core uses. Header files only | Usable in any app as long as we do not change its files (changed files would have to be published). Needs its licence text in Credits. **Read from Eigen's own statement, not re-checked on this pass; plugin-host confirms from the licence files when they arrive** |
| nlohmann/json (inside Core) | MIT | Reads the `.nam` file, which is JSON | Notice in Credits. Confirm it is in Core's tree when it arrives |
| The cab: `juce::dsp::Convolution` | JUCE's own, which the app already uses | Runs the cab impulse response | Already on disk in `third_party/JUCE/modules/juce_dsp`; one line in `CMakeLists.txt`. No new library. Core's companion library AudioDSPTools (MIT) has a cab loader too; we do not need it |
| The gate, boost and tone controls | Ours | Section 3 | Plain filters and gains, written by us |

- **Where the code goes:** `third_party/NeuralAmpModelerCore` and `third_party/eigen`, beside JUCE. `third_party/` is not in git, so these are downloads onto the build Mac that the owner approves, with the pinned versions written in `README.md`.
- **Fetched 2026-12-12 (section 5a has the commands and the pins).** `README.md` cannot hold the pins, because nothing in `third_party/` is in git: they are here and in `CMakeLists.txt`, which refuses to configure without the two folders.
- MIT and MPL-2.0 sit happily beside whichever JUCE licence the app is under. The repository has no licence file of its own today; that is outside this plan.

### 2.3 How it fits the engine: a plugin like any other

Live Room already treats a player's sound as "a `PluginDescription`, a node in the graph, and a block of settings". The built-in amp is given the same three things, so nearly everything built for plugins works unchanged.

- **A third plugin format, inside the app.** `amp::Format`, a JUCE `AudioPluginFormat` of our own named "Live Room", added to `Engine::formatManager`. It offers one plugin, Live Room Amp, whose description is put into `knownPlugins` at launch (nothing is scanned). `Engine::assignPlugin` then loads it through `createPluginInstanceAsync` like any VST3.
- **As built (5a):** the plugin is shown as **Neural Amp Modeler** (the owner, 2026-12-12), and its description is *not* put into `knownPlugins`: `Engine::pluginChoices` adds it first for guitars and basses instead. `knownPlugins` is written to `plugins.xml` and is what the Studio's track effects are offered from; the amp as a track effect is phase 8, a decision of its own.
- **`amp::Processor`**, an `AudioPluginInstance`: mono in, mono out, no MIDI. It goes in the player's `pluginNode`. A mono plugin output already feeds both sides of the gain node.
- **Offered to guitars and basses only** (`pluginsFor`), first in the list because it always works. `Engine::pluginChoices` today drops everything that is not VST3; it must let the "Live Room" format through. Not offered to voices, keys or drums: NAM models amps.
- **What then works with no new design:** the plugin list and "settings kept" (`choosePlugin`, `Member::kept`), Put *plugin* back, scenes, saved players, `loadPluginAgain`, the take rules (`pluginChangesAllowed`), the wet tap after the plugin and the dry tap before it, the phones' `/params`, `/values` and `param`.
- **Its window** is an ordinary `AudioProcessorEditor` of ours, so `PluginEditors`, `PluginScreen` and the Stage's place hold it as they hold any plugin's. It can be resized, so the sidebar stays beside it at every window size.

### 2.4 Sound files: where they live and how they are named

- **An amp sound** is a `.nam` file. **A cab** is a `.wav` impulse response. Both are named in the amp's settings by a fingerprint of the file's contents (SHA-256), with the name shown to people beside it. A file is the same sound wherever it sits and whatever it is called.
- **Bundled sounds** are in the app (`Resources/amps`, from `Assets/amps` in git). A bundled sound is never removed or changed once released, because bands' saved settings name it.
- **A player's own sounds** are copied on arrival into `<data folder>/Amps/`, named by fingerprint, with a small index of the names people gave them. They belong to the band's data, not to the repository.
- **The settings do not hold the sound itself.** A `.nam` is hundreds of kilobytes, and a band's file holds every scene: ten scenes of four guitarists would carry forty copies and be rewritten whole every few seconds. With fingerprints the amp's settings are a few hundred characters, smaller than any plugin the band uses now.
- **A sound that is not on this Mac** (a band file brought from another Mac without its `Amps` folder): the instrument is silent, as with a missing plugin, and Gear says which sound is missing by its name, with one button to choose the file again. Never a silent swap to another sound.
- **What is accepted on arrival** (checked on a background thread, never while it would be heard): the file is one Core can read; it is mono; it was made for 48 kHz; and it runs fast enough (measured for a second of sound on arrival; the bar is set from Phase 0's numbers). Refused files get one plain sentence: "This amp sound is too heavy to play live with a whole band." The file's own note of whether it already includes a speaker (its `gear_type`) switches the cab off by itself, with the line "This sound already includes its speaker."
- **Loudness.** `.nam` files carry a loudness figure. The amp uses it so that changing amp does not change how loud the player is by much. No control: it is automatic.

### 2.5 Real-time rules: loading and swapping

A model or a cab is never read, built, or freed on the audio thread. This follows `docs/realtime-rules.md` sections 2 and 4.

1. **Loading** happens on the amp's own loader thread (low priority, one for the app): read the file, build the model (`nam::get_dsp`), size it for the device (`Reset (rate, largest block)`, which allocates and warms it up; Core says in its header that this must stay off the audio thread). The message thread does not do it either: it must not stall for tens of milliseconds while pictures slide.
2. **Publishing.** The finished model is put in one atomic pointer, `incoming`.
3. **On the audio thread,** at the start of a block, if `incoming` holds something and the `outgoing` slot is empty: fade the current model out over 10 ms, take the new one, fade it in over 10 ms, and put the old one in `outgoing`. If `outgoing` is still full, wait for a later block. No lock, no allocation, no free, bounded work.
4. **Freeing.** The loader thread empties `outgoing` and deletes the old model there.
5. **Why a short dip and not a crossfade:** a crossfade runs two models at once, doubling that player's cost at the very moment something is changing, with six players at 64 samples. A 20 ms dip in one player's sound when they change amp is the safer trade. Changing a knob never dips.
6. **The cab** uses `juce::dsp::Convolution`, which loads on its own thread and crossfades to the new response by itself, with no added latency in its default arrangement. plugin-host confirms in the sanitizer builds that nothing allocates on the audio thread; if it does, the cab gets the same three-slot swap as the model.
7. **A device change** (`prepareToPlay`) re-sizes and warms every model on the message thread with the audio stopped, as plugins are prepared today. Cost per amp to be measured in Phase 0; Core's recent releases made warming faster.
8. **Blocks.** The timeline cuts device blocks at exact sample events, so the amp sees blocks of any length up to the device's. A block larger than prepared is processed in pieces, never by allocating.
9. **Bad numbers.** The amp checks its own output and sends silence in place of anything not finite, counting it; the master's guard stays as the net under it. Denormals are switched off for the block.
10. **Eigen's alignment warning** (Core's README, "sharp edges"): objects holding Eigen matrices need aligned memory. C++20 on macOS 12 and later gives that; plugin-host confirms with the address-sanitizer build before anything else is built on it.
11. **Smoothing.** Every knob is a ramped gain or a filter whose coefficients are eased, per rule 8.

Review: the architect reads the processor against `docs/realtime-rules.md` section 8 before it is merged, and `docs/realtime-rules.md` section 1 gains the amp's `processBlock` and the loader thread.

### 2.6 CPU, for six players at 48 kHz and 64 samples

A block of 64 samples at 48 kHz is 1.33 ms, and the whole band's graph runs on one thread. Six amps, Superior Drummer and the mixes must all fit inside it, every block.

What is known, none of it measured by us:

| Model kind | What the makers say | Six of them, worked out from that |
|---|---|---|
| A2 Full (the current design, the default for new captures; one file holds Full and Lite) | "64 at once" on an Apple M-series MacBook; 30 to 40 % less CPU than the older Standard (TONE3000's guide) | About 10 % of one core, if that figure is for one core |
| A2 Lite | 316 times faster than real time on an Apple M5 with Core's fast path, 50 times without (the same guide) | About 2 % |
| A1 Standard (most files shared before 2026) | About one and a half times the cost of A2 Full, from the line above | About 15 % |
| A1 Lite, Feather, Nano | Roughly 1.5, 2 and 2.5 times faster than A1 Standard (a forum post, no source) | 10 %, 7 %, 6 % |
| The cab | Not found. A few thousand samples of response; expected well under 1 % each | To be measured |

- For comparison, each Neural DSP plugin the band runs now is believed to cost a few per cent of a core. The amps should be no heavier. **This is a paper figure until Phase 0.**
- A neural model does the same work for every sample whatever is played, so its cost does not jump on loud passages. That suits a live band better than its average suggests.
- **The rule:** bundled sounds are A2, played at Full. If Phase 0 shows that six at Full plus the drums do not leave comfortable room at 64 samples on the band's Mac, every amp plays at Lite: one rule for the whole band, decided by the engine, no quality knob for a player to get wrong.
- **Phase 0 needs no downloaded sounds.** A model's cost depends on its shape, not on what it was trained on, so qa-tester measures with models whose weights are random numbers written by a script.
- **Measured 2026-12-12: section 5a.** In short: one A2 Full costs about 2.7 % of a 64-sample block on one fast core, six about 18 to 33 % with their cabs; Lite is a fifth to a sixth of that. **Decision: Full**, with Lite kept as the engine's one switch for the whole band.

### 2.7 Latency

- **None added at 48 kHz.** The model looks only backwards. The cab adds none. The amp reports 0 samples, so `Take::shift` and the click's delay are untouched.
- **At any other device rate** the model, made for 48 kHz, must be resampled, and that costs a few milliseconds. First release: the amp resamples, reports that delay honestly through `getLatencySamples`, and Gear says once, in grey, "Live Room's amps are quickest at 48 kHz." The band runs at 48 kHz (read from the installed app's `audio.xml`), so this is the rare case. Core added "variable sample rate support" in v0.6.0; plugin-host finds out in Phase 0 whether that removes the need.
- Remember the standing warning in `docs/realtime-rules.md` section 5: one player's delayed plugin delays everybody's live sound. An amp with no delay is a gain for the whole band.
- **Found in Phase 0:** Core's "variable sample rate support" does not remove the need. Every kind of amp sound we will meet (A1 and A2 WaveNets, and the container that holds A2's two sizes) answers no to `SupportsArbitrarySampleRate()`. **As built in phase 1** there is no resampler yet: at a device rate other than 48 kHz the amp is silent and says "Neural Amp Modeler plays at 48 kHz. The audio device is at 44.1 kHz.", and a file made for another rate is refused when it is added. The resampler (and the delay it reports) is owed, and waits for the owner's answer to question 9.

### 2.8 Saving, scenes, presets, takes, phones

| What | How the built-in amp fits |
|---|---|
| **Saved with the band** | `getStateInformation` gives a small XML: the amp sound and cab by fingerprint and name, the microphone position, every knob and switch. Written by `Engine::writeMember` as for any plugin |
| **Scenes** | The same state. A scene that changes only the amp's settings, the amp sound included, is "the same plugin, running", so it is recalled during a take like any settings change (subject to the same measurement as a preset, below) |
| **The page showing** | Not part of the settings at all. It is the view's own. So turning a page never marks anything as edited, never hands state to anything, is silent, and is allowed during a take. None of the Neural DSP page workarounds apply |
| **Presets** | Files of ours: the same XML as the state, with a name. Bundled ones in the app, a player's own in `<data folder>/Amp presets/`. `presets::listFor`, `statusOf` and `load` gain a branch for this plugin, so the sidebar's Preset row, "edited", and the phones' `preset` work as they do for Neural DSP. The page gets **Save preset...**, which the Neural DSP plugins do inside their own windows |
| **"Put my edited ... back"** | Works as built: `keepEdited` and `putEditedBack` only read and write the plugin's state |
| **During a take** | An amp preset is allowed, as today's rule says (`presetLoadAllowed`), also when it brings another amp sound: the file is read on the loader thread, the delay does not change, and the sound dips for 20 ms. qa-tester measures late blocks with six players while one changes amp at 64 samples. If that fails, presets that change the amp sound are refused during a take, as drum kits are; the function to change is already there |
| **Record take, wet and dry** | Unchanged. Dry is tapped before the amp, wet after it, and the amp adds no delay |
| **Phones** | Knobs and switches are ordinary parameters, so `/params`, `/values` and `param` show and set them today, in groups named Pedals, Amp, Cab and Levels. The amp sound and the cab are lists that grow when a player adds files, which a fixed parameter cannot hold, so they travel beside the parameters: `/params` gains `amps`, `cabs`, `amp`, `cab`, `mic`, and two commands, `ampSound` and `cabSound` (the word `amp` is taken by the room picture). Written into `docs/protocol.md` when built |

## 3. Our own interface

The design is the ux-designer's (Phase 3). This section says what the engine will back, so that nothing is drawn that it cannot.

### 3.1 The pages

A row of small pictures along the top, as in the Neural DSP plugins: **Pedals · Amp · Cab**. Above it one strip that stays on every page.

| Where | Controls | What is behind each |
|---|---|---|
| **The strip** (always in sight) | Input meter with a marked good zone · **Gate** (a knob and a switch) · Output meter · **Output** level · the preset's name with previous and next · **Save preset...** | Meters: real peaks. Gate: our noise gate before the amp, keyed from the clean input. Output: a gain after everything |
| **Pedals** | A **Boost** pedal: Drive, Tight, a footswitch | Our own: a clean gain and a low-cut before the amp. It pushes the amp sound harder, which a NAM model answers as the real amp would. No clipping of our own in the first release |
| **Amp** | A picture of the head with its knobs: **Gain · Bass · Middle · Treble · Presence · Volume**. Arrows or a list to choose the amp | Gain: the level going into the model. Bass, Middle, Treble, Presence: our equaliser after the model. Volume: a gain after it. Choosing the amp: another `.nam` |
| **Cab** | A picture of the cab with a microphone in front of it. Arrows or a list to choose the cab. The microphone snaps to as many positions as were really measured for that cab. A cab on/off switch | Each cab and each position is its own `.wav`. The switch bypasses the convolution |

Decisions, with the reasons:

- **No separate Output page.** Output is one knob and one meter. A page for it would be a page with one control; in the strip it is always in sight, as Neural DSP's own is.
- **"Volume", not "Master".** On a real amp the master changes how the power stage distorts. Ours only changes level. The word must not promise the other.
- **"Gain" is honest** as long as its help line says what it does: "How hard your guitar hits the amp." It is not the captured amp's own gain knob, which was fixed when the sound was captured. More or less gain than that is another amp sound, which is why a starter set has clean, crunch and high-gain sounds.
- **The microphone has steps, not a slide.** A position between two measured ones cannot be made honestly from two files. Three measured positions give three places to snap to. A cab with one file has a fixed microphone and no control.
- **A separate graphic equaliser page is left out.** Four tone knobs on the amp are enough for the first release.
- **No delay or reverb in the first release.** This is the real gap beside the Neural DSP plugins, which have both after the amp, and a player's sound is one plugin, so nothing else can add them. They are our own processing, not NAM, and come as two pedals after the cab in a later phase (Phase 8). The owner may want them sooner (section 8).
- **No pedal as a second NAM model yet.** A captured overdrive before the amp is a second model for that player and doubles their cost. Later, if Phase 0's numbers allow. **Taken back on 2026-12-12:** the owner asked for players' own pedals; section 5d is the plan, with a limit for each player and a count for the whole band.
- **No calibration settings.** The NAM plugin has input calibration in dBu. Here the Input meter's good zone and one sentence do that job: "Turn up this input on your audio interface until loud playing reaches the marked zone."

### 3.2 The room

- **The amp in the room is the amp in the page.** `stage::ampItemFor` gains a branch for the built-in amp and names the head and cab it is set to, read from the processor on the message thread, as Archetype Nolly's head and cab are read today. `boardItemFor` gives one generic pedalboard. Rule 1 of T3 holds: amp, board and leads are one rig.
- **Clicks.** `Engine::showPluginPage (Member&, PluginPage)` gains a first branch: when the plugin is the built-in amp it tells the amp's view which page to show and returns true. No state is read or handed over, nothing is refused during a take, nothing is heard. The Stage's clicks do not change.
- **The cab in the room has no click of its own today** (the amp and the pedals have). Whether a click on the cab half opens the Cab page is the ux-designer's to say; the engine side is one more `PluginPage` value.
- **A player's own added sound** has no picture of its own. On arrival the player picks which of the generic heads stands for it ("How it looks (picture only)"), with the plain head as the default.
- **No colour choice for these amps in the first release.** Each head has one look. "Amp colour" stays Tone King's. Every colour would be another set of pictures in git.
- **The sidebar's Sound card** shows the head and cab as the room draws them, through `itemForSound`, as for the other amps.
- **Visible words:** the plugin's name (the working name), "amp sound" for a `.nam`, "cab" for an impulse response. "NAM", "model", "capture", "IR" and "impulse response" are not shown, except where a file type has to be named ("amp sound files (.nam)"). The glossary gains these when the ux-designer has settled them.

## 4. Generic amps and cabs

### 4.1 Sound: what was found about the sources

| Source | What its terms say | Can we bundle from it? |
|---|---|---|
| **TONE3000** (tone3000.com; tonehunt.org now redirects there) | Uploaders keep ownership. Users may not "package, bundle, or redistribute tones obtained from TONE3000"; selling or commercial distribution needs written permission from both the owner and TONE3000; bulk and automated downloading is forbidden. Its sharing policy also requires real brand names in titles, and forbids captures of any current plugin or modeller | **No**, unless a tone's author and TONE3000 both say yes in writing, per tone. Fine as the place a player gets sounds for their own use |
| **The GitHub collection** (pelennor2170/NAM_models) | GPL-3. Collected from a Facebook group; individual authors are named only in file names. File names carry real makers' names throughout | **No.** GPL-3 on bundled data is a question we do not want, the individual authors' consent is unclear, and the names would have to go |
| **Free cab packs** (the well-known ones) | No licence that plainly allows redistribution was found for any of them. One project describes itself on a forum as aiming at the public domain, with no licence text found | **Not as found.** Each would need its terms read on its own page, or its maker asked |
| **NAM's own software** (Core, the trainer, the A2 design) | MIT | Yes, but it comes with no amp sounds meant for release |
| **Captures of the Neural DSP plugins the band owns** | Forbidden by TONE3000's policy for sharing, and very likely by the plugins' own licence | **No.** Not for a public repository |

So there is no shelf to take a starter set from. Two clean ways remain:

1. **We capture real gear ourselves.** A capture of a real amplifier is the standard practice of every capture product; the result is our own file to licence as we like. It needs the amp, a way to send the test signal through it and record it (the band's interface does both), for an amp head a load box so that it can be recorded without a cab, and the free NAM trainer (MIT; a Python program, an install the owner approves, or run on another machine). Cabs: a sweep through a real cab and microphone gives the impulse response, one per microphone position.
2. **We ask authors.** Many capture makers are hobbyists who share freely. A written yes from the author, for named files, under CC BY 4.0 or CC0, is enough for sounds that did not come through TONE3000's download; for ones that did, TONE3000's yes is needed too. The permission is kept in the repository beside the file.

Either way:

- **Names.** Files, titles and the metadata inside each `.nam` carry our generic names only ("Clean combo", not a maker and model). The `.nam` metadata fields for make and model are emptied; loudness and level fields are kept.
- **Credits.** Each sound gets an entry in a `credits.json` for the amps, shown in the Credits window like the 3D models: what it is in our words, the author, the licence, what we changed. An author's own title that names a maker is a problem the 3D credits already have (they quote titles such as a guitar maker's); for sounds, ask the author to be credited under a neutral title, and do not use a sound whose licence would force a brand name into the app.
- **This is not legal advice.** The owner decides what is safe to ship; the plan only keeps to sources whose permission is written down.

### 4.2 Look

- The amps in the room today are built by script in Blender (`art/amps.py`, `art/amp_shapes.py`), not bought models, so generic heads and cabs carry no third-party licence. The stage-artist builds them in the room's style with no maker's name, logo or recognisable trade dress (no copied grille badge, panel layout or piping of a known make).
- **For the room:** each head and each cab as catalogue pieces in both rooms (`Assets/stage/catalogue`, `Assets/stage/equipment`), plus a generic pedalboard and the sidebar cut-outs.
- **For the page:** the same models rendered front-on and large: each head's front without its knobs (the app draws and turns the knobs, from one rendered knob per style), each cab's front, a microphone, the two pedals from above, and a background. The knob positions come from the stage-artist as a small table per head, so the app never guesses where a knob is.
- **Size, which the owner approves before anything goes into git.** Measured today: Archetype Nolly's sixteen head-and-cab pairs cost 34 MB in the live room and 14 MB in the equipment room, about 3 MB a pair. Twelve guitar pairs and two bass pairs done the same way would be about 40 MB. **Budget: at most 25 MB for both rooms and 12 MB for the page's pictures.** To meet it the stage-artist renders heads and cabs as separate pieces (a head stands on a cab's top, so the cabs are designed to two heights), not every pair. Memory: inside the two rooms' existing 180 MB; only the pieces in the picture are decoded.

### 4.3 The starter set proposed

| | Name (ours) | Kind | For |
|---|---|---|---|
| Amp 1 | **Clean** | A clean amp with headroom | Clean guitar, pedals in front |
| Amp 2 | **Edge** | Just breaking up | Blues, indie, rhythm that cleans up when played softly |
| Amp 3 | **Crunch** | Classic rock crunch | Rock rhythm |
| Amp 4 | **High gain** | Tight modern distortion | Metal rhythm, with the Boost in front |
| Amp 5 | **Lead** | Smooth, singing gain | Solos |
| Amp 6 | **Bass** | A clean bass amp with a little grit when pushed | Bass |
| Cab A | **1 x 12, open back** | Small and airy | Clean, Edge |
| Cab B | **2 x 12** | Balanced | Edge, Crunch, Lead |
| Cab C | **4 x 12, closed back** | Big and tight | Crunch, High gain, Lead |
| Cab D | **Bass cab** (one, a 4 x 10 kind) | | Bass |

- Each cab with three microphone positions if we measure them ourselves (centre, halfway, edge); one if that is all a permitted file gives.
- Five looks for the heads may be too many pictures: Lead can share High gain's head with another panel colour, or be a second channel of it (a switch on the same picture). The stage-artist and ux-designer settle that inside the budget.
- About twelve bundled presets, in plain words: Clean, Clean bright, Edge, Crunch rhythm, Crunch lead, High gain rhythm, High gain tight (Boost on), Lead, Bass clean, Bass grit, and so on.
- Expected size in git: under 10 MB for all the sound files (a `.nam` is hundreds of kilobytes, a cab file tens; to be confirmed with real files).

## 5. Phases

Order: 0 first. Then 1, 2, 3 and 4 side by side. 5 needs 1, 3 and 4. 6 and 7 need 5. Each phase ends with the qa-tester's tests in `Tests/` and, for anything a person sees, the beginner-advocate's pass. Nothing reaches the band's installed app without the owner's yes to `./deploy.sh`.

| Phase | What | Who | The owner approves |
|---|---|---|---|
| **0. Numbers first** | Core and Eigen fetched and pinned in `third_party/`. A command-line check with no window and no device (`--test-amp`, beside `--test-limiter`): models with random weights in every size, one, three and six at once, at 48 kHz and blocks of 64 and 512: time per block, the worst block, warm-up time, sanitizer runs. Answers: Full or Lite, the "too heavy" bar, whether resampling is needed | plugin-host builds, qa-tester measures, architect reads the results | **The download** of NeuralAmpModelerCore v0.6.2 and the Eigen it pins (sizes stated when asked for), and their licences |
| **1. The engine** | `amp::Format`, `amp::Processor`, the loader thread and the swap (2.5), gate, boost, tone, cab, loudness, state, sound files by fingerprint, the `Amps` folder, presets in `presets::`, `pluginChoices` and `showPluginPage` branches. Until the page exists a test copy shows JUCE's plain list of its parameters, as an effect without a window gets today. Tests: state byte for byte through quit and launch; kept settings; scenes; preset and edited; a swap under a steady tone (no click, the dip measured); late blocks with six amps; wet and dry in a take; a missing sound | plugin-host. architect reviews against `docs/realtime-rules.md`. audio-engine reads the graph and latency side. qa-tester | Nothing new |
| **2. The sounds** | Decide the route (4.1). Capture or ask; record every permission; rename; trim metadata; `credits.json` | The owner leads. architect keeps the licence table. qa-tester checks every file loads, its loudness, its cost | **Every file and its licence.** An install of the NAM trainer if we capture. Any message sent to an author is the owner's to send |
| **3. The design** | The spec (`Design/07-amp.md`) and mockup for the three pages and the strip, adding a sound, Save preset, the words, the phone's layout, the cab click in the room | ux-designer, then beginner-advocate | The design, and the amp's name |
| **4. The pictures** | Heads, cabs, board for both rooms; page pictures and knob tables; cut-outs | stage-artist | **The look, and the size going into git** (budget in 4.2) |
| **5. The page and the room** | The amp's view built to the spec; `ampItemFor`, `boardItemFor`, `itemForSound`; pedals and amp clicks; **Add an amp sound...** and **Add a cab...** (a file chosen, or dropped on the page) | ux-designer builds the view, plugin-host wires it, qa-tester (`Tests/amp_page.py`, `stage_gear`), beginner-advocate | Trying it in a test copy; then the deploy |
| **6. Phones** | `amps`, `cabs`, `ampSound`, `cabSound` in the protocol; the phone's amp page | companion-sync, mobile-app, qa-tester | Nothing new |
| **7. Tidy and prove** | A simulated rehearsal: six players on the built-in amp, drums on Superior Drummer, scenes changed, takes recorded, at 64 samples on the band's interface (with the owner's OK for sound) | qa-tester, architect | The time on the interface |
| **8. Later, each its own decision** | Delay and reverb pedals after the cab (our own processing). A cheaper first form (the owner, 2026-12-15: after Phase 1 of docs/amp-looks-plan.md, not now): a slot after the cab that loads Tone3000's Spaces impulse responses (.wav reverbs and fixed delays; longer than a cab's 0.2 s, so audio-engine builds it and architect reviews it). The rooms' pedal pictures plan for six floor spots so these fit without re-rendering. A pedal as a second amp sound (now planned: section 5d). The amp as a Studio track effect, to play a dry track through another amp (studio-features). A graphic equaliser page | as named | Each |

**Phases 0 and 1 are built (2026-12-12): section 5a.**

**Transpose (a pitch shifter before the amp, the owner's request of 2026-12-12) is built in the engine and reviewed (T1, T3 and T4 of 5c.8; the owner chose the long match, 25 ms). Not done: the control on the amp's page (T5) and six transposed amps on the band's interface (T6). Section 5c; what was built and the review are its section 12.**

**Pedals of the band's own (`.nam` files of real pedals on the Pedals page, the owner's request of 2026-12-12) are planned and not built: section 5d.**

**The Doubler (a second take of what is played, on the other side; the owner's request of 2026-12-12) is planned and not built: section 5e. It makes the amp's output two-sided, and waits for the pedal engine (5d, P3) before it touches `Amp.cpp`.**

Docs when built, not before: `docs/architecture.md` section 6 (the built-in format, the state, the files), `docs/realtime-rules.md` sections 1 and 3 (the amp's block, the loader thread, the three slots), `docs/protocol.md` (the new fields and commands), `docs/glossary.md` (the words).

## 5a. Phases 0 and 1 as built (plugin-host, 2026-12-12)

Reviewed by the architect on 2026-12-12 for real-time safety: `docs/realtime-rules.md` section 3.4 has the verdict, the one defect found (the "ConvNet" kind of amp sound touches the heap while it plays, and is now refused) and the rules the review leaves behind. Everything here ran only in test copies and in a command-line program; nothing is deployed.

### What was fetched

| What | From | Pin | Size |
|---|---|---|---|
| NeuralAmpModelerCore | `git clone --depth 1 --branch v0.6.2 https://github.com/sdatkinson/NeuralAmpModelerCore.git third_party/NeuralAmpModelerCore` | v0.6.2, commit `c52bc01c510fefeb466b674a6f4441719f690177` | 4.9 MB |
| Eigen | `git init third_party/eigen`, then `git fetch --depth 1 https://github.com/eigen-mirror/eigen.git bc3b39870ecb690a623a3f49149a358b95c5781d` and `git checkout FETCH_HEAD` | commit `bc3b39870ecb690a623a3f49149a358b95c5781d`, the one Core's own `.gitmodules` pins | 25 MB |

- **Eigen's own repository is on GitLab** (`gitlab.com/libeigen/eigen`), which is what Core pins. The owner's yes was for GitHub only, so the same commit was fetched from `github.com/eigen-mirror/eigen`, a mirror that calls itself official and that GitHub does not mark as verified. A git commit is named by a hash of its contents, and the hash fetched is the one Core pins, so the files are the ones Core pins wherever they came from. **For the owner to know and accept, or to have it fetched again from GitLab.**
- Core's submodules were not fetched (AudioDSPTools and its own copy of Eigen are not needed). nlohmann/json 3.12.0 is inside Core's tree (`Dependencies/nlohmann/json.hpp`), as expected.
- Licences read from the files that arrived: Core `LICENSE` is MIT, "Copyright (c) 2023 Steven Atkinson"; `json.hpp` is MIT, Niels Lohmann, 2013 - 2025; Eigen is MPL-2.0 (`COPYING.MPL2`), used unchanged. Their notices are in `Assets/software_credits.json`, shown by the Credits window under **The amp** (Design 07 A10); the spec's disclosure for the licence text is not built, the text is shown in full.
- `CMakeLists.txt` builds Core's sources as an object library (`LiveRoomNam`; a static library loses the files that register each kind of amp sound), with `NAM_SAMPLE_FLOAT` and `NAM_ENABLE_A2_FAST`. Only `Source/Amp.cpp` sees Core's headers. `juce::juce_dsp` is linked for the cab. `./deploy.sh` will need both folders in `third_party/` on the Mac that builds.

### Phase 0: the numbers

This Mac: a MacBook Air, Apple M5, 10 cores (4 fast, 6 slow). **A Blender render was using about six and a half cores through every run**, so these are numbers from a busy Mac. Models have random weights (`Tests/amp_models.py`), in the published shapes. 48 kHz. A block of 64 samples lasts 1333 us.

**The model alone, flat out on one thread** (`python3 Tests/amp_bench.py`: a program of its own, no app, no device, no sound; the median block of the quietest of seven two-second runs, as a range over two builds):

| Amp sound | One, a block of 64 | Share of the block | Six | Share |
|---|---|---|---|---|
| A2 Full | 35 to 37 us | 2.6 to 2.8 % | 222 to 243 us | 17 to 18 % |
| A2 Lite | 4.7 to 6.5 us | 0.35 to 0.5 % | 33 to 49 us | 2.5 to 3.7 % |
| A1 Standard | 42 to 72 us | 3.2 to 5.4 % | 290 to 440 us | 22 to 33 % |
| A1 Lite | about 35 us | 2.6 % | 188 to 217 us | 14 to 16 % |
| A1 Feather | about 17 us | 1.2 % | 124 to 165 us | 9 to 12 % |
| A1 Nano | 11 to 13 us | 0.8 to 1.0 % | 75 to 86 us | 5.6 to 6.5 % |

- At 512 samples the cost per sample is the same.
- **No heap call while processing**, any shape (every malloc and free on the processing thread counted through macOS's `malloc_logger`).
- Reading a file takes 1 to 11 ms; sizing and warming it (`Reset`) up to 8 ms. Both on the loader thread.
- The makers' figures hold roughly: Lite is as light as they say; Full is about 2.7 % where their "64 at once" implies 1.6 %.
- `-ffast-math` made no difference that these runs could show. The app is built without it.
- Under the address and undefined-behaviour sanitizers (`python3 Tests/amp_bench.py --asan`; Eigen's alignment warning, 2.5 item 10): clean, every shape, one, three and six at once, blocks of 64 and 512.

**The whole amp** (gate, tone, the model, a cab of 2048 samples, levels), flat out inside the app's own build (`python3 Tests/amp_engine.py`, part 10; the quietest of seven runs, a range over seven runs of the test; the later runs were the slower ones, the Mac busier):

| | One, a block of 64 | Six, a block of 64 |
|---|---|---|
| A2 Full with a cab | 35 to 64 us (2.6 to 4.8 %) | 236 to 446 us (18 to 33 %) |
| A2 Lite with a cab | 7 to 15 us (0.5 to 1.1 %) | 44 to 92 us (3.3 to 6.9 %) |
| A1 Standard with a cab | 69 to 88 us (5.2 to 6.6 %) | 277 to 479 us (21 to 36 %) |
| The cab alone | 2.2 to 3.5 us (0.2 to 0.3 %); a 0.2 second cab 2 to 7 us | |
| Gate, tone and levels alone | under 1 us | |

**Paced as a device paces it** (one block, then sleep until the next is due; the thread given an audio thread's scheduling): six A2 Full took a median of 390 to 850 us of a 64-sample block (29 to 64 %), six Lite 39 to 45 us, and single blocks ran over a whole block's time in most arrangements, a single A1 Standard included. **In the engine itself** (a muted test copy on the MacBook's own speakers at 512 samples, `Tests/amp_band.py` part 12; the band's interface was not connected): three runs: six guitars with no amp sound 224 to 280 us a block; six amps at Full with cabs 2520 to 3130 us (24 to 29 % of the block), the slowest block 4.8 ms of 10.7, **no late block** in ten seconds in any run; six at Lite 1255 to 2191 us (12 to 21 %), in two runs of three barely less than Full; one amp alone 820 to 1875 us.

**How to read the last paragraph.** macOS runs a thread that has slack on a slow core or at a low clock, and speeds it up as its deadline nears: one amp "costs" more than a quarter of six, and Lite as much as Full. So the share of a block seen in a running engine says little about headroom. The flat-out figures are what the amp needs; late blocks are what tells whether it fits. Both say six at Full fit. What nothing here says is how it goes **at 64 samples on the band's interface with Superior Drummer beside it on an idle Mac**: no test copy was given the interface's buffer to change (the installed app shares it), and the Mac was never idle. That is phase 7's measurement, and it should be made before the band relies on six.

**Decisions from the numbers**

1. **Full.** Six at Full with cabs need a fifth to a third of one fast core at 64 samples (18 to 33 % over the runs, on a Mac that was never idle and where the same measurement moved by nearly two to one from run to run). Two amps, a guitar and a bass, need 6 to 10 %. Lite stays as the engine's one switch for every amp (`amp::setQuality`; a sound holding both sizes is built at the one asked for when it is loaded). Nothing switches it by itself yet and no control is drawn for it: if phase 7 finds late blocks at Full, the rule of 2.6 is one line.
2. **"Too heavy"** is more than **12 %** of real time for one amp, measured when the file is added (`amp::Library::heaviestPercent`): about twice what A1 Standard, the heaviest published shape, measures here (4.4 to 7.1 %). The measurement is the quietest of five short runs, made on the fast cores whatever thread asks, because a low-priority thread is kept on the slow cores, where everything costs twice as much. A made-up shape of about nine times A1 Standard's work measured 14 to 24 % and was refused.
3. **Resampling is needed** at other device rates (2.7). Not built.
4. **A device change costs nothing on the message thread:** models are always sized for pieces of 64 samples, whatever the device's block, so only a change of *rate* rebuilds them, and that goes through the loader thread (below).

### Phase 1: what is built

`Source/Amp.h`, `Source/Amp.cpp` (the amp, its files, its loader, its presets), `Source/AmpTest.cpp` (`--test-amp`). Wired in `Source/Engine.cpp/.h` (the library and the format; `pluginChoices`), `Source/Presets.cpp` (three branches), `Source/Remote.cpp` (the test copy's commands), `Source/Main.cpp` (`--test-amp`), `Source/Credits.cpp`.

**The signal**, in pieces of at most 64 samples whatever the device's block: input meter, the gate listening to the clean input, Boost (a low cut "Tight" and clean gain "Drive", crossfaded in by its switch), Gain, the amp sound, a 10 Hz high-pass that takes out the model's steady offset, the sound's own loudness figure evened to -18 dB, the gate's gain (after the model: an amp with much gain would lift a half-closed input straight back up), Bass (low shelf 150 Hz, 12 dB either way), Middle (550 Hz, 10 dB), Treble (shelf 2.2 kHz, 10 dB), Presence (shelf 5.2 kHz, 8 dB), the cab (`juce::dsp::Convolution`, the kind with no delay), Volume and Output, output meter. Mono in, mono out, 0 samples of delay reported.

**Parameters** (ordinary plugin parameters, so `/params`, `/values` and `param` work unchanged), in the groups the plan names: Levels (Input level, Gate, Gate on, Output level: the names shown, as the page and the glossary say them; the ids are `input` and `output`), Pedals (Boost, Drive, Tight), Amp (Gain, Bass, Middle, Treble, Presence, Volume), Cab (Cab). Knobs run 0 to 10 in hundredths. **Input** (added 2026-12-12, after the first build, for the amp page's Input knob): a level, -12 to +12 dB, 0 at the start, ramped over 30 ms as Output is. It is the first thing the instrument meets after the input meter: the gate listens after it, then the Boost, Gain and the amp sound, so it drives the amp harder or softer, and a gate threshold or a preset made on one guitar suits another once Input is set for it (the input knob of the amp plugins players know works this way). The input meter stays before it: the page holds the meter against a zone that is about the interface's level, and the knob must not move it. At 0 dB it multiplies by exactly 1: the amp is bit for bit the amp it was (`Tests/amp_engine.py` 11 holds fingerprints from the build before). **Not built: Mic position** (it needs cabs that come as sets of files; no such set exists yet, and a control the engine cannot back is not drawn).

**Input and Output level stay with the player** (the owner, 2026-12-12: "Keep with player"; Design/07 A8). A preset is the band's and holds the sound: the amp sound, the cab, every other knob and switch. `amp::savePreset` writes neither `input` nor `output`; `amp::loadPreset` leaves both as the player has them, whatever the file holds (a preset saved earlier holds an output and may hold an input: read past); "edited" (`sameSettings`) looks at neither, so turning them never marks a preset edited. Both stay in the amp's own settings (`createState`), so with the player in the band's file, scenes, kept settings and saved players, and a scene puts them back. **"Put my edited ... back"** (`presets::putBack` -> `amp::putBack`, from `Engine::putEditedBack`) puts back every knob as it was kept and leaves the two levels as the player has them now: what comes back is the sound a preset replaced, and the preset never moved the levels, so a level the player has set since is not undone. The phones go the same way (`preset` -> `presets::load` -> `amp::loadPreset`; `/params`' `presetEdited` -> `amp::presetEdited`). Where the Settings paragraph below says a preset is "the same element" and "edited" is "any difference from the file", read: but for these two. Message thread only.

**With no amp sound chosen the instrument is heard** through the gate, Boost, tone and cab, sample for sample when they are at rest (Design 07 A6 and A13 asked for this). **A sound that is not on this Mac is silence**, with `status()` saying "The amp sound "Crunch" is not on this Mac."; a missing cab plays without the cab and says so. The plugin itself is never "missing".

**Files** (2.4): `<data folder>/Amps/<sha-256>.nam` or `.wav`, with `index.xml` for the names. `amp::Library::add` checks on the loader thread and answers on the message thread with one sentence when it refuses: not a `.nam` or `.wav`; unreadable; more than one channel; a kind that touches the heap while it plays ("ConvNet", or a kind not yet measured: the architect's review, `docs/realtime-rules.md` 3.4); made for another rate; output that is not numbers; too heavy. A file already there is the same sound under the name it has. A sound whose `gear_type` says it includes its speaker switches Cab off when a person chooses it (and on again for the next that does not), never when settings are brought back. No bundled sounds and no `Resources/amps` yet. Adding files on the Mac: the page's **Add amp sounds...** / **Add cabs...** and drop (phase 5, section 5b).

**Settings**: one XML element, about 580 characters, `<LiveRoomAmp version amp ampName cab cabName preset gate ... cabOn/>`, written with fixed figures so the same settings are the same bytes. `input` is written only when it is not 0 dB, and no `input` means 0 dB: settings and presets from before the knob load as they are, are the same bytes when written again, and such a preset is not "edited" on loading. Handed back unchanged, nothing is loaded again (a scene recalled twice does not dip). **Presets** are the same element in `<data folder>/Amp presets/<name>.xml`; the settings carry the preset's name, and "edited" is any difference from the file. `presets::listFor`, `statusOf` and `load` branch for this plugin. **Owed to phase 5:** the Mac's two preset rows keep their list per plugin name for the life of the window (`PlayerScreen.cpp`, `StagePanel.cpp`), so a preset saved while the app runs will not be listed there until that is dropped on a change (`amp::Library::onChange` exists for sounds; presets need the same). **Done in phase 5 (2026-12-12):** both rows read the amp's list again each time they are drawn (`PlayerScreen::presetsOf`, the inspector's cache in `StagePanel.cpp`); `Tests/amp_page.py` section 9 saves one while the app runs and finds it listed. The phones' `/params` reads the list each time.

**Real-time design** (for the architect's review against `docs/realtime-rules.md`):

1. **Threads.** One loader thread for the app (`amp::Loader`, "Live Room amp loader", low priority, alive while the library is). It reads and builds models and cabs, checks added files, and frees what the audio thread has done with. Requests are made on the message thread only.
2. **The three slots** (`Slot<T>` in `Amp.cpp`, one for the model and one for the cab's response, in an `Exchange` shared by the processor and the loader's jobs, so a job finishing after the amp has gone still has somewhere to put its result). `incoming`: the loader stores with `exchange`, deleting what it displaces (a result nobody took). The audio thread takes it at the start of a block, only if `outgoing` is empty and no swap is under way. `outgoing`: the audio thread stores the model it has stopped using; the loader empties it every 20 ms for four seconds after any request, then once a second. The audio thread never frees, never allocates, never waits.
3. **A request overtaken is dropped**, not published: each request has a number, and the loader publishes under a mutex only if the number is still the latest. That mutex is taken by the loader and the message thread, never by the audio thread.
4. **The swap**: 10 ms down, the pointer changed between two pieces at zero gain, 10 ms up. Measured: the sound is below half level for 5.4 ms, and no step from one sample to the next is larger than the steady sound's own. The new model starts where it rests (its offset is measured after warming, on the loader thread), so it comes in without a thump.
5. **The cab.** JUCE's `Convolution` was read and measured, as 2.5 item 6 asks. `loadImpulseResponse (AudioBuffer&&, ...)` is wait-free, takes a buffer by move, and must be called in step with `process`: so the loader reads, trims (0.2 s at most, with a 5 ms fade) and scales the response (its energy to 1; JUCE's own normalising is 18 dB quieter and is off), hands the buffer through the cab's slot, and **the audio thread calls `loadImpulseResponse`** at the start of a block. JUCE builds the new engine on its own background thread (one `ConvolutionMessageQueue` shared by every amp), the old cab playing on meanwhile (up to a quarter of a second on the busy Mac), crosses over in 50 ms, and frees the old engine on that thread. **Measured: 0 heap calls on the processing thread** across a first cab, another cab, no cab, and Cab switched on and off. JUCE frees the old engine on the audio thread only if its queue of 256 is full, which would take 256 cab changes with its thread stalled. No three-slot swap was needed around it beyond the one that carries the buffer in.
6. **A change of rate** (`prepareToPlay`): what is on its way is dropped, the model in use is deleted there (the audio is stopped, as for any plugin), and the loader is asked again. This differs from 2.5 item 7, which sized models on the message thread: nothing is sized there now. A change of block size alone touches nothing.
7. **Knobs.** Gains are ramped (30 ms). Filter knobs are eased toward their value a step each piece, and the filter's coefficients are then glided to, a little each sample, across the piece: with coefficients jumped once a piece a full throw of Treble made steps four times the tone's own; glided, none (measured for every parameter: at most 1.2 times the steady sound's step).
8. **Bad numbers.** A piece whose model output is not finite is replaced by silence and counted (`badBlocks`); the same again after the cab, where everything with a memory is cleared. Denormals are off for the block.
9. **Meters and counters** are plain atomics (`inputPeak`, `outputPeak` read with `exchange (0)`; `bad`, `swaps`).
10. **Known and accepted for now:** `Processor::reset()` only sets a flag the next block reads (JUCE may call it from any thread). `AudioParameterBool::get()` and `AudioParameterFloat::get()` are atomic reads. The plugin's own window is JUCE's list of parameters, made on the message thread like any editor.

### The tests, and what they showed

- `python3 Tests/amp_bench.py` (and `--paced`, `--asan`): phase 0, above.
- `python3 Tests/amp_heap.py` (the architect's, 2026-12-12; a program of its own): heap calls on the processing thread from the first piece, for every kind of amp sound Core reads. None for WaveNet, LSTM, Linear, Sequential and SlimmableContainer; about 22 a piece for ConvNet, which the amp refuses.
- `python3 Tests/amp_engine.py` (the amp by hand inside a test copy: no device, no window, no sound): files accepted and refused; clean with no sound; a swap, three cab changes, every parameter thrown to its ends, blocks of 1 to 4096 samples, all with 0 heap calls on the processing thread and no click; the gate; settings byte for byte; presets; a missing sound; a model whose output is not numbers; 44.1 kHz and back; the costs.
- `python3 Tests/amp_band.py` (one muted test copy, an empty band): first in the list for guitars and basses and absent for the others; `/params` and `param`; files added and refused; heard with and without a sound; a swap while playing; saved, quit and launched with the same bytes and the same sound; not in `plugins.xml`; two scenes each way, again with nothing reloaded, and during a pretended take; No plugin and back, Tone King and Put back; a preset from a phone, edited, Put my edited settings back; a missing sound found again; a band take with its wet and dry tracks; six amps; pictures of the gear and the plugin list (looked at); the Credits text.

### Not checked

- Anything at 64 samples in the running engine, on the band's interface, with Superior Drummer, or on an idle Mac. Late blocks while one of six players changes amp (2.8's question for takes) at that size.
- The thread and address sanitizers on the app itself (the benchmark alone ran under the address sanitizer).
- Real amp sounds and real cabs: every file was made by a script. Whether -18 dB is the right loudness to even to, where Gain's and Volume's middles should sit, and how the tone controls sound are all untested by ear.
- The Credits window's look with the new section (its text was read; no picture was taken).
- The phones' pages with this plugin (only `/params` and the commands were read), and `docs/protocol.md` is unchanged: `amps`, `cabs`, `ampSound`, `cabSound` are phase 6. The commands in the test copy are not those.

## 5b. Phase 5 as built: the page (ux-designer, 2026-12-12)

The page itself only; the rooms' pictures (`ampItemFor` and the rest) and the phone are not in it. Spec: `Design/07-built-in-amp.md` (A3 as built), mockup `Design/mockups/amp.html`.

- **Code:** `Source/AmpPage.h/.cpp` is `amp::Processor`'s own editor, so it goes into the Stage beside the sidebar, or its own window, like any plugin's. Strip (INPUT LEVEL, GATE, OUTPUT LEVEL, meters at the edges), the chain (Pedals -> Amp -> Cab), the three pages on the stage-artist's pictures (`Assets/amp`, copied into the bundle's `Resources/amp`; the pictures are not in git), the empty and missing cards, the list, the adding panel, drops. Message thread only, apart from `Library::check` (the loader thread, as `add`).
- **Library:** sounds are listed in the order added; `check` (checks without copying), `rename`, `setLook` (`look` in `index.xml`, picture only); refusal sentences in A7's words.
- **Presets:** the sidebar's Preset row for the amp has ‹ ›, **Save as a new preset...**, **Save changes to X** (asks first when another player is on it), and the list is read again each time.
- **Not built:** mic positions (every cab is one file); the rooms' amp and cab pictures; the "1 to fix" count for a missing amp sound; Remove from the list.
- **Tests:** `Tests/amp_page.py`.

## 5c. Transpose (planned by the architect, 2026-12-12; built in the engine and reviewed the same day: section 12)

The owner asked for a Transpose control on Neural Amp Modeler, like Neural DSP's: the guitar's pitch moved by whole semitones before the amp, so a player can play songs in drop tunings without retuning. The owner said "Yes, build it" to a pitch shifter of our own: in the time domain, short windows, no third-party library, nothing downloaded. plugin-host built from this section (commits `3f0071f`, `62326ba`). Sections 1 to 11 are the plan as it was written; **section 12 says what was built, where it differs, and what the real-time review found.** Where the two differ, section 12 and the code are right.

**What the numbers below are.** The method was written out in plain Python and run on made-up signals (sines, plucked strings made by Karplus-Strong, power chords of three of them, a riff of eight muted hits a second): `docs/transpose-design-check.py`, no audio, nothing of the app. Every figure marked "design check" comes from it. It is not the C++, it has not met a real guitar, and nobody has listened to it. **`Tests/amp_transpose.py` has replaced it and the script is deleted (2026-12-12):** the test makes the same signals number for number and holds the script's 72 printed rows beside its own (468 figures, all the same). The script itself is in git: `git show ce8bf06:docs/transpose-design-check.py`.

### 1. Where it sits

`bad numbers out -> input meter -> Input level -> TRANSPOSE -> the gate listens -> Boost -> Gain -> amp sound -> the gate closes -> tone -> cab -> Volume, Output level`

- **After Input level, before the gate listens.** Confirmed. The gate then judges the very signal the amp is about to get, in time with it, so the gate behaves the same with Transpose on and off, and the delay Transpose adds stays inside one stage. Before the amp sound, as on the plugins players know: the amp distorts the lowered note, which is the sound of a guitar tuned down. After the amp it would shift the distortion's overtones and sound like an effect.
- **The input meter stays where it is: before Input level, so before Transpose.** It answers "is the interface's own gain set well?" (`docs/realtime-rules.md` 3.4). Transpose does not change level, so the meter would read the same either way; it must not come to depend on a setting.
- **The dry take is the guitar as played, not transposed** (it is tapped before the amp); the wet take is transposed. That is right: the dry take is the instrument. Whatever later plays a dry take through the amp again (phase 8) must carry the player's Transpose with the amp's settings, which it does: it is one of them.
- **In the code:** `Impl::piece`'s first loop is cut in two. Loop A: scrub, input peak, Input level, into a scratch piece. Then the transposer, in place (at 0 it only copies the piece into its ring and leaves it alone). Loop B: the gate's listening, Boost, Gain, as now. The arithmetic on each sample is unchanged, so at 0 the output is the same bytes as before the feature (test 9.2 holds it).

### 2. The parameter

| | |
|---|---|
| id, name | `transpose`, shown as **Transpose** |
| Range | -12 to +12 semitones, whole steps, 0 at the start |
| Kind | An `AudioParameterFloat` with a step of 1 (so `createState` and `setState`, which know floats and switches, keep it with no new branch), in a small subclass that answers `isDiscrete()` true. Text: "-2", "0", "+2"; label "semitones" |
| Place | Group **Levels**, after `output`: the list is Input level, Gate, Gate on, Output level, Transpose. `input` must stay first and `cabOn` last (`AmpTest.cpp` leans on both) |
| Audio thread | Read once for each piece, rounded to a whole number |

- **0 is off, exactly.** Nothing is multiplied, nothing is delayed, the samples are the ones that came in. The one thing that still runs is a copy of each piece into the transposer's ring (64 floats), so that there is real sound to start from the moment it is switched on. That is far below anything that can be measured beside one amp sound, and it is why switching on needs no fade from silence.
- **Phones need nothing new in `Remote.cpp` or `Assets/remote.html`** (read, not run). `describePlugin` lists every automatable parameter of the tree; one that is discrete with 2 to 64 steps is sent as a `choice` with its texts; the phone draws a choice of more than four as a list to pick from. So Transpose is a list of 25 entries in Levels, and `param` with `v = n / 24` sets it (`RangedAudioParameter` snaps to the step). A list and not a slider is also what the engine wants: a pick is one change, a dragged slider would pass through every semitone on the way. `docs/protocol.md`: no change.
- **Until the page has its control (T5 in section 8), only a phone or a scene can set it.** A guitar that is suddenly low with nothing on the desktop saying why is not to reach the band: no deploy between the engine and the page control.

### 3. Settings, presets, scenes

- **It is the player's, like Input level and Output level** (the owner; commit `6db8ec9`). `playersOwn` in `Amp.cpp` becomes `input`, `output`, `transpose`, and that one list is all four places: `savePreset` writes none of them, `loadPreset` and `putBack` leave the player's as it is now (`withLevelsAsNow`), `sameSettings` does not look, so picking a Transpose never marks a preset edited.
- **It is in the amp's own settings** (`createState`), so in the band's file, scenes, kept settings and saved players. A scene puts it back: a song in D comes with its scene.
- **Written only when it is not 0**, exactly as `input` is and for the same reason: settings written before the feature have none, and must still be the same bytes when written again (scene recall compares bytes). The four conditions in `docs/realtime-rules.md` 3.4 for `input` bind `transpose` word for word: one writer, `setState` gives a missing setting its start value, **the start value can never move from 0**, and this is not a general rule.
- **During a take** it changes like any knob (a scene that only changes the amp's settings is recalled during a take): the change is a 20 ms crossfade, nothing is loaded.

### 4. The method

One read tap on a ring of the input, moving at the pitch ratio `r = 2^(st/12)`, spliced by whole repeats of the sound. A class of its own, **`amp::Transposer` in `Source/AmpTranspose.h`**, with no JUCE in it, so that a small program can test it alone (as `Tests/amp_heap.cpp` tests Core):

```
void prepare (double rate) noexcept;        // clears. Nothing is allocated: everything is in the object
void setSemitones (int) noexcept;           // -12..12. Audio thread, at the start of a piece
void process (float* io, int n) noexcept;   // n <= 64. At 0 and settled: copies io into the ring, leaves io alone
bool active() const noexcept;               // false at 0 once the fade has ended
void clear() noexcept;                      // with the amp's other memories (reset)
// for tests, the audio thread's own, read between blocks: splices, forced splices, searches, attacks, the tap's delay
```

1. **The ring** holds the last 8192 samples of the input (after Input level). Written always.
2. **The tap** is `d` samples behind the newest sample. Each sample `d += 1 - r`: shifting down it falls behind, shifting up it catches up. It is read with a 4-point cubic. That alone is the pitch change, and it is exact.
3. **Down (r < 1): when the tap has fallen a whole repeat behind, it jumps forward by that repeat.** A try is made once `d - Dmin` reaches `want`. The repeat is searched among the jumps `Llo .. min (d - Dmin, Lmax)`: the 384 samples just played are compared with the 384 samples the same distance further on (normalised correlation; first on a copy thinned 4 to 1, then within 4 samples at the full rate, then between samples by a parabola, because the tap's place is fractional anyway). **Taken: the shortest jump that is a peak inside the searched range, at least 0.93, and within 0.05 of the best.** A peak at the very edge of what can be reached yet is not taken: 48 samples later it is tried again. That rule is what makes a sine come out a sine (the design check's first version, without it, was up to 20 cents out). After a good jump of `L`, `want = L + 8`.
4. **If no good repeat is found by `Lmax`,** the best there is is taken (a forced splice). This is where the artefacts live: sounds that do not repeat within `Lmax` (wide chords, noise).
5. **Up (r > 1): when the tap reaches `Dmin (r)` it jumps back** by a repeat found the same way among `Llo .. Lmax` (all of it is in the past, so one search). `Dmin (r) = 16 + X (r - 1)`: room for the old tap to keep running through the crossfade.
6. **A jump is a crossfade** of `X` samples between the old tap and the new one, raised cosine, the two weights adding to 1 (the two are the same sound a repeat apart, so they add in step). No search while one runs, and never two searches in one piece.
7. **Quiet** (the compared window under about -60 dBFS): no search, jump by `Llo`. So between notes the tap stays within a few milliseconds, and nothing is spent on hiss.
8. **At a picked attack the tap goes back to the shortest delay.** Every 16 samples the level of the last 64 is compared with the 256 that ended 160 earlier; a rise of about 8 dB (6 times the power) above a floor sends a new tap to `Don` = 112 samples behind (up: `max (112, Dmin + Llo)`), under a 96-sample crossfade, at most once in 30 ms. The jump is hidden by the attack it serves. Without it the design check's riff came out 2 to 27 ms late hit by hit, which is what a player feels as a sluggish, uneven guitar; with it, 2.5 to 4.5 ms on every chord hit. **Build it second, behind one constant, after 1 to 7 hold their figures.** The design check's detector misses a note picked again at the level it was already ringing at (it caught 4 of 9 single-note hits at -2, and its way of timing those attacks is rough); looking at the difference between neighbouring samples (a pick is bright) is the first thing to try, on real dry takes.
9. **On and off.** From 0: the tap starts at `Dmin` (up: `Dmin + Llo`) and a mix goes 0 to 1 over 20 ms: `x + mix * (shifted - x)`, as the Boost's switch does. To 0: the mix goes to 0 with the tap still running, then everything stops. Between two shifts that are not 0 the ratio simply changes: the tap's place is continuous, so there is no step in the sound; if the tap is now nearer than the new `Dmin`, it jumps at once.

| Constant (samples at 48 kHz; worked out from the rate in `prepare`) | Value | Why |
|---|---|---|
| Ring | 8192 | `Lmax` + the window + the largest delay, with room; a power of two |
| `Dmin` (down) | 16 | Room for the cubic and nothing more |
| `X`, a splice's crossfade | 192 (4 ms) | Short enough to sit inside one period of a low E |
| The compared window | 384 (8 ms) | Tells a low string's period from half of it |
| `Llo` | `max (96, (X + 96) * abs (1 - r))` | Never a jump so short that the next one is due before this crossfade is over |
| **`Lmax`, the longest jump** | **1200 (25 ms)** | See 5: the one constant that trades delay against clean low chords |
| A good match | 0.93 | Starting value |
| The on/off fade | 960 (20 ms) | |
| Attack: `Don`, its crossfade, the rise, the pause | 112, 96, 6 times the power, 1440 | Starting values; to be set on real takes |

The structure (1 to 9) and `Lmax` are the plan's. The other constants are starting values that plugin-host may move against the tests' figures, writing down what moved and why.

**Known weaknesses, accepted:** no filter against aliasing when shifting up (a guitar's signal has little above 12 kHz; measured in 9.1); the 4-point cubic dulls the very top slightly (it is in front of an amp); large shifts splice often (at +12 on a low E, a third of the time is crossfade) and sound like a pitch pedal, not like another guitar; open chords of many strings will flutter; after an attack an upward shift has less than a repeat of the new note to jump back into, so its first splice is poor (the design check: half of the splices forced on the riff at +2).

### 5. The delay it adds

At 0: none. Otherwise the delay is not one number. It runs up from `Dmin` as a note rings, to one repeat of what is being played, and jumps back. How far it runs depends on the note, hardly on the shift; the shift sets how fast (each sample, 5.6 % of a sample at -1, 11 % at -2, 25 % at -5, 50 % at -12, 100 % at +12).

| Played (design check, -1 to -5) | The delay runs between | On average |
|---|---|---|
| A picked attack, with step 8 (power chords, -2, -5, +2) | 2.5 to 4.5 ms | about 3 ms |
| The attack after a rest, without step 8 (by rule 7, not measured) | under 3 ms | |
| Low E ringing (82 Hz) | 0.7 and 13.6 ms | 7 ms |
| D string ringing (147 Hz) | 0.7 and 8.3 ms | 4 to 5 ms |
| High E ringing (330 Hz) | 0.7 and 4.5 ms | 2 to 3 ms |
| D5 power chord ringing (D3 A3 D4) | 0.7 and 15 ms | 8 ms |
| A5 ringing (A2 E3 A3) | 0.7 and 20 ms | 10 ms |
| E5 on the low E ringing (E2 B2 E3) | 0.7 and 26 ms | 13 to 15 ms |

- **With the shift:** shifting down by an octave adds about 2 ms (the tap falls back during the crossfade). Shifting up, the floor is `Dmin (r)`: 0.8 ms at +2, 2.3 ms at +7, 4.3 ms at +12. The ceiling for anything is `Dmin + Lmax` and a millisecond or two: about 28 ms down, 30 ms at +12.
- **Against the target of about 10 ms:** met where timing is felt, on attacks (step 8), and on average for ringing single notes. Not met at the top of a ringing low E's run (13.6 ms), nor while a low power chord rings (up to 20 to 26 ms): a power chord repeats only every two periods of its root, 24 ms on the low E, and a clean splice needs one whole repeat. **This is the trade, and it was looked at both ways.** With `Lmax` at 13 ms every splice of every power chord tried was forced, at matches averaging 0.54 to 0.74 and as low as 0.35 (expected to be heard as flutter going into the amp), and the average delay was no lower (8 to 11 ms). With 25 ms none was forced and every one matched at 0.97 or better. So: 25 ms, the attack carried by step 8, and the owner's ear decides between renders of both (section 10).
- **Pitch:** exact. Design check: 0.00 cents on sines at 82, 110 and 330 Hz and on plucked strings (82, 147, 330 Hz) against their own pitch, at all seven shifts; a sine comes out with everything else 60 to 110 dB below it; no forced splice on any single note. 988 Hz is in the test and was not in the design check.

### 6. What is reported as latency: nothing

**`getLatencySamples()` stays 0, also with Transpose on.** This is a written exception to "never hide a delay" (`docs/realtime-rules.md` 5), for these reasons:

- **What the engine does with a player's plugin latency today** (read in `juce_AudioProcessorGraph.cpp` and `Studio.cpp`): the graph reads every node's figure only when it builds a render sequence, which happens when the band's wiring changes (`Engine::rewire`), not when a plugin changes its figure; nothing in Live Room listens for that. It then delays every other path into the mixes to match, and `Studio::Impl::timerCallback` passes the total to the click. So a figure reported by one amp would make **all the other players' live sound and the click later by the same amount**, and it would happen as a step in everybody's headphones at some unrelated moment (the next time anyone's wiring changes), and again when Transpose goes back to 0.
- The delay is not one figure anyway (section 5).
- One player choosing a drop tuning must cost that player a few milliseconds, never the band.
- **Not hidden from us:** the transposer's tap delay is in `testDescribe` and the tests measure it. **Takes:** a wet take's `Take::shift` adds the plugin's reported figure (`Studio.cpp`, `record`), so a transposed wet take is not moved: its attacks sit about 3 ms after the dry take's. That is what was heard in the room, and it is left so. If it is ever to be lined up, add the attack figure (`Don` + half its crossfade, 160 samples) to the wet take's shift in that one place; not now.

### 7. Real-time rules for the build

`docs/realtime-rules.md` section 2 in full, and from 3.4:

- **No memory is asked for anywhere, `prepare` included.** The ring, the thinned copies for the search (at most 400 floats) and the fade tables are fixed-size members of `Transposer`, which lives in `Impl`.
- **All of it is the audio thread's own.** The only thing shared is one more parameter read as an atomic. No lock, no logging, no new thread, nothing for the sanitizer to find.
- **Bounded work.** Each sample: one write, one or two cubic reads, a few additions. A search: at most 300 jumps of 96 thinned samples and 9 of 384, about 35 000 multiply-adds, at most once in a piece. (As built: about 60 000, because each place needs its own window's energy as well as the product; measured inside the budget, section 12.) In the worst case (-12 on a sound with no repeat) a search every 96 samples.
- **Budget, to be measured (9.1):** on average under 1 % of a 64-sample piece's time at -1 to -5 and under 2 % at +-12; the worst piece under 40 microseconds (3 %). One amp sound at Full is 2.7 %. If it is over: thin 8 to 1 for the first pass before anything else.
- **Numbers.** The ring only ever holds finite samples (the scrub is before it). The correlation divides by the two windows' energy with a floor added; the quiet rule keeps it away from 0 over 0. `ScopedNoDenormals` covers the block.
- **The mix is advanced on every sample while the transposer is active, and the transposer is active until the mix has reached 0** (the rule the Input knob's review wrote down, and why the Boost needs its `skip`).
- **Reviewed by the architect against section 8 of the rules before it is merged**, and `docs/realtime-rules.md` sections 1 and 3.4 are brought up to date then.

### 8. Who builds what, in order

| Step | What | Who |
|---|---|---|
| T1 | `Source/AmpTranspose.h` (method steps 1 to 7 and 9) with `Tests/amp_transpose.cpp/.py`. Its figures against section 5. Then step 8, with the riff test | plugin-host |
| T2 | The listening files (9.1, last line) to the owner; `Lmax` settled | plugin-host renders, **the owner listens** |
| T3 | The parameter, the settings and presets, its place in `Impl::piece`, `--test-amp` and `Tests/amp_engine.py`, `Tests/amp_band.py` | plugin-host |
| T4 | Real-time review; the docs (`realtime-rules.md` 1 and 3.4, `architecture.md`, `nam-plan.md` "as built") | architect |
| T5 | The page's control and its words, then the beginner-advocate's pass | ux-designer |
| T6 | Six amps all transposed at 64 samples on the band's interface (`Tests/umc_six_amps.py`), with the owner's OK for the time on the interface | qa-tester |

T1 touches no file of the app that is built into it; T3 is the first change to `Amp.cpp`. No deploy before T5.

### 9. The tests plugin-host adds

All in `Tests/`. None makes a sound.

**9.1 `Tests/amp_transpose.py` with `Tests/amp_transpose.cpp`** (a program of its own built by the test with `clang++`, as `amp_heap.py` does; includes only `Source/AmpTranspose.h`; no test copy, no device). Pieces of 64, of 32, and of every length from 1 to 64.

- **Pitch.** A sine (82.41, 110, 329.63, 987.77 Hz) and a plucked string made in the program (the same three low ones) at -12, -5, -2, -1, +2, +7, +12. The output's frequency against the input's, both measured the same way: within 3 cents of `2^(st/12)`. (Design check: 0.00.)
- **Clean.** A sine in: everything that is not the sine at least 55 dB below it at -1 to -5, at least 40 dB at the other shifts. Plucked strings and the three power chords at -1 to -5: no forced splice, every match at least 0.9.
- **Delay.** The tap's delay, least, most and average, for every case, printed and held under: low E at most 14 ms (15 at -12), E5 chord at most 27 ms, anything at most `Dmin + Lmax` + 4 ms. The riff (eight muted hits a second, single low E and E5 chord, at -2, -5, +2): every chord attack out within 5 ms; the single-note figures printed, and held once the detector is set.
- **0 is untouched.** At 0 from the first piece, and again after -5 then 0 once 20 ms have passed: every sample of `io` the same bits as went in, and `active()` false.
- **Numbers.** Silence, a steady offset, full-scale square, noise, a signal at 1e-39, each at -12, -2 and +12 for 10 s: every sample finite, none a denormal, none beyond 1.5 times the input's largest.
- **No heap call** on the processing thread from the first piece, through a shift changed every 50 ms and all the inputs above (`malloc_logger`, as `amp_heap.cpp` counts). 0 is the rule.
- **Cost.** Time for each piece over 20 s of plucked string, chord and noise at -1, -5, -12, +12 and 0: average and worst, against the budget in section 7; at 0, no more than the copy.
- **No click when switched.** A 110 Hz sine and a plucked string, the shift changed 0, -2, -5, 0, +7, 0 every 300 ms and at 200 places chosen by a fixed seed inside pieces: the largest step from one sample to the next never more than twice that of the steady shifted sound.
- **Aliasing going up.** A plucked high E at +12: what lands below 12 kHz that is not a partial of the note, printed (accepted, not a rule yet).
- **For the owner's ears, not played by the test:** it writes `.wav` files into the test's work folder (never the repo): the plucked strings, chords and riff at -2 and -5 with `Lmax` 25 ms and 13 ms, with and without step 8; and, given the path of a dry guitar take as an argument, the same from that. Real takes are what settle `Lmax` and the detector.

**9.2 `--test-amp` (`Source/AmpTest.cpp`) and `Tests/amp_engine.py`**, the amp whole, offline:

- **First, before `Amp.cpp` is touched:** a fixed run (a made-up amp sound from a fixed seed, a cab, the knobs off their middles, noise and a tone in, blocks of 64 and of odd lengths) gives its print (`printOf`), and that print is written into the test. After the feature it must be the same print at Transpose 0: **0 is the same bytes as the build before.**
- The parameter: there, `transpose`, -12 to 12, 25 steps, discrete, 0 at the start, its texts; `input` still first, `cabOn` still last.
- Settings: not written at 0; written at -2 and read back; settings without it give 0 with the knob at -5 before; the same bytes there and back.
- Presets, the tests of `6db8ec9` again for the third setting: a saved preset holds none; a file made by hand with `transpose="-3.00"` is read past; loading leaves the player's; picking one never marks edited; put back leaves it as now; a scene puts it back.
- At -5 and +7 through the whole amp: heap calls 0 (the count the test already makes), `latency` 0, bad blocks 0, in blocks of 32 and 64 and pieces of 1 to 64.
- Switched under a tone through the whole amp: no step (as the amp-sound swap is tested).

**9.3 `Tests/amp_band.py`** (one muted test copy): `/params` lists Transpose last in Levels, as a `choice` of 25 with "0" in the middle; `param` sets -2 and `/values` and the settings say so; two scenes (0 and -2) each put it back; `preset` leaves it; `presetEdited` stays false; `graphLatency` in `/state.studio` is what it was with Transpose on; no late block more than before while it is switched.

**Not covered by any of this:** how it sounds. Only the listening files and then a test copy with a guitar can say, and both need the owner.

### 10. Not built now

- **The control on the page.** ux-designer designs it once T3 is in (where on the strip, the words, whether it says what the open strings become), then the beginner-advocate reads it. Nothing is drawn before the engine part exists.
- Cents (fine tuning), a different shift for each string, a harmony (the shifted sound beside the played one), a capo display.
- A tuner that knows about it. A tuner, when there is one, listens before Transpose: it tunes the guitar, not the amp.
- Lining up wet takes (section 6). Reporting latency. Any rate but 48 kHz (the amp plays only there).
- A filter against aliasing for upward shifts, unless 9.1 shows it is needed.
- Basses below a low E (41 Hz, a 24 ms period) are just inside `Lmax`; a five-string's low B (32 ms) is not, and will flutter on its lowest notes.

### 11. For the owner

1. **Hear it before it is wired in (T2).** Two renders of the same playing: jumps up to 25 ms (clean low power chords, which then trail by up to 25 ms while they ring) and up to 13 ms (tighter, but low power chords flutter). The plan takes 25 ms. Best made from one of the band's own dry guitar takes: say which take may be read (it is only read).
2. **The delay is small on attacks and larger on ringing low notes** (section 5). That is the nature of doing this without a library and without a long window. If a guitar and a test copy show that it is felt, the answer is `Lmax` and the attack detector, not a different place in the chain.
3. **Bass:** fine down to a four-string's low E, not a five-string's low B. Say if a five-string matters.
4. **A transposed wet take is not lined up with its dry take** (about 3 ms on attacks; section 6). Left as heard in the room unless the owner wants otherwise.

### 12. As built, and the real-time review (T4; architect, 2026-12-12)

**Verdict: safe.** No defect was found in anything that runs on the audio thread, and nothing in `Source/` has to change. Two things are asked for, neither in the audio code: one test's limit is changed (see "The click limit"), and the amp is not deployed before its page has the control (see "The phones"). Reviewed: commits `3f0071f` (`Source/AmpTranspose.h`, `Tests/amp_transpose.*`) and `62326ba` (`Amp.cpp`, `Amp.h`, `AmpTest.cpp`, `Tests/amp_engine.py`, `Tests/amp_band.py`). The owner chose the long match: `longestJumpMs` 25, the attack reset on.

**What was read:** both commits; `AmpTranspose.h` whole; `Impl::prepare`, `Impl::piece`, `Processor::processBlock`, `prepareToPlay` and `reset`; the parameter, the settings and `playersOwn`; `Remote::describePlugin`; JUCE's `AudioParameterFloat` and `roundToInt`.

**What was run, by the review itself, on this Mac:**

| | |
|---|---|
| `Tests/amp_transpose.py` | ALL PASS, 72 checks. Pitch 0.00 cents; heap calls 0 in 186 555 pieces; `pinned` 0; the same bits in pieces of 1, 32, 64 and 1 to 64; the design check's 468 figures held |
| `Tests/amp_engine.py` | ALL PASS, 179 checks. At 0 the fixed run's print is `b479ae159e0831ec`, as in the build before; heap calls 0, latency 0, bad blocks 0 at -5 and +7 through the whole amp |
| `Tests/amp_band.py` (one muted test copy; nothing else was running, nothing was left running) | ALL PASS, 122 checks. Six amps at Full with cabs, each transposed and switched 59 times: 0 late blocks, 0 device overruns, the graph's latency 0 before and after a rewire. Its device block is 512 samples, not 64: that is T6 |
| A fuzz of `amp::Transposer` alone, written for the review and not kept (720 million samples in pieces of 1 and of 1 to 64; device rates of 22.05, 44.1, 48, 96 and 192 kHz; the shift changed 33 million times, some runs every one to three samples; `clear` 84 000 times; sines, noise, silence, steady offsets, squares, chords, bursts, and now and then an infinity, a not-a-number and a sample of 3e38) | `pinned` 0. No tap nearer the newest sample than 16 samples at 48 kHz (the cubic needs 2). The farthest 28.3 ms. Never two searches within 64 samples. Every sample out a number, but for the few that read the 3e38 (see "Accepted") |

**The figures as built** (this Mac, a fast core):

- **Memory:** the object is 41 kB, all of it its own, inside `Impl`. Nothing is allocated anywhere, `prepare` and `clear` included.
- **Cost of a 64-sample piece (1333 microseconds):** 0.015 at 0 (the copy). On: 0.4 to 2.2 on average (0.03 to 0.16 %; the plan's budget was 1 to 2 %). The worst piece, one with a search in it: 8 to 11 on strings and chords, 19 on noise (1.4 %; the budget was 40). Through the whole amp on a tone it adds 0.2 to 0.3 to an amp of 37.
- **A search is about 60 000 multiply-adds, not 35 000:** the plan counted the product of the two windows and forgot that each place also needs its own window's energy. Accepted as measured. If T6 ever shows it matters, the energy can be kept as a running sum (half the work), or the first pass thinned 8 to 1; either changes the sums' rounding, so the design check's rows in `Tests/amp_transpose.py` would have to be made again. Not now.
- **Delay:** as section 5. Low E ringing up to 13.6 ms (14.6 at -12), the E5 chord up to 25.8 ms, anything at most 28.3 ms; a picked chord attack out within 2.3 to 4.5 ms.

**The eight places where the build differs from the plan, judged:**

| # | What was built | Verdict |
|---|---|---|
| 1 | A change between two shifts that are not 0 waits for a crossfade that is running to end (4 ms at most; also for the 64 samples of rule 3) | **Right.** It is what keeps `setRatio` from ever running during a crossfade, so the two taps' speeds never change under them. It cannot wait for ever: the wait is looked at first on the first sample after any crossfade. 4 ms on a pick from a list is not felt |
| 2 | The jump "at once" (step 9) is longer by however much nearer the tap stands than the new shift allows, and through that crossfade the tap that is leaving keeps its old speed | **Right, and needed: the plan's step 9 was wrong here.** A tap 16 samples behind, given +12's speed, would run 176 samples past the newest sample before its crossfade ended. With the old speed it ends about 16 samples behind at worst, and the new tap lands where +12's own jump would have put it. Checked by reading every pair of directions and by the fuzz |
| 3 | Two searches are never nearer than 64 samples | **Right.** Without it a change of shift could search in the same piece as a search that had just failed. It can never hold back a jump that is due: after any jump shifting up there are 192 samples of crossfade, and a tap started fresh needs at least 288 samples to reach its nearest place. The fuzz found none nearer |
| 4 | A last guard (`pin`) holds a tap 2 samples behind the newest, or at the far end, and counts it | **Keep.** It is two comparisons a sample, makes no step (a held tap moves with the input) and is 0 in every test and in the fuzz. If `pinned` is ever not 0 a rule above it is broken: treat it as a defect, not as the guard working |
| 5 | `getNumSteps()` is overridden as well as `isDiscrete()` | **Right; the plan was wrong.** `AudioParameterFloat` answers with a continuous knob's count whatever its step, and `Remote::describePlugin` (and `PluginPedals`) ask for both. 25 |
| 6 | A sample that is not a number goes into the ring as silence | **Right.** Input level stands between the amp's own scrub and the ring. It is what makes "the ring only holds numbers" true, and the search's sums and the taps' places depend on it |
| 7 | `--test-amp` section 7 resets both amps before it compares their sound | **Right.** With Transpose on, where the tap stands depends on everything played before, as any effect with a memory does. Two amps with the same settings sound alike from the same start; the test now says exactly that |
| 8 | A search is about 60 000 multiply-adds | **Accepted** (above) |

**The click limit.** Two questions were under one number.

- **Does the shifter make a step when the shift changes? No, and this is the click rule.** With no amp sound, 13 changes under a tone: at most 1.01 times the steady tone's own largest step (limit 1.1, `--test-amp`). Alone, at 200 places in a sine, in strings and in chords: at most 1.11 (limit 2, `Tests/amp_transpose.py`). A real click is far outside either: a 240 Hz tone's own step is 3 % of its height, so a break of a tenth of its height is 4 times. These two limits stay.
- **Through an amp sound** twelve of the 13 changes were at most 1.07 and one, -12 to +1, was 1.54, against a limit of 1.6 that plugin-host took from the amp-sound swap's test. The shifter's output at that change is the same samples as in the run with no amp sound (it stands before the amp sound and knows nothing of it), and there it is 1.00. So the 1.54 is made after the shifter. The review tried it outside the amp: the same made-up A2 amp sound (Full, loaded as the amp loads it), the 240 Hz tone, the change made at 40 different places in the tone, and beside the shifter a tone that makes the same change of pitch by itself, with no shifter at all:

| Into the amp sound (worst of 40 places) | -12 to +1 | -5 to -2 | -12 to +12 | +7 to -12 |
|---|---|---|---|---|
| The shifter as built (the tap's speed changes at one sample) | 1.67 | 1.28 | 1.01 | 0.99 |
| No shifter: a tone whose pitch changes at one sample, its wave unbroken | 1.71 | 1.28 | 1.01 | 1.02 |
| No shifter: the pitch glided over 4 ms | 1.72 | 1.27 | 1.01 | 1.00 |
| No shifter: the pitch glided over 20 ms | 1.44 | 1.27 | 1.01 | 1.09 |

  It is the amp sound's own answer to a pitch that moves, the same with no shifter in the path, and smoothing the change over 4 ms does nothing to it. The test's 1.54 was under 1.6 only because of where in the tone it happens to make that change; at other places it is 1.67.
- **Decided: 1.6 is not the right limit for that line, and it is not a click.** The line through an amp sound becomes a coarse guard at **2.0** (the plan's own figure in 9.1), with a sentence beside it saying that the click rule is the line above it and that the amp sound's own answer to a moving pitch reaches 1.7. If it ever fails while the line with no amp sound still passes, it is the made-up amp sound, not the shifter.
- **Decided: no crossfade between two shifts.** The tap's place is continuous, so the wave has no break, and that is all a crossfade could give. A crossfade would run two taps at two speeds from the same place: over 4 ms they drift up to half a period apart (108 samples for -12 to +1 against the tone's 200) and are added out of step, a dip where there is now only a bend. It would also bring back the hazard of deviation 2: a second tap at a faster speed needs room in front of it. And a tuning is picked between songs or comes with a scene, not while a chord rings. Where the tap does have to jump (deviation 2) it already crossfades.

**The phones.** `/params` lists Transpose (Levels, a `choice` of 25, "-12" to "+12", "semitones") from this build on, with no change to `Remote.cpp` or `Assets/remote.html`, before the amp's own page has the control. **Acceptable on one condition, which section 2 already set: no `./deploy.sh` from a tree that has `62326ba` until T5 is in.** Until then a phone or a scene could lower a guitar with nothing on the Mac saying why. No deploy is planned before T5. Nothing was added to hide it meanwhile: hiding it would be code to add and take out again, and the tests need it listed.

**The usual list (`docs/realtime-rules.md` 8):**

- **Allocation, locks, logging, system calls:** none. Read, and measured: heap calls 0 from the first piece, alone and through the whole amp. `prepare` (cosines, 25 powers) is not on the audio thread; `clear` on the audio thread (a `reset`) is a `memset` of 32 kB, bounded.
- **What is shared between threads:** the parameter, read once a piece (`AudioParameterFloat::get`, a lock-free atomic), and `Processor::transposeTap`, an `atomic<float>` the audio thread writes once a piece while Transpose runs and once after, read by tests only; relaxed on both sides is right, it is one value with nothing to keep in step with. Everything else in `Transposer` is the audio thread's own. `prepare` runs only where the amp's does, never beside a block (3.4's standing condition).
- **A parameter that is not a number** (a settings file changed by hand): `roundToInt` gives 0 for it and `setSemitones` clamps to -12..12, so nothing out of range reaches `ratios`.
- **Bad numbers:** the ring holds numbers only (deviation 6). The correlations divide by `sqrt (energy x energy + 1e-12)`, never by 0; silence and a steady value were run (the quiet rule takes silence; a steady value is a forced splice between equal samples). If the sums overflow (samples beyond 1e18) the scores are not numbers, every comparison with them is false, and the search falls through to a place inside its range: a tap's place is always a number.
- **Denormals:** nothing in it feeds back, so it makes none of its own; `ScopedNoDenormals` in `processBlock` covers what comes in. The test runs flushed, as the amp does.
- **Reset and prepare:** `prepare` clears and starts fully on or fully off at the shift the knob has, with no fade, as the amp's other knobs are snapped there. `reset` empties the ring on the audio thread and keeps the shift.
- **Block sizes:** the same bits in pieces of 1, 32, 64 and 1 to 64, alone and through the amp (the tap in the same place to the last bit). A change is taken at the start of a piece, as every parameter's is.
- **Other rates:** the constants scale between 32 and 96 kHz; beyond those they are held at the ends (at 192 kHz every time is half as long; memory is safe at any rate, every index into the ring is masked and the scratch is sized for 96 kHz). With an amp sound the amp is silent away from 48 kHz anyway; with none, the transposed instrument is heard, and 44.1 and 96 kHz are tested for pitch.
- **Ramps:** the 20 ms mix is advanced on every sample while the transposer runs, and it runs until the mix is at 0. Loop A's and loop B's arithmetic is unchanged, which the print at 0 holds.
- **Latency:** 0 reported, on purpose (section 6). The graph's latency is unchanged with six on.

**Accepted, and why:**

- **A sample beyond about 1e37 that is still a number** comes out of the cubic as a few samples that are not numbers. It is the case the Input knob's review already accepted (an interface gives samples within 1): the amp's last look makes that piece silence and counts it, and the transposer mends itself, since the sample leaves the ring after 8192 samples and no tap's place was touched.
- **A `reset` while Transpose is on** is silence for as long as the tap stands behind (0.3 ms shifting down, up to 10 ms at +12), then the sound comes in with no fade. A reset is the host saying "from nothing"; the amp's filters do the same.
- **The work comes in lumps.** Six players' searches can fall in the same piece: about 115 microseconds, 9 % of a 64-sample piece, on top of six amp sounds at 17 %. Rare, and inside what the block has, but only T6 on the band's interface can say so.
- **A transposed wet take sits about 3 ms after its dry take on attacks** (section 6). Unchanged.

**Not checked:** how it sounds (nobody has played a guitar through this build; the listening files were made, and the owner chose 25 ms from them); the band's interface at 64 samples with six transposed amps and Superior Drummer (T6); a thread-sanitizer run (nothing new is shared but the two atomics above); a phone in the hand; the installed app.

**For plugin-host (tests and comments only; nothing in the audio code):**

1. `Tests/amp_engine.py`, section 12, the line `('changedThroughAnAmp', 'through an amp sound', 1.6)`: make the limit 2.0 and say beside it what "The click limit" above says. `changedClean` stays at 1.1.
2. `docs/transpose-design-check.py` is deleted. Its name is still in comments and one printed line: `Tests/amp_transpose.py` (lines 4, 38, 310), `Tests/amp_transpose.cpp` (3, 121), `Tests/ndsp_transpose.cpp` (91). Say there that it is in git at `ce8bf06` and that `DESIGN_CHECK` holds what it printed.

**For the ux-designer (T5):**

- The control picks a value; it does not sweep. Each change is safe and makes no click of the shifter's, but a held note through an amp sound is heard to move, and a drag through twelve semitones is twelve of those.
- The page must show plainly when Transpose is not 0. That, and only that, lifts the no-deploy condition.
- It may be changed during a take (section 3). Nothing is loaded.

**For the pedal board (5d, step P3), which cuts the same loop:**

- The transposer stays exactly where it is: loop A, the transposer in place on `pre`, then the gate's listening. P3 cuts only what follows the gate's listening. No stage of the board may read the piece before the transposer has written it.
- Before the loop is cut, take a second print of 9.2's fixed run at Transpose -5 from the build as it is now, and hold it through P3 beside the print at 0 (5d section 11).
- `reset` must go on clearing the transposer when it comes to clear the board's stages as well.
- `playersOwn` stays `input`, `output`, `transpose`. The board is a preset's (5d 7.3) and does not join that list.
- The band's count of what it can play (5d 3) counts averages; Transpose's lumps are beside it (5d 3, last line).

## 5d. Pedals of the band's own (planned by the architect, 2026-12-12; the engine built, P3, and reviewed, P4: section 15; what the review asked for is in, P4a: section 15a; a file's cost on a slowed Mac decided, 15b, built, P4b, and read, 15c; the Mac's page is built, P6; the phones are built, P5, and read: section 15d, safe, the page to be drawn once before the deploy)

The owner asked for players to add their own pedals to the Pedals page, and said yes to it in these words: "let's make it so that there is an edit button on the pedals page. Once there you will see an outline of a pedal with a + in the middle where you can add a pedal (as well as a way to remove pedals). when you click in the outline you will get the ability to either pick from saved pedal or upload a pedal file. Uploading a file will take you though the process of creating a new pedal which will let the user pick the name (defaulted to the NAM name) Choose some knob types, pedal color, etc."

An added pedal is a `.nam` file made from a real pedal, played before the amp sound. This section is the engine, the data and the limits, written before the ux-designer designs the screens. **Sections 1 to 14 are the plan as it was written, before anything was built; section 15 says what was built, where it differs, and what the review asks for.** It takes back section 3.1's "No pedal as a second NAM model yet" and phase 8's "A pedal as a second amp sound".

**What the numbers are.** Every cost is 5a's, measured there on a busy Mac with made-up sounds. Nothing was measured for this section, nothing was downloaded, and no real pedal file has been played. Where a figure is a starting value it says so.

**The owner's answers (2026-12-12), after reading section 14:** the Boost can be moved and taken off (section 2); a preset holds the board (7.3); paint comes from a set of about twelve tried paints, not any colour (section 10; `Design/07-built-in-amp.md` A17.6 has the twelve to try); and deleting a saved pedal is in the first version ("Yes, from the start"), with a warning when a board, a preset or a scene still uses it (7.5). Section 14a lists what is answered and what is still open.

**Order of work.** Transpose (5c) is in `Amp.cpp` (T3) and reviewed (T4, 5c section 12: safe), so the engine part of this section (P3) may start. Both cut the same loop in `Impl::piece` and touch the same lists of settings; what T4 asks of P3 is in 5c section 12, "For the pedal board".

### 1. The decisions in one page

1. **The board.** A player's amp has a board of up to four pedals in a row, left to right in the order the sound passes through them: the Boost and up to **three** added pedals. The board sits where the Boost sits today: after the gate listens, before Gain.
2. **The Boost is one of the pedals.** It can be moved along the board, taken off and put back (it is always first in the list of saved pedals, marked as built in). A band that never opens Edit has the board it has today, the Boost alone, and the amp is the same bytes as before.
3. **Room is limited for the whole band, and the engine keeps the count.** Each added pedal costs about what an amp sound costs. The band has one figure for all amp sounds and pedals together (starting value 30 % of a 64-sample piece, 3.3); amp sounds are always played, pedals are played while there is room. A pedal that does not fit is not put on the board, and the page says what to do.
4. **A pedal file that holds two sizes plays at the smaller one, always** (3.4). That is a fifth of the cost. To be confirmed by the owner's ear.
5. **Changing the board while playing is the 20 ms dip the amp sound already has.** Everything on a board is built on the loader thread and handed over whole. A footswitch is a 30 ms fade, never a dip.
6. **The knobs: one fixed rule.** Every added pedal has **Level**. Its maker may add any of **Drive**, **Tone** and **Blend**. Those four are everything, each is real processing of ours around the file, and each has one fixed meaning. No other knob can be put on a pedal and no knob can be given another word (section 5).
7. **Saved pedals are the band's**, like amp sounds and presets: `<data folder>/Pedals/`, each file under its fingerprint, with the look beside it. A player's board is part of the amp's settings, so it is in the band's file, scenes, kept settings, saved players and presets with no new code path.
8. **A preset holds the board.** A pedal in front of the amp is part of the sound.
9. **A pedal that is not on this Mac is passed by, not silence**, as a missing cab is.
10. **Phones** switch and turn the pedals from the first build through the list they already have. Making, adding, removing and deleting pedals is the computer's.
11. **A saved pedal can be deleted** (7.5). It is taken off every board that has it, at once, never during a take; presets, scenes and other stored settings that name it are left as they are and play without it, as for a pedal that is missing.

The trades, said plainly. Stability over freedom: a per-player cap and a band-wide count, because one player's pedals must never cost the band a dropout. Simplicity over speed: a change to the board builds every pedal on it again (tens of milliseconds on the loader thread) rather than keeping some and tracking which. Honesty over likeness: a pedal's knobs are ours and few; the real pedal's own knobs were fixed when the file was made.

### 2. Where the pedals sit

`bad numbers out -> input meter -> Input level -> Transpose -> the gate listens -> THE BOARD (the Boost and the added pedals, in the board's order) -> Gain -> amp sound -> the gate closes -> tone -> cab -> Volume, Output level`

- **After the gate listens.** The gate must judge the clean guitar. A compressor or an overdrive in front of it would lift the hiss toward the threshold and make one threshold mean different things with a pedal on and off.
- **Before the gate closes.** The gate's gain is applied after the amp sound, so it also closes on whatever hiss the pedals add. Nothing new is needed.
- **Before Gain and the amp sound**, as pedals stand before an amp. A pedal hits the amp harder or softer, and the amp sound answers as the amp would.
- **The Boost is one stage among the others.** Before an overdrive it drives the pedal and takes the boom out before the pedal clips; after it, it lifts what goes into the amp. Both are what players do with a real boost, and both cost the engine the same. One rule for every pedal on the page (move it, take it off) is also easier for a beginner than one pedal that cannot be touched.
- **Taking the Boost off** switches it off (`boostOn` to off) and takes it out of the order; its Drive and Tight stay as they were for when it is put back. Put back by a person, it comes back switched on, as every pedal a person puts on the board does (section 6; `Design/07-built-in-amp.md` A17).
- **A pedal may be on a board once.**
- **The takes.** The dry take is tapped before the amp, so it has no pedals in it; the wet take has them. Nothing changes.
- **With no amp sound chosen** the pedals are heard through the tone controls and the cab, as the Boost is today.
- **In the code.** After T3, `Impl::piece` has loop A (scrub, meter, Input level), the transposer, and loop B (the gate's listening, the Boost, Gain). Loop B is cut in three: the gate's listening; then the board's stages in order, each over the whole piece; then Gain. The Boost's stage is its present arithmetic, sample for sample, moved into a loop of its own. **With the board as it starts (the Boost alone) the output is the same bytes as before:** the print that 5c 9.2 writes into `--test-amp` must still hold.

### 3. How many

**3.1 What a pedal costs** (5a, the model alone, flat out on one fast core, a piece of 64 samples; a pedal is a model and a few multiplications):

| The file's kind | One pedal | Three |
|---|---|---|
| A2, played at its smaller size (3.4) | 0.35 to 0.5 % | about 1.5 % |
| A2 at Full, if the owner prefers it | 2.6 to 2.8 % | about 8 % |
| A1 Standard | 3.2 to 5.4 % | 10 to 16 % |
| A1 Lite, Feather, Nano | 2.6, 1.2, 0.8 to 1.0 % | 8, 4, 3 % |

The pedal's own Level, Drive, Tone and Blend are under a microsecond together (5a: "Gate, tone and levels alone: under 1 us").

**3.2 For each player: three added pedals**, four places with the Boost. Four pedals before the amp is what the amp plugins players know have; four fit the page in one row at the Boost's size (section 10); and the phone's list stays short. The engine has three places for added pedals, fixed when the amp is made (5.3).

**3.3 For the band: one count.**

- **What is counted:** every amp in the band's graph: its amp sound, and every added pedal on its board, **on or off**. A footswitch pressed in the middle of a song must never be the thing that makes the band drop out, so a pedal has its room from the moment it is on the board.
- **The figure:** each file's cost as measured on this Mac when it was added (`costPercentOf`, the share of a 64-sample piece on a fast core), added up. **The band's limit is 30, a starting value.** **(22 from the first deploy until P7, decided 2026-12-13 in 5e section 18: eight tenths of the 28.04 that passed on the Mac's own output. P7 may raise it, to 30 at most.)** Why 30: six A2 amp sounds at Full are about 17, three two-size pedals each for all six players are about 9 more, so a whole band on current files fits with room to spare; and 30 % of the piece for the models leaves 70 % for Superior Drummer, the cabs, the mixes and the slack macOS needs. It is one constant (`amp::Library::bandRoom`), and **it is set for good only by the measurement of step P7** (six amps with pedals up to the limit, 64 samples, the band's interface, Superior Drummer beside them, no late block in ten minutes). 5a's warning stands: nothing has yet been measured at 64 samples on the interface.
- **Amp sounds are always played.** They are counted, never refused: an instrument without its amp sound is silent. **Pedals are played while there is room.** A band of six on the older, heavier amp sounds (six A1 Standard: 19 to 32) has little or no room for pedals; the page then says to use smaller versions.
- **Who keeps the count:** `amp::Library` (there is one for the app, and every amp already holds it). Each `amp::Processor` tells it what it plays whenever that changes, and when it goes away. Message thread only. The audio thread knows nothing of it: a pedal that was given no room is simply never built.
- **Room once given is kept.** A pedal that is playing is not taken away because somebody else changed something. A player who chooses a heavier amp sound may take the band over the limit; that is allowed, and `Library::overFull()` says so for the engine's health line (the words and the place are the ux-designer's).
- **A pedal with no room:**
  - *put on by a person* (the page's Edit): the board does not change, and the answer says why. Words to start from: "No room for Green Drive: the band's amp sounds and pedals are at what this computer can play safely. Take a pedal off a board, or use a smaller version of this pedal (often called lite, feather or nano)."
  - *brought by settings* (a scene, a preset, the band's file, a saved player): the settings are taken whole, the pedal stays on the board, is **passed by**, and is shown so with the same sentence. It is tried again when that player's board is next set, or by a press on the page; never by itself in the middle of a song.
  - Players are served in the order they ask. Loading a band, that is the band's order, each board from left to right.
- **A file's cost is kept** in the index (`cost`), measured as the file plays (at the smaller size for a pedal that has two). **How it is measured was decided by the review (section 15, "The band's room"): as first built, the same file read up to three times too high, and differently each time.** It is this Mac's figure. A sound with none (added before this, or a folder brought from another Mac without its index) counts as 3 until the loader has measured it, one file at a time, when the app starts. A folder brought from a faster Mac keeps the faster Mac's figures; accepted for now.
- **Transpose** (5c) is counted as 1 while it is not 0, never refused. Measured (5c section 12): 0.03 to 0.16 % of a 64-sample piece on average, but its work comes in lumps: the worst piece is 19 microseconds (1.4 %) for one amp, when a search falls in it, and six players' searches can fall in one piece (about 115 microseconds, 9 %). The 1 is for the lump, not the average. `bandRoom` must leave that much slack whatever the count says; P7 measures it with Transpose on.

**3.4 A file that is too heavy, and smaller versions.**

- **The checks on arrival are the amp sound's, unchanged** (`checkAndCopy`, `loadNam`): readable, mono, made for 48 kHz, a kind that plays without the heap (`kindPlaysLive`: "ConvNet" and any kind not yet measured are refused), output that is numbers, and no more than 12 % alone (`heaviestPercent`). One bar for amp sounds and pedals: one rule, one sentence. Words to start from: "This pedal is too heavy to play live with a whole band. Look for a smaller version of it (often called lite, feather or nano), or choose another."
- **The smaller-version advice applies to pedals more than to amps.** A pedal is a simpler thing than an amp, small versions of pedal files are common, and it is the amp sound after it that does most of the tone. It is said in both refusals: too heavy alone, and no room in the band.
- **Two sizes in one file (the A2 kind): the pedal plays at the smaller, always.** Not "the larger when there is room": a pedal must not sound different because another player added one. This is separate from `amp::setQuality`, which stays the one switch for amp sounds. The trade: some of the file's accuracy, not yet heard by anyone, for a fifth of the cost. **For the owner's ear** once a real two-size pedal file is at hand (section 14).
- **What the file says it is** (its `gear_type`) is read and kept. A file that says it is an amp, or includes a speaker, is not refused as a pedal (the field is often empty or wrong), but the check's answer carries it so the page can ask "This file says it is an amp. Add it to the amp sounds instead?"

### 4. Changing the board while a player plays

Reused whole from 2.5 and 5a: the loader thread, the three slots, the 10 ms down and 10 ms up. What is added:

1. **One more slot in the `Exchange`: `Slot<Board>`.** A `Board` is everything on one board, ready to play: a `Model` for each of the three places (null: empty, missing or without room), and the order of the stages (the Boost and the places, left to right; up to four entries). Built on the loader thread, freed on the loader thread.
2. **Every change builds the whole board again.** Add, take off, move, another pedal in a place: the message thread asks, the loader reads and sizes every pedal on the new board (`loadNam`, `Reset (48000, 64)` with warming, where it rests, its loudness figure, 4.8) and publishes one `Board`, under the `publishing` mutex, only if no later request has overtaken it. Exactly the amp sound's rule. A pedal that stays is built again too. That costs loader time (5a: 1 to 11 ms to read and up to 8 ms to size a file, so up to about 60 ms for three, more on the slow cores) and nothing else; it buys a hand-over with no "keep the one you have" for the audio thread to get wrong. **Measured in the tests: from the request to the dip, a board of three, target under 100 ms.** If a scene that changes a board proves too slow in a song, the loader may keep the last files' bytes; not before it is measured.
3. **On the audio thread** (`takeArrivals`, at the start of a block): when the swap is steady, nothing is held, and **nothing more is on its way** (`working` is 0: one more atomic read), it takes what is in `incoming` of the model's slot and of the board's slot, each only if its `outgoing` is empty, and starts one dip. So a preset that brings another amp sound and another board is **one** dip, not two.
4. **At the bottom of the dip** (`piece`, the swap gain at 0): the amp sound is changed as now; the arrived `Board`'s models and order are exchanged with the ones in use, place by place; each stage's own memory is put where a new stage starts (its fade snapped to its footswitch, its levels snapped, its Tone filter fresh); and the `Board` object, now carrying the old models, goes into `outgoing` for the loader to free. Pointer exchanges and a few stores, bounded by three places. No lock, no allocation, no free. Only `exchange`, as 3.4 of the rules demands of these slots.
5. **The order is part of the `Board`, never an atomic of its own.** A new order with an old set of pedals, for even one block, is a wrong sound: the order and the models are a pair that must switch on the same sample (`docs/realtime-rules.md` 3.1).
6. **The footswitch** (4.7) and every knob are parameters, read as atomics once a piece and ramped. They never dip and never load anything.
7. **On and off is a 30 ms fade** between the pedal's input and its output, `x + mix * (pedal (x) - x)`, as the Boost's. While a pedal is off and its fade has reached 0, its model is not run and the samples are not touched: off is exactly "not there". After the fade reaches 0 the model is run on silence for 8192 more samples (170 ms) and then stopped, so that it is at rest when it is next switched on and comes in under the fade from where a new one starts. (8192 is longer than the published A1 shape looks back, about 4100 samples, worked out from its layers, not measured; plugin-host confirms it for A2.) So **a pedal that is off costs nothing after a fifth of a second**: the count of 3.3 is the worst case, what runs is usually less, and the fanless Mac stays cooler.
8. **Level.** A pedal's model gets the same evening as an amp sound (`loudnessGainOf`, its own loudness figure against -18 dB), so that two pedals of different makers come out near each other and the pedal's Level knob starts from a known place. A file with no figure plays as it is. Whether -18 dB is right is as unheard for pedals as it is for amp sounds (5a, "Not checked").
9. **Which way up.** Many pedals turn the signal upside down, and a Blend of such a pedal with the clean signal would cancel. On the loader thread, after warming, 4096 samples of quiet noise (-40 dB) go through the model; if the output goes against the input (their correlation below -0.3, a starting value) the model is marked, and the **clean side of the Blend** is turned over to match. The pedal's own output is never turned over: with Blend at 10 a pedal is the file as it was made.
10. **Bad numbers.** A piece in which a pedal's output is not finite is replaced by the pedal's input, as if it were off, and counted with the amp's bad blocks. The checks after the amp sound and at the end stay as the net.
11. **A change of rate** (`prepareToPlay`) drops what is on its way, frees the board there (the audio is stopped) and asks for it again, as for the amp sound.
12. **Delay: none.** A pedal's model looks only backwards. The amp goes on reporting 0.
13. **During a take.** A scene or preset that changes the board is a change of settings like an amp preset that brings another amp sound, and is allowed on the same condition (2.8: late blocks measured with six players). **Adding a file is not** (checking and measuring it costs processing), as for amp sounds. The page's Edit is grey during a take ("Not while recording: press Stop first."): nobody rebuilds a board in the middle of a take, and footswitches and knobs still work.

### 5. The knobs

**5.1 The rule.** A file freezes the real pedal's knobs where they stood. Live Room does not draw a control the engine cannot back. So a pedal's knobs are **ours**, around the file, and there are four kinds:

| Knob | What it is | Range, and where it starts | Where it does nothing |
|---|---|---|---|
| **Level** (on every pedal) | A level after everything else in the pedal: how loud the pedal is when on, so how hard it hits what comes next | 0 to 10; -12 to +12 dB, linear in dB; starts at 5 | 5: exactly 1 |
| **Drive** | A level into the file: how hard the guitar hits the pedal. A file answers this as the real pedal answers a hotter or quieter guitar, within about the range it was made at; that is why it stops at 12 dB either way | 0 to 10; -12 to +12 dB; starts at 5 | 5: exactly 1 |
| **Tone** | Our own filter after the file: a high shelf at 1.5 kHz, darker to the left, brighter to the right. Not the real pedal's tone circuit | 0 to 10; -10 to +10 dB at the ends; starts at 5 | 5: the samples that came in (as the amp's tone knobs at 5) |
| **Blend** | The pedal's sound mixed with the clean signal that went into it. For a bass that keeps its clean low end under an overdrive, and for a squeezed sound beside the played one | 0 to 10; 0 is all clean, 10 is all pedal; starts at 10 | 10: the pedal alone |

- **Level is always there.** It is the one knob every pedal needs, to set it against the sound with the pedal off. The maker chooses which of the other three the pedal has. A pedal has one to four knobs, shown in this order: Drive, Tone, Blend, Level.
- **The words are fixed.** A Drive knob may not be relabelled "Fuzz", nor a Level "Volume": the saved pedals are the band's, another player must be able to trust a knob he did not make, and the phone, the help line and the glossary then say one thing. The ux-designer settles the four words and their help lines; the four meanings are this table's. Help lines should say what is true, for instance for Tone: "Brighter or darker, after the pedal. 5 changes nothing."
- **Ranges and the shelf's frequency are starting values** for plugin-host to move by ear with a real pedal file, writing down what moved. That each knob has a place where it does nothing, and where that place is, are the plan's and may not move (5.4).
- **Inside one pedal:** `in -> Drive -> the file (its offset taken out, evened: 4.8) -> Tone -> Blend with "in" -> Level -> the footswitch's fade against "in"`.
- **The stepped knob over several files of one pedal: out for now.** It is the most honest knob of all (the real pedal's own Drive at three settings, each a file), and it is the next step after this. It is left out of the first build because it adds a second dimension to everything here: several files to a pedal in the index, the count, the missing card and Find the file...; a dip at every step, from a phone too; and a maker's flow with several files to name and order. The index is shaped so that it can come (7.1: a pedal's files are a list of one).
- **Not offered:** a low cut before the file (the Boost's Tight does it: put the Boost in front), a gate (the amp's gate covers the pedals), anything that would need the real pedal's circuit.

**5.2 What the audio thread does for a knob.** Level, Drive and Blend are ramped over 30 ms and advanced on every sample of every piece while the pedal's stage is running, and skipped whole (`skip (n)`) while it is not, as `driveGain` is today. Tone is eased and its coefficients glided as the amp's tone knobs are (5a, item 7). 0 dB is exactly 1 by the rule `trimOf` already is.

**5.3 The parameters: a fixed pool.** A plugin's parameters are fixed when it is made, and a board is not. So the amp is made with parameters for three places, whatever stands in them:

| | |
|---|---|
| For each place `n` = 1, 2, 3 | `p<n>On` (a switch, shown as "On"), `p<n>Drive`, `p<n>Tone`, `p<n>Blend`, `p<n>Level` (0 to 10 in hundredths, as every knob of the amp) |
| Where | In the Pedals group, after the Boost's three. Fifteen more; `input` stays first and `cabOn` last |
| Groups | The Boost's three move into a group of their own inside Pedals ("Pedals / Boost"; their ids do not change), and each place is a group named after the pedal standing in it ("Pedals / Green Drive"). JUCE lets a group be renamed (`AudioProcessorParameterGroup::setName`), on the message thread |
| Shown or hidden | A small subclass of the float and the switch parameter answers `isAutomatable()` from a flag the message thread sets. Hidden: every parameter of an empty place, the knobs a pedal does not have, and the Boost's three while it is off the board. The phones' list leaves out what is not automatable and `param` refuses it (`PluginParameters.h`, `Remote.cpp`, both as built), so a phone can never switch on something that is not drawn |
| A hidden parameter is at rest | When a knob or a place is hidden its parameter is put to where it does nothing (5.1) and its switch to off. The audio thread therefore needs no list of which knobs a pedal has: it reads the parameters |
| A place is the pedal's while it stays on the board | Moving a pedal along the board changes the order, not its place, so its knobs, its switch and a phone's controls stay with it and nothing has to be copied between parameters while it plays |
| `shape()` | A number on the amp that goes up whenever a group's name or what is shown changes. The phones ask again for the list when it changes (section 8). **To be added before P5 (section 15): it also goes up when the board's order changes**, because `board` in `/params` is in that order |

**5.4 The settings.** The amp's one element gains one child, written **only when the board is not the board every amp starts with** (the Boost alone, no added pedal):

```
<LiveRoomAmp version="1" amp="..." ... boostOn="1" drive="5.00" tight="3.00" ... cabOn="1">
  <Board>
    <Pedal id="(sha-256)" name="Green Drive" on="1" drive="6.50" tone="5.00" level="5.00"/>
    <Boost/>
    <Pedal id="(sha-256)" name="Bass Drive" on="0" blend="6.00" level="4.20"/>
  </Board>
</LiveRoomAmp>
```

- Children in the board's order. A pedal by its fingerprint with the name beside it (to name it when it is missing), its switch, and its own knobs only, in the fixed order, with two figures: the same board is the same bytes. The Boost's switch and knobs stay the three attributes they are.
- **Why only when it is not the starting board:** settings written before this have no `<Board>` and must be the same bytes when written again (scene recall compares bytes). The four conditions `docs/realtime-rules.md` 3.4 sets for `input` bind `<Board>` word for word: `createState` is the only writer; `setState` gives settings with no `<Board>` the starting board, **taking off whatever is on it** (an old scene recalled puts the board back to the Boost alone); **the starting board can never be anything else**; and this is not a general rule.
- `createState` writes parameters by walking them: it must pass over the fifteen of the pool (they are written inside `<Pedal>`). `setState` reads them from there.
- **Settings handed back unchanged load nothing** (as now): the board is asked for again only when its pedals or their order differ, or one that was missing has arrived.
- **A pedal that is not in the library** keeps its place: the attributes read are kept and written back as they were read, so a band's file opened on a Mac without the pedal and saved again loses nothing.
- **A board without the Boost:** settings whose `<Board>` has no `<Boost/>` leave the Boost off, whatever `boostOn` says.
- **A pedal whose maker later takes a knob off:** that knob is at rest wherever the pedal is used, and settings that held a value for it read "edited" against their preset. Accepted; the page says before the change where the pedal is in use (section 9).

### 6. The footswitch and the light

- Each added pedal has a switch, `p<n>On`, as the Boost has `boostOn`: an ordinary parameter, so the page, a phone, a scene and a preset all set it the same way, and it can be changed during a take.
- **A pedal put on the board by a person comes on, the Boost included.** Brought by settings, it is as the settings say.
- **The light shows the parameter**, not the sound. A pedal that is on but missing or without room has its light dark and its line says why.
- The chain's Pedals tile reads "Pedals off" when no pedal on the board is on (today: when the Boost is off).
- No switch for the whole board. Not asked for; a scene does it.

### 7. Saved pedals and their data

**7.1 The library.** `<data folder>/Pedals/<sha-256>.nam` with `index.xml`, beside `Amps` and `Amp presets`, kept by the same `amp::Library` (one loader thread, one `version()`). A folder of its own, so that a pedal's file found without its index is listed as a pedal and not as an amp sound. A file may be both an amp sound and a pedal: two copies, one in each folder, nothing shared.

```
<Pedals>
  <Pedal id="(sha-256)" name="Green Drive" paint="racing-green" knobs="drive,tone" knobStyle="black" light="green" cost="2.71" gear="pedal">
    <File id="(sha-256)"/>
  </Pedal>
</Pedals>
```

| What the maker sets | |
|---|---|
| **Name** | Starts as the file's own name (the `name` in its metadata, which `loadNam` already reads), else the file's name on disk. Printed on the pedal |
| **Knobs** | Which of Drive, Tone and Blend it has. Level always |
| **Paint** | One of the set of tried paints (section 10), kept by its id in the set, not as a colour: a paint tuned later in the art's table changes every pedal that has it, and its ink comes with it. A paint is never taken out of the table once pedals may have it; an id the table does not know is drawn in the table's first paint |
| **Knob style**, **light colour** | From the short lists the art has (section 10) |

- **The pedal is its file:** its id is the file's fingerprint. The same file is never two pedals ("The band has this pedal already, as Green Drive."), and Find the file... knows the right file by its contents, as for amp sounds.
- **Everything but the file can be changed later** (name, colour, knobs, style): `Library::updatePedal`. It changes no file and no settings, and every page looks again (`version()`).
- **Saved pedals are the band's:** every player's page lists them, in the order they were made, the Boost first.
- **Taking a pedal off a board never deletes it.** Deleting a saved pedal is its own act, from the list of saved pedals: 7.5.
- Pedals' files are the band's data and never enter the repository, as amp sounds (8a).

**7.2 Where a board is kept.** In the amp's settings (5.4), so everywhere a plugin's settings already go, with no new code path: the band's file (`Engine::writeMember`), scenes, the settings an instrument keeps for a plugin it has had (`Member::kept`), saved players, "Put my edited ... back", and the dry take played through the amp again one day. A scene recalled with the same board loads nothing; with another board it is one dip.

**7.3 Presets hold the board.** A preset is the band's and holds the sound: which pedals, their order, their switches and knobs, with the amp sound, the cab and the amp's knobs. Input level, Output level and Transpose stay the player's (`playersOwn` is unchanged). So:
- A footswitch pressed, a pedal's knob turned, a pedal added, taken off or moved: the preset reads "edited", as the Boost's switch makes it today.
- A preset saved before this has no board in it: loading it puts the board back to the Boost alone. That is what a preset is.
- A preset loaded by a player for whom its pedals have no room: the pedals are passed by and shown so (3.3). The preset does not read "edited" for that: the settings are what the preset says.
- A preset naming a pedal the band does not have: 7.4.

**7.4 A pedal that is not on this Mac** (a band's file brought without its `Pedals` folder).
- **It is passed by; the instrument is heard without it.** As a missing cab, not as a missing amp sound: a guitar through its amp without one of its pedals is a different sound, not a broken instrument. `status()` gains: "The pedal "Green Drive" is not on this Mac. Playing without it until it is found." It does not make the instrument one of the "to fix" count.
- It keeps its place on the board, with its name, and its settings are kept untouched (5.4). The page draws it as the empty outline with its name, never as a made-up pedal.
- **Find the file...** takes the right file by its fingerprint and nothing else. The look is gone with the index: the pedal comes back under its saved name, with the knobs its settings hold, in a plain starting look, and the maker's flow opens on it for the rest.
- A file that is there and cannot be read: "could not be read", passed by, as for a cab.

**7.5 Deleting a saved pedal** (the owner, 2026-12-12: "Yes, from the start", with a warning if a board or a preset still uses it; `Design/07-built-in-amp.md` A17.7 has the sheet and its words).

The ux-designer proposed: taken off every board that has it at once, never during a take, presets and scenes then showing it as missing. **That rule is used as proposed. It is safe**, for the reasons under "Why" below.

- **`Library::removePedal (id)`**, message thread. It answers no, and does nothing, for the Boost (built in, not a file), for an id the library does not have, and while the band is recorded or counted in.
- **What it does, in this order, in one call:**
  1. **Every amp in the band that has the pedal on its board now has it taken off**, by the ordinary change of a board (section 4): one dip for each of those players, the other pedals on their boards keep their places and settings, the room goes back to the band, `shape()` goes up so a phone's card for it goes. The library knows every amp (each tells it what it plays, 3.3), so no other part of the app has to find them.
  2. **The pedal leaves the index**, which is written at once; `version()` goes up, so every page's list drops it.
  3. **Live Room's copy of the file is deleted by a job put at the end of the loader's queue.** Every load asked for before it, which might still read the file, has then finished; none asked for after it can name the file, because the library no longer finds the pedal and answers "not on this Mac" on the message thread before any file is opened. The player's own file is never touched.
- **Everything stored that names the pedal is left exactly as it is:** presets, scenes, the settings an instrument keeps for a plugin it has had, saved players. When one of them is brought back the pedal is in its place on the board, **passed by**, shown as missing (7.4). Nothing is rewritten: a deletion must not go through the band's presets and scenes changing them, and because they still name the file by its contents, bringing the file back mends all of them at once.
- **Bringing it back:** Find the file... on a missing pedal, or simply adding the same file again as a new pedal. The fingerprint is the same, so every preset and scene that named it plays with it again. Its look went with the index entry: it comes back in a plain starting look for the maker to set (7.4).
- **It cannot be undone**, and the Studio's undo does not reach it (as it does not reach an amp sound added or a preset saved).
- **Afterwards:** a player who had it on their board and is on a preset reads "edited" (the preset still holds the pedal, the board does not). The knob settings the pedal had on those boards are gone with it; the ones in presets and scenes are kept.

**Why off every board now, and not left there.** A board is built whole from the library each time it changes (section 4). A deleted pedal left on a board would go on playing from the model already built, until that player next moved or added anything, and would then fall silent as "missing" at a moment that has nothing to do with the deletion. A sound must change when the person changes it. So it has to change now, and of the two ways (off the board, or left as a grey outline on other players' boards) off is the one that leaves nothing behind that those players did not cause. **Why it is safe on the audio thread:** nothing new happens there. The boards lose the pedal through the same hand-over as any change, the model that was playing leaves through `outgoing` and is freed by the loader, and the audio thread holds models, never files. **Why never during a take:** each of those players would be recorded with a dip and a changed sound that somebody else caused; and it keeps one rule with the page's Edit.

**`Library::pedalUsers (id)`** gives three lists, for the sheet's sentence and for the warning before a knob is taken off (5.4):

| List | From |
|---|---|
| **Boards**: the players whose board has it now, by player and instrument | The library's own count of what every amp plays (3.3) |
| **Presets** that hold it, by name | The files in `Amp presets` (read each time: there are few, and they are small) |
| **Scenes** that hold it, by name | The engine: scenes are the band's file, which the library cannot see. `Engine` gives the library one function for this when it makes it (it walks `Engine::scenes` and reads the board out of each amp's settings with `amp::pedalsIn (settings)`), as the page is given `recording`. With no engine (the offline check) there are no scenes |

Not listed, as the ux-designer proposed: the settings an instrument keeps for a plugin it has had, and saved players. They cannot be named in a sentence a player would follow ("the Tone King settings Yash's electric kept"), and they behave as the rest: the pedal is passed by and shown missing when they come back.

- **An add of the same file caught half-way by a delete** (a job for it already in the loader's queue): the library takes a new pedal into the index only if its file is there when the job reports back, so the worst is that the add has to be made again.

### 8. The phones

No new command in the first build. `docs/protocol.md` section 7 has the planned fields.

- **The list a phone already draws works as it is.** A place's parameters appear when a pedal stands in it and go when it leaves (5.3). The page files parameters by group, and a group inside a group becomes a card under its section (`Assets/remote.html`, read, not run): Pedals shows a card "Boost" and a card for each pedal under its name, with On and its knobs. `param` switches and turns them; `/values` carries them.
- **`shape`, needed before any of this reaches a phone** (companion-sync and mobile-app, a small change): the page asks for the list again only when the plugin or the count of parameters changes. A pedal swapped for another with as many knobs changes neither, and the page would show the new pedal's values under the old one's words. `/values` and `/params` gain `shape` (the amp's `shape()`; 0 for every other plugin), and the page loads the list again when it changes.
- **`board` in `/params`,** for the phone's own amp page (phase 6): the board in order, each entry with its name, colour, whether it is the Boost, its state (playing, missing, no room) and the parameter numbers of its switch and knobs. Until that page exists the cards are in the order of the places, the Boost first, which after a move is not the board's order. Accepted.
- **Who may change what.** A pedal's switch and knobs: the player, from their phone, as every parameter of their sound. What is on a board and in what order, and making, changing, saving and deleting pedals: the computer only, for now (as "Adding sounds is the computer's", Design/07 A11). A later phone command to put a saved pedal on a board is its own decision.

### 9. What the page must be able to ask and do

The screens are the ux-designer's. The engine gives the page these, all on the message thread:

| The page wants to | The engine gives |
|---|---|
| Draw the board | `Processor::board()`: the entries in order; for each, whether it is the Boost, its place, its id and name, its look from the library, its state (playing, loading, not on this Mac, could not be read, no room), and its parameters (the switch, and the knobs it has) |
| Change the board | `Processor::setBoard (ids in order)` for add, take off and move in one call; the answer says no and why (the board is full; no room in the band, with what it needs and what is free; already on the board). Nothing changes on a no |
| Know before offering | `Processor::canAdd (id)`, the same answer with nothing done; `Library::room()`: used and limit |
| List saved pedals | `Library::pedals()`, `findPedal (id)`, `version()` |
| Check a file a player chose, before the maker's flow | `Library::checkPedal (file, done)`: on the loader thread, nothing copied; the answer has ok or one refusal sentence, the name the file gives itself, what the file says it is, its cost, whether the band has it already and under what name |
| Save a new pedal | `Library::addPedal (file, look, done)`: checks, copies in under its fingerprint, writes the index |
| Change a saved pedal | `Library::updatePedal (id, look)`; `Library::pedalUsers (id)`: the players whose boards have it now, the presets and the scenes that hold it (7.5), for the sentence before a knob is taken off |
| Delete a saved pedal | `Library::pedalUsers (id)` for the sheet's sentence; `Library::removePedal (id)` (7.5), which answers no during a take. **"Delete from saved pedals..." is not drawn before both exist** |
| Turn a knob, press a switch | The parameters, as the Boost's today (`setValueNotifyingHost` inside a gesture); `amp::pedalKnobWords (kind, value)` for the help line ("Level 6.5 · +3.6 dB") |
| Bring back a missing pedal | `Library::addPedal` with the chosen file, refused unless its fingerprint is the missing one; the knobs to start from come from the board entry |
| Try a pedal without room again | `Processor::tryBoardAgain()` |
| Grey Edit during a take | `Engine::pluginChangesAllowed()`, as built |
| Tests | `amp::testCommand` gains `pedalAdd` (file, name, knobs, colour), `board` (ids), `pedalLook`, `bandRoom` (sets the limit, a test copy only); `testDescribe` gains the board, the saved pedals and the room |

**The page may not:** draw an added pedal before the art of section 10 is in the app (the Edit control comes with the art, not before); draw a knob a pedal does not have; show a pedal that is passed by with its light on.

### 10. The pictures: what is rendered and what the page puts together

For the ux-designer and the stage-artist. The owner's rules: gear is photoreal and never a stand-in, and a made pedal must look as good as the Boost.

**The problem.** Today the Boost is painted into the Pedals plate (`pedals.jpg`), with its light and its pressed footswitch as layers and its knobs as a filmstrip. A board is one to four pedals in a row, in any colour, with any name. None of that can be one picture.

**Rendered once by the stage-artist** (Blender, the Pedals plate's light and oak floor):

| Picture | What it is |
|---|---|
| **The floor** | The Pedals plate with no pedal on it |
| **The body, in four layouts** (one, two, three and four knobs) of one enclosure, the Boost's size | Each as layers of the same size: **the metal** (everything that is not paint: jacks, screws, the footswitch up, the light's lens dark, the knobs' shadows on the body; with its own cut-out); **the paint's light** (what a white-painted body sends back, as greys, with the cut-out of the painted area); **the paint's sheen** (its highlights alone, as greys); **the shadow** it casts on the floor; **the light's glow**, rendered white; **the footswitch pressed** |
| **Knob filmstrips** | 101 frames, the Boost's size, two or three cap styles (the present black one, a cream, a metal). Shared by every pedal |
| **A table** in `page.json` | For each layout: the knobs' centres and radius, the boxes for the name and for each knob's word, the light's centre, the footswitch's box, the body's foot. For the row: where one, two, three and four pedals stand |

**Put together by the page, each time it draws:**

- The floor; then for each pedal, left to right: its shadow (darkening the floor), its paint, its metal, its knobs at their values, its glow if on, its footswitch pressed while it is held.
- **The paint:** `the maker's colour x the paint's light + the paint's sheen`. Paint of one colour is exactly that in a render, so the result is what Blender would have rendered in that colour, not a tint laid over a grey pedal: the shading, the knobs' shadows and the white highlights are all right on any colour. (For the stage-artist, in Blender's words: the diffuse passes without their colour, and the glossy passes.) (What it leaves out: the pedal's colour reflected in the floor. Not seen at this size.)
- **The name and the knobs' words are printed into the colour before the light is applied**, in a light or a dark ink chosen by how bright the paint is. They then sit in the same light and under the same sheen as the paint, and read as print on the pedal, not as text laid over a picture.
- **The glow** in the maker's light colour (the white glow times the colour).
- **The empty place** in Edit ("an outline of a pedal with a + in the middle") is the page's own line work, the single-weight outline the owner liked for the chain, at a body's footprint on the floor. It is a control, not gear, so it is drawn, not rendered.
- **A missing pedal** is that outline with its name.
- **Small pictures** (the list of saved pedals) are the same layers drawn small. None is rendered per colour.

**Rules for the art:**

- **One camera, straight down, with no perspective** (or a lens so long that it makes no difference), for the floor and every body. The present plate's camera has a lens; a body rendered under it in the middle of the frame is wrong at the row's ends. With no perspective one set of layers is right in every place.
- **The Boost goes through the same pipeline** (the two-knob layout in its own fixed paint, "Boost" printed by the page), so that it stands in the row exactly as the others. The owner has approved how the Boost looks now: the new one is shown beside the old before anything else is rendered (step P2).
- No maker's name, logo or recognisable trade dress on the enclosure, as everywhere.
- **Colours: a set of about twelve tried paints** (the owner, 2026-12-12). The arithmetic is right for any colour; the set is so that every pedal looks like painted metal in this light and every printed name can be read. The twelve to try, with the ink for each, are in `Design/07-built-in-amp.md` A17.6; the stage-artist keeps or replaces each at P2 and the owner sees all of them rendered. The set is a table in `page.json` (id, name, colour, ink), the art's to tune; a pedal names its paint by id (7.1). The Boost keeps its own paint, which is not in the set.
- **Size.** Greys compress well: about half a megabyte for a layout's layers and one to one and a half for a knob strip (the Boost's is 1.4 MB), so about 5 MB in all. The stage-artist states the real figure, and the owner approves it, before it goes in. `Assets/amp` is 14 MB today and is not in git.
- **Until the layers exist, no added pedal is drawn anywhere.**

### 11. The tests

All in `Tests/`, in the manner of the amp's. Pedal files are made by `Tests/amp_models.py`, as the amp sounds are; none is downloaded. None makes a sound, except P7 with the owner's OK.

**`--test-amp` (`Source/AmpTest.cpp`) and `Tests/amp_engine.py`**, the amp whole, offline, a new part:

- **The starting board is the same bytes as before** (5c 9.2's print, at Transpose 0, the Boost off and on). **And a second print of the same fixed run at Transpose -5, taken from the build before the loop is cut** (5c section 12): the transposer stands before the board and must come through the cut untouched too.
- **Each knob, on a pedal that changes nothing** (a "Linear" file of one weight, 1): on, at rest, it is the input; Level and Drive are their dB to a thousandth; Tone leaves 200 Hz alone and moves 8 kHz by its dB at both ends; Blend at 0, 5 and 10. The same with a file that turns the signal over (weight -1): Blend at 5 does not cancel. Every knob thrown end to end under a tone: no step beyond the tone's own.
- **Order:** two made-up pedals that distort, A then B and B then A, give different prints; so does the Boost before and after a pedal; each the same on every run. The Boost taken off and put back by `setBoard` comes back on, with its Drive and Tight as they were.
- **The footswitch** under a tone and under a plucked string: no step larger than the steady sound's own; 30 ms; once off and faded, the output is the same bits as with no pedal; the model is not run after its 8192 samples (a count of pieces run); on again starts from rest.
- **The board changed under a tone:** a pedal added, taken off, swapped, moved: one dip, as deep and as short as the amp sound's (5a: below half level for 5.4 ms), no step beyond the steady sound's own. An amp sound and a board asked for together: one dip. Twenty requests in a second: the last is what plays, every model built is freed (a count of models alive), the audio thread frees none.
- **Heap calls on the processing thread: 0**, from the first piece, with three pedals of each kind that plays live, through all of the above, in blocks of 1 to 4096 (the count the test already keeps).
- **Refused as pedals:** a ConvNet, stereo, 44.1 kHz, output that is not numbers, the made-up heavy shape; each with its sentence.
- **Room:** with the limit set low, the pedal that does not fit is refused by `setBoard` and passed by when settings bring it; `status()` says so; an amp sound is never refused and `overFull()` then says so; room freed and tried again, it plays; two and six amps on one library count together; an amp taken away gives its room back.
- **Two sizes:** a pedal from a two-size file is built at the smaller while the amp sound from the same file is at Full; both costs printed.
- **Settings:** the starting board writes no `<Board>` and old settings come back the same bytes; a board of three there and back byte for byte, order kept; settings without `<Board>` take the pedals off; a hidden knob is at rest and not written; a pedal not in the library keeps its attributes byte for byte, is passed by, and plays once its file is added; a scene with the same board loads nothing (the count of swaps).
- **Presets:** a preset holds the board; a switch, a knob, a move each read "edited"; an old preset puts the Boost alone back; Put my edited back brings the board back; Input level, Output level and Transpose are left as now.
- **Parameters:** the fifteen are there; hidden ones are not automatable and at rest; a place's group has the pedal's name; `shape()` goes up on every such change; `input` first, `cabOn` last.
- **Deleting a saved pedal** (7.5): with nothing using it, the index entry and the file are gone; with two amps holding it, both boards lose it in one dip each and keep their other pedals and settings, the room is given back, no model is left alive; settings kept aside that name it still name it byte for byte, load with it passed by, and play it again once the same file is added; the Boost and an unknown id are refused; deleted while a board that names it is being built, twenty times: nothing is read after the file has gone, nothing is left alive; `pedalUsers` names the boards and the presets.
- **A pedal gone wrong** (output not finite): passed by, counted, the instrument still heard.
- **44.1 kHz and back:** the board is built again, nothing left alive.
- **Costs:** one amp with three pedals of each kind, and six such amps, flat out; the time from a board's request to its dip.
- **The thread sanitizer** on `amp::runOfflineTests` with the board's changes in it (the processing thread against the loader), as the review of `f55fcbb` did.

**`Tests/amp_heap.py`** is about the kinds Core has and does not change: a pedal goes through `loadNam`, the one door, and is refused or played by the same list. It is run again whenever Core's pin moves.

**`Tests/amp_band.py`** (one muted test copy): a pedal made and put on a board by the test commands; `/params` shows its card under its name with its knobs, an empty place shows nothing, `param` presses and turns it, `param` on a hidden parameter does nothing; `shape` changes when a pedal is swapped for one with as many knobs; heard on and off; saved, quit and launched: the same bytes, the same board playing; two scenes with different boards, each way, and the same scene twice loads nothing; during a pretended take; No plugin and back, a saved player, kept settings; a preset from a phone brings its board, "edited", Put my edited settings back; a pedal's file taken away: heard without it, the sentence, found again by its contents; a saved pedal deleted by the test command: `pedalUsers` names the board, the preset and the scene first; the board loses it, the scene and the preset then show it missing and play without it, the same after quit and launch, and adding the file again mends both; refused during a pretended take, with nothing changed; a band take, wet with the pedal and dry without; six amps each with three pedals at the limit: no late block more than without them; `graphLatency` unchanged; `Pedals/index.xml` as written.

**`Tests/amp_page.py`** (the ux-designer's page, with qa-tester): Edit; the outline with its +; a saved pedal picked; a file added through the maker's flow with the name the file gives itself; the paint's pixels are the colour times the light within a few levels, for a dark, a bright and a middle colour; the name printed; knobs where the table says, each turning its own parameter; each pedal's light and footswitch; taking off, moving, the fourth place; a full board offers no outline; "no room" in its words; a missing pedal as the outline with its name and Find the file...; Delete from saved pedals... with its sentence naming a board, a preset and a scene, the boards losing the pedal, and grey during a pretended take; the twelve paints, each with its name readable; Edit grey during a pretended take; a board put together by a scene while the page is open. Every picture the test writes is looked at.

**`Tests/umc_six_amps.py`** (qa-tester, on the band's interface, with the owner's OK for the time on it; step P7): six amps at 64 samples with Superior Drummer, boards filled to the band's limit, footswitches pressed and a scene that changes boards every few seconds, ten minutes: late blocks, the slowest block. It sets `bandRoom`.

**Not covered by any of it:** how a real pedal file sounds through this, where Level and Tone should sit, and the smaller size against the larger. Those need a real pedal file and the owner's ears (section 14).

### 12. Who builds what, in order

| Step | What | Who |
|---|---|---|
| P1 | The design: Edit, the outline, picking a saved pedal, the maker's flow (name, knobs, colour, style, light), a pedal without room, a missing pedal, the words and the glossary. A new part of `Design/07-built-in-amp.md` and its mockup (layout and words only: no stand-in pedal is shown to the owner). Then the beginner-advocate's review | ux-designer, beginner-advocate |
| P2 | The art's proof, alongside P1: the floor, the two-knob body's layers, the Boost through the new pipeline beside the present one, and one body in three colours with a name printed, put together by a small script as the page will. **The owner sees it and says yes before the other layouts are rendered** | stage-artist, then the owner |
| P3 | The engine, after 5c's T3 and T4: the library's pedals, the checks, the cost kept, the band's count, `removePedal` and `pedalUsers` (7.5); the pool of parameters and `shape()`; the settings and presets; the `Board`, its slot, the stages, the one dip; the test commands; `--test-amp`, `amp_engine.py`, `amp_band.py`. Nothing is seen by a player: with no page and no art, only a test command can put a pedal on a board | plugin-host |
| P4 | The real-time review against `docs/realtime-rules.md` section 8; the docs brought up to date (rules 1, 3 and 3.4; `architecture.md` 6 and 8; this section's "as built"). **Done 2026-12-12: section 15** | architect |
| P4a | What the review asks for (section 15, "For plugin-host"): the hold read the right way round, a board that was overtaken not played, an announced count always asked for; what a file costs measured over a sixth of a second; `shape()` up on a change of order. Then the architect reads that change. **Before P5 reaches a phone, before P6, and before any deploy from a tree that has `c12f89a`. Done (`9cbad30`), and read: section 15a** | plugin-host, architect |
| P4b | **Done (`1bb2414`, `a24c62e`), read: section 15c. Safe; the deploy block lifted.** A file's cost measured beside a reference (section 15b): `costPercentOf` gives the file's figure and the reference's from the same window; the indexes keep both (`measured="3"`); this Mac's reference kept, the lowest seen; what counts is the one against the other; the tests. Then the architect reads the change. | plugin-host, architect |
| P4c | **Done (`5b0cc59`), read: 5e section 18. As asked; nothing on the audio thread; the bars set from ten runs.** Asked for in section 15c: the figure kept beside a file is the file's lowest figure over the middle of the windows' own ratios, not the reference's figure from the file's best window; this Mac's reference is lowered only by a figure actually timed; `Tests/amp_cost.py` run ten times and its bars set from that. Then the architect reads it. **Before P7; it holds up no deploy** | plugin-host, architect |
| P5 | **Done (`56e3588`), read: section 15d. Safe; the base of `shape` accepted as built; places after a scene: the words corrected, the code kept. Required before the deploy: the page drawn once in WebKit (15d, point 3).** `shape` and `board` in `/values` and `/params`, the page asking again on `shape`, `param` carrying the `shape` it was drawn from (section 15, "For the phones"); `docs/protocol.md`; a test with two phones | companion-sync, mobile-app, qa-tester |
| P6 | The rest of the art (four layouts, knob styles, the table), then the page: the board, Edit, the maker's flow, the cards; `Tests/amp_page.py`; the beginner-advocate's last pass | stage-artist, ux-designer (plugin-host wires), qa-tester, beginner-advocate |
| P7 | The band's measurement on the interface; `bandRoom` set from it (what it must confirm: section 15, "The band's room"). **Before the deploy, and not needed for the measurement: the phone's page drawn once (section 15d, point 3; mobile-app, qa-tester): done, `41672f7`.** **Put off to the band's next time at the interface (5e section 18, 2026-12-13): the deploy may come first, with `bandRoom` at 22 until this is done. A stand-in ran on the Mac's own output at 64 samples (`f38d96b`): 0 late blocks, the slowest block 62.7 %, 1.10 % a point, boards at 28.04. Before the room the script gets Transpose on all six and a kit loaded in Superior Drummer; point 1 of "What P7 must confirm" is dropped** | qa-tester, architect, the owner |

P1 and P2 can start now. P3 waits for Transpose's T3 and T4. P5 must be in before P6 reaches a phone. P3 alone changes nothing a player can see or hear (the starting board is the same bytes), so it does not hold up a deploy made for something else.

### 13. Not built now

- The stepped knob over several files of one pedal (5.1). The next step.
- Pedals after the amp (delay, reverb: phase 8, our own processing, not files).
- A phone putting pedals on and off a board, or making one (section 8).
- Free words on a knob; any knob beyond the four. A free colour: paint is from the set.
- Undoing the deletion of a saved pedal.
- More than three added pedals for a player.
- A pedal at any rate but 48 kHz (the amp plays only there).
- The amp's pedals in the rooms' pictures: the room goes on showing one generic pedalboard (3.2).
- Sharing a pedal between bands or Macs other than by copying the data folder.

### 14. For the owner

1. **A real pedal file is needed**, and nobody but the owner can bring one: a `.nam` made from a pedal, ideally one of the newer kind with two sizes and one older, for the listening below and for P6. Nothing is downloaded without a yes.
2. **Hear the smaller size** (3.4). A two-size pedal file plays at its smaller size, for a fifth of the cost. If that is heard as a loss, pedals play at Full, and a band of six then has room for about five pedals between them, not eighteen.
3. **Three added pedals for a player, four places with the Boost.** And the band's limit, 30 for now, is set by a measurement on the interface (P7), which needs time on it. (After the review, section 15: 30 stays until then. What a file counts was being measured too quickly and came out up to three times too high for small pedals; measured properly, six players' amp sounds and three small pedals each count 21 to 29 of the 30.)
4. **Answered (14a):** the Boost can be moved and taken off, like any pedal.
5. **Answered (14a):** a preset holds the pedals (7.3); Input level, Output level and Transpose stay with the player.
6. **Four knobs, fixed words:** Level always, and any of Drive, Tone, Blend. A knob that steps between several files of the same pedal at different settings is the next thing after this, not in the first build.
7. **A pedal whose file is missing is passed by** and the player is heard without it, with a line saying so. Say if it should be silence, as a missing amp sound is.
8. **Answered (14a):** paint is from a set of about twelve tried paints. Still the owner's: to see the twelve rendered at P2 before the list is final.
9. **The pictures' look and size** (P2, about 5 MB), before the rest is rendered. And that the Pedals plate's camera loses its perspective so that one pedal picture is right in every place.
10. **Answered (14a):** deleting a saved pedal is in the first version (7.5).
11. **Edit is grey during a take.** Footswitches, knobs, scenes and presets still work.

### 14a. The owner's answers (2026-12-12)

- **The Boost is movable and removable** (item 4).
- **Presets hold the board** (item 5).
- **Paint comes from a set of about twelve tried paints** (item 8), not a free colour.
- **Deleting a saved pedal is in the first version** (item 10): "Yes, from the start", with a warning if a player's board or a preset still uses it. The rule is 7.5: off every board at once, never during a take; presets, scenes and other stored settings keep naming it and show it as missing. The warning also names scenes.
- **Still open:** a real pedal file (1), the smaller size by ear (2), three pedals and the time on the interface (3), the four knobs and the stepped knob next (6), a missing pedal passed by and not silence (7), the pictures' look and size and the camera (9), Edit grey during a take (11).

### 15. As built, and the real-time review (P4; architect, 2026-12-12)

**Verdict: safe on the audio thread.** Nothing in it allocates, locks, waits, logs or frees; no change of a board, a footswitch or a knob makes a click; the starting board is the same bytes as before. **Not right yet in two places, neither of them a danger to the band, both to be changed before a player can reach a pedal:** the hold of a playing board's switches and knobs is read the wrong way round, so about one change of board in twenty is heard on the old board first; and what a file counts in the band's room is measured too quickly, so it reads up to three times too high and differently each time. Nothing in `Source/` was changed by the review. Reviewed: `c12f89a` (the engine), `6443c97` (the print at Transpose -5 before the loop was cut), `4f7f545` (the sanitizer test's own folder).

**What was read:** the three commits; `Source/Amp.cpp` and `Amp.h` whole; the engine's and the remote's few lines; `Tests/amp_tsan.cpp` and `amp_tsan.py`; `AmpTest.cpp` section 13's board changes; `Remote::describePlugin`, `param` and `PluginParameters.h` for the phones.

**What was run, by the review itself, on this Mac (M5, four fast cores and six slow):**

| | |
|---|---|
| `Tests/amp_engine.py` | ALL PASS, 331. The prints: Transpose 0 `b479ae159e0831ec`, Transpose -5 `33dc3951897317f2`, plain and boosted as before the Input knob. Heap calls 0 with three pedals of each kind that plays live, in blocks of 1 to 4096. A board of three from the request to its dip: 15 to 25 ms. On, a pedal's model runs in 750 pieces a second; switched off, in 151 more; then in none |
| `Tests/amp_tsan.py --threads-only --seconds 60` | No report. 82 rounds, 86 604 blocks, 67 dips, 65 boards taken, every board settled, every sample a number. The offline tests under the sanitizer (22 minutes) were not run again; plugin-host's run had no report |
| `Tests/amp_band.py` (one muted test copy; none was running before, none was left) | ALL PASS, 186. Six amps at Full with cabs and three pedals each (the limit lifted for it): 0 late blocks, 0 device overruns, the graph's latency 0; eighteen pedals added 146 microseconds to a block of 512 samples. Its device block is 512 samples, not 64: that is P7. In this copy the A2 amp sound was measured at 3.73 (2.40 offline) and an A1 Nano pedal at 1.83 (0.80), so the six amps and eighteen small pedals counted 36.1 against the limit of 30: "The band's room", below |
| A program written for the review and not kept: the hold | Below, "The hold" |
| A program written for the review and not kept: what a file costs, measured two ways from a thread that has been asleep | Below, "The band's room" |

**The three new things on the audio thread, judged:**

1. **The board's input and output are faded with the dip: right, keep it.** The amp sound stays through a change of board and has a memory; the old board's last sample next to the new board's first is a step in what it is given, and it goes on answering that step after its output is back. Faded to nothing on both sides of the board, the old pedals wind down, the new ones start from rest on a signal that grows, and the amp sound is given no step. The gate listens before the fade, so the dip does not close it. A dip that brings only an amp sound does not fade the board (the prints hold that nothing else moved). Run: nine kinds of change under a tone, the largest step 1.13 times the steady sound's own (an amp sound and a board together), most of them 1.00.
2. **The hold (`askedSerial`): the idea is right, the reading is the wrong way round, and one path can leave it on for good.** Below.
3. **An amp sound waits for `working` to be 0, so that it and a board are one dip: right, and it cannot stall.** `working` is this amp's own loads. Each is counted up on the message thread before its job is queued and down on the loader after the job has published or dropped what it built (publish first, count second, so the audio thread that reads 0 sees every arrival). Other amps' loads and the library's own jobs do not count; they only stand in the loader's queue, as before. So a swap waits for this amp's last load and no longer. It is put off only while loads for the same amp keep being asked for faster than they are built (a preset pressed over and over): the old sound plays on, and the last one asked for is what arrives, which is better than a dip for each. Two things to know: a cab's load counts too (a fraction of a second at most), and an amp sound and a board asked for in one call would be two dips if the loader finished the first before the message thread had asked for the second (milliseconds against microseconds: not seen).

**The hold: what is wrong, measured, and the change.**

- *What it is for.* A place of the pool means one pedal on the old board and may mean another on the new one, and a pedal taken off has its switch put to off. None of that may be heard on the board that is still playing for the tens of milliseconds the new one takes to build. The message thread counts `askedSerial` up before it writes any of it; the audio thread holds the switches and knobs while that count is not the count of the board it plays.
- *The defect.* `piece` reads the count first and the parameters afterwards (each stage reads its own, after the stages before it have run their models). Between the two reads the message thread can count up and write. The audio thread then gives the old board a new board's switch or knob for one piece, and from the next piece the hold keeps it there: the ramp runs to its end.
- *Measured.* One thread inside `processBlock` without a pause; the old board `Boost, Unity` with Unity's Level at 10 (12 dB on a pedal that changes nothing), changed 1000 times for a board of three other pedals. **In 48 of the 1000 the level fell before the dip began, by the whole 12 dB.** With the change below: 0 in 1300, the level before the dip within 0.002 % of steady. (A device calls the amp for a small part of each block, so in the room it would be rarer than one in twenty; it would still happen.) It is never a click: every one of these is a ramp or a snap at the bottom of a dip. It is a wrong sound for up to the time a board takes to build, which with six boards in the loader's queue is a few tenths of a second.
- *The same at the bottom of the dip (by reading; not reproduced).* `takeBoard` snaps each stage to the parameters. If a later board has been asked for since the arriving one, those parameters may be the later board's, and the arriving board is played with them, held, until the later one comes.
- *And one path that never ends it.* `announceBoard` and `requestBoard` each call `boardWanted()`, which asks the disk whether each pedal's file is there. If the first says "another board" and the second "the same" (a file coming or going between two calls), the count has gone up and nothing is asked for: every footswitch and knob of that board is dead until the board is next changed, and nothing says so. Not seen, and unlikely, but the cure is four words.

**For plugin-host (P4a). Required, in `Source/Amp.cpp`; tried together in a copy outside the repository, where the hold's test went from 48 in 1000 to 0 in 1300. The offline tests were not run on that copy: run them all.**

1. **Read the board's parameters in one place, the parameters first and the count last.** In `Impl`:
   ```
   struct Knobs { bool on = false; float drive = 5.0f, tone = 5.0f, blend = 10.0f, level = 5.0f; };
   Knobs knobsNow[pedalPlaces];
   bool boostWanted = false;

   bool readBoard (int expected) noexcept
   {
       for (int i = 0; i < pedalPlaces; ++i)
       {
           const auto& q = pool[i];
           knobsNow[i] = { q.on->get(), q.drive->get(), q.tone->get(), q.blend->get(), q.level->get() };
       }

       boostWanted = boostOn->get();
       return askedSerial.load (std::memory_order_acquire) == expected;
   }
   ```
   `piece`: `held = ! readBoard (takenSerial);` in place of the load of `askedSerial`, and the Boost's fade takes `boostWanted`. `runStage (Stage&, const Knobs&, int)`, `startStage` and `startKnobs` take their values from `knobsNow`, never from the pool. Nothing on the audio thread calls `get()` on a parameter of the pool or on `boostOn` anywhere else. Why it is enough: if the count read last is still the playing board's, no count-up came before that read, so none of the writes that follow a count-up came before the parameters' reads either.
2. **A board that was overtaken is not played.** `takeBoard` begins with `if (! readBoard (nextBoard->asked))`: then `exchange->board.outgoing.store (nextBoard, std::memory_order_release); nextBoard = nullptr; return;` with nothing exchanged, nothing snapped and `takenSerial` left alone. The board that plays goes on, held; the later board follows in its own dip. Otherwise it goes on as now, from `knobsNow` and `boostWanted`. In `prepare`: `readBoard (takenSerial)`, every stage started, then `takeBoard()` if one is waiting.
3. **An announced count is always asked for.** `requestBoard`: `if (! impl->prepared || (wanted == boardAsked && ! evenIfSame && ! announced)) return;`.
4. **What a file costs: measured over a sixth of a second.** "The band's room", below. `costPercentOf` only.
5. **`shape()` goes up when the board's order changes** (`applyBoard`: compare `order` before and after), as well as on a name or on what is shown. Needed by P5, whose `board` is in that order.
6. **Tests.** The hold cannot be held by a one-thread test, and the sanitizer sees nothing in it (every value is an atomic). Keep the review's two-thread check as a third part of `Tests/amp_tsan.cpp` or a small program beside it, built without the sanitizer: the old board with a pedal at Level 10, the board changed a thousand times, the level before `dipsDone()` moves never under 0.9 of steady. And `--test-amp`: a board asked for while another is fading in is not taken with the later one's knobs.

**Asked for, not required (each a few lines):**

- **A last look at what the board hands to Gain.** A pedal's model is looked at for numbers that are not finite, but our own Tone, Blend and Level after it are not, and neither is the Boost. A model whose output is a number beyond about 1e36 can leave the Tone filter or the Boost's low cut holding something that is not a number: every piece after it is then not a number, the amp sound's check makes it silence and counts it, and nothing clears those filters (`clearFilters` runs only when the amp's last look fails, and the amp sound's check has already made the piece silence). It mends only when that pedal is switched off and on, its Tone is at 5, or the board changes. It also hands the amp sound something that is not a number, and an `LSTM` amp sound does not recover from that until it is loaded again. One loop over the piece after the board: if it is not all numbers, make it silence, clear `boostCut` and every stage's `shelf`, count it. The files' check already refuses output that is not numbers, so this needs a file made to do it.
- **No measuring while the band is recorded or counted in.** `measureUnmeasured` asks `takeRunning` first and tries again four seconds later.
- **The index says how its costs were measured** (`measured="2"` on `<Amps>` and `<Pedals>`). An index that says anything else has its costs measured again after launch. Without it, a figure once written is never looked at again, however it was made.

**The deviations from the plan, judged:**

| What was built | Verdict |
|---|---|
| A `.nam` in `Pedals/` with no entry in the index is left alone: not listed, not played, not deleted (7.1 said it would be listed as a pedal) | **Accepted; the plan was wrong.** A pedal is its file and its look, and without the index there is no look: no name, and above all no list of knobs, so listing it would mean drawing a pedal the engine has to make up. A board that names it shows it as not on this Mac (7.4), and adding the same file again takes it up without copying. What it costs: a player who brought the folder without its index has to find their own copy of the file; Live Room's copy, under a 64-letter name, is not something to send them to. If that ever happens to the band, the cure is for Find the file... to look in `Pedals/` first |
| A pedal the band does not have (no entry in the index) has every parameter of its place hidden and at rest; its settings are kept as the element they were read from | **Right.** Nothing a phone does can then change settings for a pedal that is not there, and they are written back byte for byte. A pedal the band has but cannot play now (its file gone, or no room) keeps its parameters shown: a phone has a card whose controls do nothing until `board` tells it why (for P5, below) |
| Costs that are missing are measured by the loader starting four seconds after launch, one file at a time | **Accepted, with the measuring changed (below) and one thing asked for (not during a take).** After the first deploy of a build that keeps costs, every amp sound the band already has is measured once: about a sixth of a second each on a fast core, a few seconds in all, while Superior Drummer and the amps are still loading. That is why the figure must not depend on what the Mac is doing |
| Moving a pedal along the board does not raise `shape()` | **Right for what phones show today** (cards by place, and a move changes no place). **Not enough for P5:** `board` in `/params` is in the board's order, so a move has to tell the phone. Item 5 above |
| `Library::setHeaviestForTest` | **Accepted.** A sanitizer build is many times slower and every file would be refused as too heavy. Loader and message thread only, never the audio thread; called by `Tests/amp_tsan.cpp` alone and by no command a phone or a test copy's remote can send. It must stay so: nothing in `Remote.cpp` may reach it |
| The Boost's switch is held with the pedals'; its Drive and Tight are not | **Accepted.** They mean the same on both boards and are ramped. Through `setState` (a scene, a preset) the Boost's switch too is written before the count goes up, with every other parameter outside the pool, so it reaches the old board some tens of milliseconds before the dip, as the amp's knobs do (accepted in 5a) |

**The usual list (`docs/realtime-rules.md` 8):**

- **Allocation, locks, logging, system calls:** none on the audio thread. Read, and measured: heap calls 0 from the first piece with three pedals of every kind, in blocks of 1 to 4096 and through nine changes of board.
- **What is shared between threads:** the parameters (atomics, read once a piece); `askedSerial`; the three slots of `Slot<Board>`; `working`; the counts for tests (`dips`, `boards`, `pedalPieces`, relaxed, one writer). `takenSerial`, `held`, `boardDip`, the stages and their models are the audio thread's own, touched elsewhere only in `prepare`, which never runs beside a block (3.4's standing condition; the sanitizer test pauses its audio thread for it, as a host does).
- **The hand-over:** `exchange` only, acquire and release. The audio thread takes a `Board` only when `outgoing` is empty and it alone fills `outgoing`, so the store at the bottom of the dip never overwrites one. Twenty boards asked for in a second: 14 taken, the last plays bit for bit as a fresh amp given that board, no model left alive.
- **Freeing:** never on the audio thread. A board's models leave inside the `Board` they came in; `~Board`, `~Impl` and a change of rate free on the loader or where the audio is stopped.
- **Denormals:** `ScopedNoDenormals` covers the block, the pedals' models and filters included, and a model resting on silence.
- **Reset and prepare:** `reset` clears the stages' Tone filters with the amp's and the transposer; `prepare` snaps every stage and finishes a change caught half-way; a change of rate frees the board where nothing plays and asks for it again with a new count.
- **Block sizes:** every ramp and the dip are counted in samples. The exchange happens at the first piece after the fade has reached 0, so a dip is up to 63 samples longer in some blocks than in others. Tone's easing is a step a piece, as the amp's tone knobs.
- **The footswitch:** 30 ms against the pedal's own input; off and faded, the stage is skipped whole, the model run on silence for 8192 samples and then not at all; on again it starts under the fade with its knobs snapped and its Tone fresh.
- **Bad numbers:** a model's piece that is not all numbers is replaced by the pedal's input and counted; see "asked for" above for what follows the model.
- **Latency:** none added, 0 reported.

**The band's room: the decision.**

- **What was found.** `costPercentOf` runs five times 120 pieces and takes the lowest of the five medians. For a light file that is a few milliseconds in all. The loader is a low-priority thread that has been asleep; raised to the fast cores, it takes longer than that to get there and for the core to come up to speed. So the figure depends on what the thread and the Mac were doing in the moment before. Measured by the review, from a low-priority thread woken from sleep, ten to twelve times for each row (percent of a 64-sample piece, lowest to highest):

| File | As built | Sixteen windows of 10 ms, the lowest |
|---|---|---|
| A2 at Full | 2.48 to 4.12 (most often 3.8) | 2.41 to 2.49 |
| A2 at its smaller size, as a pedal plays it | 0.77 to 0.96 | 0.334 to 0.336 |
| An A1 Nano as a pedal | 1.83 to 2.23 | 0.79 to 0.81 |
| The same Nano beside four threads playing as an audio thread does | 0.83 to 2.19 | 0.82 to 0.89 |
| A2 at Full beside those four | 2.89 to 3.37 | 2.45 to 2.49 |

This is what plugin-host saw (2.40 offline against 3.49 in a test copy; one pedal at 0.79 and at 1.56; six amp sounds and 18 small pedals counting 33). The offline test reads low only because its thread is already hot. The "too heavy alone" bar of 12 is judged on the same figure, so a file near it can be refused on one try and taken on the next.
- **Decided: keep measuring, and measure for long enough.** Each file is measured once, when it is added or first found without a figure, over sixteen windows, each at least 10 ms and at least 32 pieces; a window's figure is its time inside `process` divided by its pieces; **the lowest window is the file's cost**. About a sixth of a second for any file that can be played. The first windows are the warm-up (a separate warm-up changed nothing). The lowest and not the middle, because everything that disturbs a measurement makes it longer and none makes it shorter: the lowest is what the file costs on a fast core with nothing in its way, and it is the same on a quiet Mac and beside a band to within a few percent. The cut-off for a file far beyond anything playable stays: once a quarter of a second has gone and the mean so far is over half of real time, that mean is returned.
- **Why not the other ways.** *The middle of several runs* does not help: every run of a few milliseconds is cold in the same way. *A quiet thread* cannot be had on a Mac with a band playing through it. *A fixed table by kind and size* would be the same every time by construction and was the fallback, but it needs a formula for each kind Core has and for each new one, it is wrong for a shape nobody tabled, and the measurement turns out to be repeatable to a few percent once it is given time. *A higher limit* would have kept figures that are wrong by a different amount for each file.
- **The limit stays 30 until P7.** It was worked out in these very units (5a's, a hot fast core). Counted properly: six A2 amp sounds at Full are 14.5; with three two-size pedals each 20.5; with three A1 Nano pedals each 28.9. Offline, six amps counting 30.9 (A2 at Full, three A1 pedals and a cab each) took 34 % of a 64-sample piece on average and 41 % in the slowest piece: a point of the count is a little over a percent of the piece.
- **A figure, once kept, stays.** It is this Mac's, in the index. It is never measured again by itself (a pedal must not lose its room because the Mac was busy one evening). Deleting a pedal and adding it again measures again; that now gives the same figure to a few percent. **Changed by section 15b (2026-12-13):** what is kept is the file's figure beside a reference's from the same window, because a figure taken in Low Power Mode was kept at twice its size. A file still never loses room because the Mac was busy: this Mac's reference only ever goes down.
- **No deploy from a tree that has `c12f89a` until item 4 is in.** The first launch of such a build measures every amp sound the band has and writes the figures into the band's own index for good.
- **What P7 must confirm**, at 64 samples on the band's interface with Superior Drummer playing (the figures in 1, 2, 4 and 5 are the architect's starting values):
  1. **The figure repeats.** Each of the band's own amp sounds and pedals measured ten times while six players' amps play: highest over lowest no more than 1.1. (A test command that measures again without keeping.)
  2. **The count is honest.** The time the six amps take in each block against their count: the share of the piece for each point, written down. If it is over 1.5, `bandRoom` comes down in proportion.
  3. **No late block in ten minutes at the limit:** boards filled to `bandRoom`, Transpose on for all six (its searches come in lumps, 5c), footswitches pressed, a scene that changes every board every few seconds (the loader building eighteen pedals beside the audio), and a file added every half minute (a sixth of a second flat out on a fast core at the highest priority, beside the audio thread).
  4. **The slowest block at the limit is under 70 % of the block's time.** The rest is for what macOS does to any thread now and then.
  5. **`bandRoom` is then eight tenths of the highest count that passes 3 and 4.** If that is under 21 (six A2 at Full and three two-size pedals each), the owner chooses between fewer pedals and amp sounds at Lite.

**For the phones (P5): what a phone may rely on, and what it may not.**

- **`i` names a parameter of the amp, and for the pool that is a place, never a pedal.** The amp's thirty parameters are fixed when it is made; `p1On` to `p3Level` keep their `i` whatever stands on the board.
- **A place is a pedal's only while that pedal stays on the board in one sitting.** Moving it keeps its place. But settings that bring a board to an amp that does not have those pedals (the app started, a band opened, a preset or scene with other pedals) give out places anew: the same pedal can be `p2` this evening and `p1` tomorrow. (Corrected 2026-12-13, section 15d point 2. This said "in the board's order" of all of them, which is true only of a new amp, whose places are all empty. In an amp that has a board, a pedal that stays keeps its place and a new one takes the first empty place before one that is being left: which place it gets depends on what stood there before.) **A phone keeps nothing about a pedal by `i` or by place beyond the `shape` it was read under.** What says which pedal a place holds is the group's name in the `/params` of that `shape`, and `board` once it is there.
- **Cards come in the pool's order** (the Boost, then places 1 to 3), which is not the board's order after a move or a load. The board's order is `board`'s alone.
- **`shape` goes up whenever `/params` would say anything else:** a name, which parameters are listed, and (item 5 above) the order. On a `/values` whose `shape` is not the list's, the phone draws none of those values, asks for `/params`, and draws again.
- **`param` should carry the `shape` its list was read under, and the desktop should do nothing when that is not the amp's `shape` now.** Without it, a knob turned on a list that is a moment old lands on whichever pedal now stands in that place. Both sides are on the message thread, so the check is exact. A `param` with no `shape` works as today (every other plugin; older pages).
- **A hidden parameter is refused, as built** (`param` does nothing for one that is not automatable).
- **A pedal the band does not have has no card.** One that is passed by for lack of room or because its file has gone has a card whose controls do nothing: `board`'s `state` is what lets a phone say so and grey it. Until `board` is there, that card looks alive.
- **For a moment `/values` is ahead of the sound.** While a board is being built (tens of milliseconds, more with several in the queue) the parameters are already the new board's and the sound is still the old one's, held. Nothing for a phone to do.

**Accepted, and why:**

- The three in the table above (the Boost's knobs; `setState`'s order; the two dips that need a stalled message thread).
- **A dip that changes nothing.** With item 2, a board overtaken in the 10 ms of its own fade is handed back at the bottom of the dip and the old board fades in again, then the later board has its own dip. It needs two changes of one board within a build's length.
- **Loads wait behind the loader's other work.** One thread loads, checks and measures for every amp; a measurement is now a sixth of a second. A scene recalled while a file is being measured waits that long for its sounds. Adding a file is not allowed during a take.
- **`measureUnmeasured` writes the index once for each file it measures.** A few small writes on the message thread shortly after launch, once in the life of a data folder.

**Not checked:** 64 samples on the band's interface with six amps, full boards and Superior Drummer (P7); a real pedal file, by ear or otherwise; the changes asked for, beyond the hold's test on a copy; the offline tests under the sanitizer (not run again); `Tests/amp_heap.py`, `amp_transpose.py` and `amp_page.py` (not run again: nothing they test was touched); a phone; the installed app.

### 15a. P4a as built, and a copy written again (architect, 2026-12-12; `9cbad30`)

**Read, not run by the architect.** The change to `Source/Amp.cpp` and `Amp.h` was read whole, with the re-added pedal's test in `AmpTest.cpp` and its checks in `Tests/amp_engine.py`. Plugin-host's runs: `amp_engine` ALL PASS 347, `amp_heap` 31, `amp_band` 189, `amp_hold` ALL PASS (leaked 0 of 1000 changes, where the amp as it was leaked 287 of 300 once the test was sharpened), `amp_tsan`'s threads for 60 s with no report. None of them was run again for this section.

**The six required and the three asked for are in, as section 15 words them:** `readBoard` (the parameters first, the count last, into `knobsNow` and `boostWanted`; nothing else on the audio thread calls `get()` on the pool or on `boostOn`); a board overtaken is handed back at the top of `takeBoard` with nothing exchanged and nothing snapped; an announced count is always asked for; `costPercentOf` is the lowest of sixteen windows; `shape()` goes up on a change of order; `Tests/amp_hold.py`. And: the last look at what the board hands to Gain; no measuring during a take; `measured="2"` in the indexes.

**One new thing on the audio thread: `boardsPassed`**, a count of boards handed back unplayed (`Processor::boardsPassedBy()`; a test copy's `/amps` shows it as `boardsPassed`). One relaxed `fetch_add` on an atomic with one writer, as `dips` and `boards` are. Accepted.

**New with this change, and not in the plan: a file the band already has, added again, puts a damaged or lost copy right.**

- **What it does.** A saved pedal, an amp sound or a cab is its file, kept in Live Room's folder under its fingerprint. When the same file is added again, the copy is looked at: it is whole only if it is there, as long as the file, and has the fingerprint its name says. If not, it is written again (beside its place and then moved there, so the name never holds half a file) and the answer says so: **`replaced`**, on `amp::PedalAdded` (with `known` and `knownAs`). **The same for an amp sound and a cab** (`amp::Added::replaced`; `51834f7`, read before it was committed and again after: the same) **is judged here with the pedal's.** Nothing else about the pedal or sound changes: its name, look, knobs and cost are the band's as they were, and it is listed once.
- **Who is told.** Every amp that has that pedal on its board asks for its board again (`Library::tellAmps (id)`, `Processor::pedalsChanged ({}, id)`, `requestBoard (true, ...)`); every amp that plays that amp sound or cab asks for it again (`Processor::soundReplaced`, which calls the ordinary `request` for the cab, the amp sound or both). An amp that has neither loads nothing. With the copy whole, nothing is written, nothing is asked for and nothing dips.
- **Checked for the audio thread, by reading: nothing new reaches it.** The file is read, compared, written and moved by the loader's job (`Library::addPedal`, `add`; `checkPedalFile`, `checkAndCopy`); `addPedalNow` and `addNow` do the same on the caller's thread and are for callers with no message loop (the offline test). The answer is taken on the message thread (`acceptPedal`, `accept`). What the audio thread then sees is an ordinary board or amp sound arriving through `Exchange`: the count goes up before the job is queued, the playing board's switches and knobs are held until the new one is there, and it is taken in **one dip for each amp that has it** (plugin-host's test of the pedal: one board, one dip; an amp without it, none; the Level knob where it was; no bad block. The amp sound's and cab's tests came with `51834f7`; they are in `Tests/amp_engine.py`, which the review ran on 2026-12-13: ALL PASS, 417). A board built from a copy that is still unreadable arrives with that place empty and the hold ends all the same.
- **Why the board is asked for though it is "the same board".** What plays in that place was built from the copy that was lost or damaged, or nothing was built. The board's name has not changed, so `requestBoard` is told to ask even so. A pedal that was playing well from a model built before its copy was damaged gets a dip it did not need: accepted, it is one dip and it cannot be told apart.
- **Asked for, not required: the engine itself should refuse to add a file while the band is recorded or counted in** (`Library::add` and `addPedal` answering as `removePedal` does when `takeRunning()`). Adding a file could already bring a pedal to boards that named it while it was missing; with this it can dip any amp that has it. Today only the Mac's page keeps that out of a take ("Not while recording: press Stop first."), and a dip in another player's wet take is the kind of thing the take rule is for. **In since `457e041` (2026-12-13):** `add`, `addNow`, `addPedal` and `addPedalNow` answer "Not while recording: press Stop first." while a take runs. Asked when the file is handed over; what is left of it, and why it is not to be closed by a second refusal: 5e section 15, asked for, 2.
- **For the phones (P5): a pedal's `state` can change with no change of `shape`.** A copy written again, a file found, room freed, a load finished: the card's parameters are the same, so `shape` does not move, and a phone that reads `board` only with `/params` would go on showing the pedal as missing. `docs/protocol.md` section 7 now says how the page learns it (`states` in `/values`). To be built with `board`.

### 15b. A file measured while the Mac is slowed: the decision (architect, 2026-12-13; step P4b)

**What was found (plugin-host, while testing the Doubler, `457e041`).** With the Mac on battery in Low Power Mode, every thread that is not the audio thread's runs at half speed, evenly: an amp sound measured 5.12 where it measures 2.47 on mains, a small pedal 0.67 for 0.33, and the Doubler's own test read 0.880 for 0.436 and 0.0171 for 0.0085 microseconds (2.07, 2.03, 2.02 and 2.01 times). The audio thread's blocks took what they take on mains. `costPercentOf` runs on the loader's thread, raised to the fast cores, and in that mode the raising no longer makes it as fast as the audio thread. So `Tests/amp_band.py` counted its band at 42.7 of 30 where it counts 20.8, **and a file added in that mode is written into the band's index at twice its cost and stays there** (section 15: "a figure, once kept, stays"). A band that adds its files on battery would be told "Computer at its limit" at half of what the Mac can play, with nothing to say why, and a file between 6 and 12 would be refused as too heavy alone.

**Decided: a file's time is kept beside the time of a fixed reference, measured in the same windows, and what counts is the one against the other.** Whatever slows the thread slows both.

1. **The reference** is a small fixed piece of work in the app, the same kind of arithmetic as the files (best: a small model with its numbers in the code, run by the same engine through `loadNam`'s own path; a plain loop only if the test below passes with it), 5 to 50 microseconds a piece, never changed without changing the index's mark.
2. **`costPercentOf` times both in every window**, a piece of the file and then a piece of the reference, and gives back two figures from one and the same window, the one in which the file was quickest: the file's percent and the reference's percent. (**Found wanting by the review of the build, section 15c:** that window is the one where the file did best against the reference. To become the file's lowest figure over the middle of the windows' own ratios: step P4c.) (The same window, not each one's own lowest: on a core whose speed is moving, two lowest figures from different windows do not belong together.) Longer than now by the reference's share, a third of a second at most for a file that can be played; the cut-off for a hopeless file stays on the file's own time.
3. **The index keeps both** for each file: `cost`, as now, and `beside`, the reference's figure in that window. The mark becomes `measured="3"`, so every file the band has is measured again a little after launch, as happened for "2".
4. **This Mac's reference** is the lowest figure the reference has ever given on it, kept once for the library with the Mac's model (`hw.model`); another model, and it is forgotten and every file is measured again. It is timed with every file, and once by itself a little after each launch (on the loader, never during a take). It only ever goes down.
5. **What counts** (the band's count, the "too heavy alone" bar of 12, what the page shows): `cost` times this Mac's reference over `beside`, no less than `leastCost`. A file with no figure still counts 3.
6. **The limit stays 30 and the units stay the ones it was worked out in:** on a Mac that is not slowed, `beside` is this Mac's reference to a few percent and the count is what it is today.

**Why this, and not the other ways.**

- *Refuse to measure while slowed, or keep the figure as "to be measured again" and wait for mains.* Simple, and it stops the wrong figure being kept; but until then the count is still twice too high or the file is not counted at all, the two bars still judge the wrong number, and it needs the system to say that it is slowed, which is true of Low Power Mode and not of a hot Mac. A band on battery is the band most likely to be adding a file in a hurry.
- *Scale by a fixed two.* A guess about one mode on one Mac.
- *Ask the system and do something only then* (`NSProcessInfo.lowPowerModeEnabled`, the power source). Needs no reference, but it handles one named cause. Battery alone is not the cause (a Mac on battery without Low Power Mode measures as on mains, as far as is known), and Low Power Mode can be on while on mains.
- *The reference* asks nobody: it measures the slowing itself, in the same third of a second, whatever the cause. It keeps section 15's promise in a better form: a figure once kept is never wrong for good, because what is kept does not depend on the state the Mac was in. The one number that does (this Mac's reference) mends itself the first time the reference is timed with the Mac not slowed, and every file's count follows at once with nothing measured again. **What it costs:** a second attribute in two indexes, one number for the Mac, one multiplication where a cost is read, and measurements up to twice as long.

**What was tried by the review** (a program of its own, not kept; nothing of Live Room's in it): a made-up net of four sizes, 8 to 100 microseconds a piece, timed beside a reference of a quite different kind (a long plain filter), first as it comes and then with the whole program held to background priority, where this Mac (an M5) keeps it on its slow cores at a low and wandering speed. Held back, the nets took 4 to 9 times as long, differently in every run. Their time over the reference's in the same window stayed where it was: 11.3 against 11.0 to 11.1, 22.5 against 22.3 to 22.6, 37.4 against 39.6 to 40.7; the smallest net 3.1 against 2.5, the same 2.5 every time (a different kind of core runs the two kinds of work in a different proportion, which is why the reference should be the files' own kind of work). Low Power Mode is the easy case: plugin-host's four figures are the same two times for four quite different kinds of work. **The review did not try Low Power Mode itself** (it would mean changing the Mac's settings).

**Accepted, and said.** A Mac that has never yet run Live Room out of Low Power Mode counts everything double until it once does; then it corrects itself. A Mac kept in Low Power Mode always never does. The reference kept too low by some accident would make every count too low for good: nothing is known that makes a lowest window shorter than the work takes, and P7 measures the real blocks against the count.

**The tests (plugin-host, with the change).**

- **Offline, no setting of the Mac touched:** one check of the app's own that measures a file and prints both figures, run once as it comes and once under `taskpolicy -b` with the same data folder: the file's own figure at least twice as high held back, what counts within 15 % of what it was.
- `Tests/amp_engine.py`'s "one file measured five times" on what counts: highest over lowest no more than 1.1, as now.
- An index with `measured="2"` is measured again; an index from another model of Mac is measured again; a lower reference lowers every count at once and writes nothing but the one number.
- **By hand, once, on battery in Low Power Mode:** the two files above count within 10 % of 2.47 and 0.33, and `Tests/amp_band.py` passes there.
- `Tests/amp_doubler.py`'s two cost bars fail in Low Power Mode for the same reason. It already times a plain copy into a ring beside the class: the bars become so many times that copy (asked for, with D1d).

**For P7, one more thing to confirm:** the band at 64 samples on the interface, once with the Mac on battery in Low Power Mode. plugin-host saw the audio thread's blocks unchanged there in a test copy; if on the band's interface they are late, that is not a matter of the count, and the app should say in plain words that the Mac is saving power (for the ux-designer and the beginner-advocate then, not now).

**No deploy from a tree that has `9cbad30` until this is in**, for the reason section 15 gave for item 4: the first launch of such a build measures every amp sound the band has and writes the figures into the band's own index. **In since `1bb2414` and read (section 15c): lifted, 2026-12-13.**

### 15c. P4b as built, read by the architect (2026-12-13; `1bb2414`, `a24c62e`)

**Verdict.** Safe: nothing of it is on the audio thread, and it does what 15b decided. **The deploy block of 15b is lifted** (the Doubler's own, no deploy before D7, stands: 5e). One thing is asked for before P7, and it is a weakness of 15b's own wording, not of the build: which reference figure is kept beside the file (P4c, below). Nothing in `Source/` or `Tests/` was changed by the review.

**What was read and run.** Read whole: the two commits' changes to `Amp.cpp` and `Amp.h`; `Tests/amp_cost.py`. Run by the review, through the shared lock, one muted copy at a time, the Mac on mains and not in Low Power Mode, from the test build as plugin-host left it: `Tests/amp_engine.py`, ALL PASS, 426; `Tests/amp_cost.py` four times, ALL PASS 12 three times and one check failed once (below). Not run by the review: `amp_band`, `amp_hold`, `amp_heap`, `amp_tsan` (plugin-host's runs are relied on). **Low Power Mode itself has still not been tried by anybody since the change.**

**As built, and where it differs from 15b.**

| 15b | As built |
|---|---|
| The reference: a small fixed model of the files' kind | **Two**, built by Core from numbers made in the code (`referenceShape`, a generator with a fixed start) through the path every file takes (`loadNamWith`): a WaveNet of the kind shared before 2026 in its "nano" shape and one in its "feather" shape, run one after the other on the piece the file was given. 26 to 27 microseconds a piece of 64 on this Mac (2.0 %). Why two: held to the slow cores the kinds of file do not slow by one factor (the wider shapes of the older kind by 0.86 to 0.90 of what the current kind, the nano shape and an LSTM do), and beside one of each every kind stays within about a tenth. One for each thread that measures (`thread_local`); built the first time that thread measures. Never changed without changing the mark |
| Both figures from the window in which the file was quickest | So. A window ends when the file has had 10 ms or the two together 20 ms, and 32 pieces: 0.28 to 0.37 s for every file tried |
| The index keeps `cost` and `beside`; the mark "3" | So, to three decimals, rounded where the figures are made (`asKept`), so that what is in memory is what is read back |
| This Mac's reference: the lowest seen, with the Mac's model | `Library::reference()`, in `Amps/index.xml` with `mac` (`hw.model`), for the pedals' index too. Taken from every measurement, and timed by itself four seconds after each launch, before the files that have no figures, never while a take runs. Only ever lowered; lowered, every file counts anew at once and one number is written |
| What counts: `cost` times this Mac's reference over `beside` | `countedOf`: so, **and never more than the file's own figure**, no less than 0.01; with no reference known, as timed. `Sound::cost`, `Pedal::cost` and `Added::costPercent` are what counts, so nothing that reads them changed its meaning; the two figures as measured are `timed` and `beside` |
| An index with another mark, or from another model of Mac | Listed as before, its figures and its reference not used, every file measured again after launch |

**Checked for the threads, by reading.** No change inside `Impl`: nothing the audio thread runs was touched. The reference models are built and run on the measuring thread only (the loader's in the app) and are never given to an amp. `macReference`, the two figures and every index are the message thread's; the loader is handed the reference by value when the job is queued. A lowered reference tells nobody to load anything: it calls `onChange`, and the band's count reads the library's figures each time it is asked (`roomTaken`), so no dip can come from it. A measurement is at most a third of a second flat out on a fast core, twice what it was; never during a take, as before. `measureNow` and `referenceAloneNow` are for a command-line check with no message loop and say so.

**What the review's runs gave.** Unslowed: a file's figure repeats to under 1 % (five times 0.814 to 0.820), and the reference beside it stands at 1.970 to 1.993 %. **Noted:** this Mac's reference is the lowest ever seen, so after a few measurements it stands 1 to 3 % under the figure beside any one file, and every file counts that much under its own figure (an amp sound timed at 2.440 counts 2.39). Small, the same for every file, and P7 holds the count against the real blocks. Held to the slow cores (`taskpolicy -b`), four runs:

| | Part 1: files known unslowed, measured held | Part 2: files added held from the start, the reference then timed unslowed |
|---|---|---|
| What a file counts, against what it counts unslowed | 0.890 to 1.090; 0.900 to 1.066; 0.886 to 1.080; 0.901 to 1.081 | **0.548 to 1.040**; 0.842 to 1.098; 0.877 to 1.054; 0.865 to 1.029 |
| The file's own figure, held | 3.3 to 6.9 times what it was | |

**The bars (asked: is 25 % for part 2 acceptable).** 15 % was this plan's guess, made before any file had been measured held. That a stand-in which is harsher than what it stands for needs a wider bar is acceptable: `taskpolicy -b` moves the program to the slow cores at a wandering speed, where Low Power Mode slowed four quite different kinds of work by the same two times. **But the wider bar does not cure what it was widened for.** plugin-host saw one file at 0.799 in three runs; the review saw one at 0.548 in four (a chain of an LSTM and a small net; every other file in that run stood at 0.86 to 1.04). What the two took in that measurement cannot be said: the program measures each file twice, once to add it and once for the table, and the table prints the second while the index keeps the first. As it stands part 2 has failed one run in seven on one file, and a check that fails now and then by chance teaches everybody to run it again. Part 1 has never been outside 0.867 to 1.116 in eight runs, which is 1.7 points inside its bar at the low end: too near as well.

**Part of the cause is 15b's own rule, and that part has a small cure (step P4c, asked for; plugin-host).** 15b said: both figures from the window in which the file was quickest. One window's pair is one sample of a ratio that wanders on a held core. The review's own program of 15b prints a second figure that the plan did not take, the **middle of the sixteen windows' own ratios** (the file's time over the reference's, window by window), and it was run again for this review: four made-up nets, 24 held measurements of each. Against the unslowed ratio the pair from the best window stood at 0.897 to 0.977, 0.960 to 0.995 and 1.033 to 1.105; the middle ratio at 0.959 to 0.968, 0.973 to 0.991 and 1.072 to 1.080 (the smallest net 0.75 to 0.77 by either: a kind of work that slows otherwise, which no pairing cures). So the middle is three to eight times steadier. **It showed no measurement as far out as 0.55, so whether the middle cures that one is not known; that is for step 4 below to show.** So:

0. `Tests/amp_cost.py`'s tables print the figures the index holds (`listedTimed`, `listedBeside`, which the report already has) beside the second measurement's, so that a file that falls out can be read.
1. `costPercentOf` keeps each window's ratio, and gives back as `beside` the file's lowest figure divided by the middle ratio. Unslowed and steady the two are the same number. The file's own figure is the lowest window's, as now.
2. What lowers this Mac's reference is the lowest reference figure actually timed in a window, a third figure given back, not the `beside` worked out in 1 (which could be lower than any the reference ever gave; `lowerReference` is given `beside` today). The cap in `countedOf` already keeps a file from counting more than its own figure.
3. Nothing stored changes its form and the mark stays "3": nothing has been deployed with it, and a file measured before the change stays right wherever its two figures were right.
4. Then both parts of `Tests/amp_cost.py` are run ten times, the figures written down, and each bar set five points outside the widest seen. If a file is still thrown far out, what its windows gave is printed and the architect is asked before anything more is built; if nothing better is found, its check becomes "the middle file within 15 %, no file under a half or over double", with every file's figure printed: that still tells a mechanism that works from one that does not (2.4 to 4.2 times), which is what the stand-in can tell.

**Why this does not hold up a deploy.** What 15b was decided for is Low Power Mode, where everything is slowed alike and the pair and the middle are the same. The wandering shows only where kinds of work are slowed unalike and the speed moves within one measurement, which is known only of a program held to the slow cores; the app raises its measuring thread to the fast cores and is not held there. And before P4b the same state gave figures 3 to 7 times too high.

**Point 4 of 5e section 15 (an answer that arrives as a take begins): not wanted.** plugin-host found that putting the answer off would leave a copied file with no entry in the index for as long as the take lasts, and a copy with no entry is listed at the next launch as a sound with no name; to do it properly the copy would have to move behind the answer, a second job on the loader with the races of `addPedalTry` over again. Against that stands one dip in the first third of a second of a count-in, when a file was handed over in the very moment before Record. **Accepted for good as it is.**

**Still to do by hand, by the owner or with the owner's yes (P7's list): the Mac on battery in Low Power Mode.** The two files of 15b count within 10 % of 2.47 and 0.33, and `Tests/amp_band.py` passes there. Until that is seen, "right in Low Power Mode" rests on four figures taken before the change and on the stand-in.

**Not checked.** Low Power Mode. An Intel Mac (`hw.model`, the reference's cost and the two shapes there). A hot Mac. How the reference stands after months of use.

### 15d. P5 as built, read by the architect (2026-12-13; `56e3588`)

**Verdict.** Safe, and right as built. **Nothing of it is on the audio thread:** `shape`, `board` and `states` are made in `Remote::describePlugin` (reached through `askMessageThread`) and the refusal of a stale `param` in `Remote::apply` (reached through `callAsync`), both on the message thread; the board is read from memory only (`Processor::board()`, `Library::findPedal`, `isLoading()`: no file is asked for), four times a second for a phone on that screen. Every plugin but this amp is told `shape` 0 and nothing else changes for it: its `param` is as it always was. Two things were asked of this review, the base of `shape` and the places after a scene, and both are answered below: **the base stays where it is, and the words about places were wrong, not the code.** **One thing is required before the deploy, and it is not in the engine: the page's new parts have never been drawn** (point 3). It does not hold up P7.

**What was read, and what was not run.** Read: the commit's changes to `Source/Remote.cpp`, `Source/Engine.cpp`, `Assets/remote.html`, `Tests/lr.py`, `Tests/mix_doubler.py`, `Tests/phone_pan.py` and `docs/protocol.md` whole, the head of `Tests/phone_pedals.py`; in `Source/Amp.cpp`, `applyBoard`, `showPlaces`, `board`, `announceBoard`, `requestBoard` and `findPedal`; in `Source/Engine.cpp`, `assignPlugin` and `clearPlugin`; JUCE's `AudioProcessorGraph::addNode` and its JSON reader. No test was run again: companion-sync's figures are relied on (`phone_pedals.py` ALL PASS 29, `phone_pan.py` 84 checks and 0 failed, `mix_doubler.py` ALL OK 92). One thing was done that is not a test: the two scripts in `Assets/remote.html` were given to the Mac's own JavaScript engine to parse, and both parse. That says the page has no error of spelling. It does not say it draws.

**1. The base of `shape`: Remote's, as built. Accepted.** The amp's own `shape()` starts at 0 in every new amp, and a new amp can give out its places otherwise than the one before it (point 2), so a phone that slept across a new amp could hold the number of another list. `shapeFor` in `Remote.cpp` tells the amp's count above a base: `((start second % 100000) * 1000 + node % 1000 + 1) * 1000000 + count`.

- **It belongs in Remote.** The amp's count is right for everyone who lives no longer than the amp does (the Mac's page holds the amp itself, and is made again with it). Only a phone outlives an amp, so the number a phone is told is the protocol's to keep apart. `describePlugin` and `param`'s check ask the one function, on the one thread, so the check is exact.
- **Overflow: none.** The largest base is (99 999 000 + 1000) times a million, 1.0e14; 2^53 is 9.0e15, ninety times more. It is an `int64` on the Mac, written to JSON as its digits and read back as a whole number (JUCE's reader keeps fourteen digits as an `int64`; the page's own reading and writing are exact under 2^53). `node % 1000 + 1` is 1 to 1000 and never 0, so the 1000 of one second cannot be taken for the 0 of the next. The amp's count would have to pass a million to reach the node's digits: not reachable.
- **A node is never used twice while the app runs.** The graph counts its nodes up (`addNode` with no id given) and `graph.clear()` is called only as the engine ends. Two amps alive together always differ, and so do an amp taken away and the one put in its place.
- **Two amps.** The page drops its list whenever another instrument's screen is opened (`openPlugin`), so one player's amp is never compared with another's: only with what stood in that same instrument before.
- **What is not exact, by reading, and accepted.** Two remainders. *The node, `% 1000`:* the thousandth node made after an amp's gets that amp's base. Every plugin chosen, every player added and every drum plugin's tap is a node, and scenes that keep a player's plugin make none; a thousand in one sitting is a great many. A repeat then needs the same instrument's amp replaced by one made exactly a multiple of a thousand nodes later, at the same count, while a phone slept on that amp's screen. *The start second, `% 100000`:* two starts a whole multiple of 27 h 46 min 40 s apart, to the second, have the same base, and the same band read again gives the same nodes and very likely the same count. One chance in a hundred thousand for each pair of starts that a sleeping phone spans. **What a repeat would cost:** until that board next changes, that one phone shows the old names over the new values, and a knob turned on it lands on the pedal now in that place. Nobody else's phone, nothing in the sound that the player did not turn, nothing lost.
- **Asked for, not required: one count for every amp of a run (plugin-host, with P4c or the next change to `Amp.cpp`; then companion-sync's one line; not before P7).** `shapeNow` drawn from one count that all amps share (`shapeNow = ++all`, an atomic, at the amp's making and wherever it goes up today), so that no two amps of a run ever show the same number and none comes back. Then `shapeFor` is the start second, whole, times a million, plus the amp's `shape()`: 1.8e15 today, under 2^53 until the year 2255, with no node and no remainder in it, and a repeat would need a run to count a million changes for every second that passes before the next start. It is exact and it is said in one sentence. `Tests/amp_engine.py`, `amp_band.py` and `phone_pedals.py` check that `shape` goes up or differs, never what it is (read), so they hold. **Why not required:** what it closes cannot be met in a rehearsal, and `Amp.cpp` is better left alone between its tests and the room.

**2. Places after a scene or a preset: the words were wrong; the code stays.** companion-sync saw that a scene bringing Red Fuzz to an amp that had Green Drive put Red in the second place, and that only a new start put it in the first. That is `applyBoard` as written, for a person's change and for settings alike:

1. a pedal that is on this amp's board already keeps its place;
2. a pedal that is new to it takes the first place that is empty;
3. only when none is empty, the first place that is being left;

each in the board's order. So the places are given out 1, 2, 3 in the board's order only in an amp whose pool is empty: a new one (the app started, a band opened, the plugin chosen). Section 15 ("For the phones") and `docs/protocol.md` 7 said "in the board's order" of every scene and preset; both are corrected. **Why the code is the one to keep:**

- **A place that is left goes hidden, and that protects a turn that names it.** With Red in the second place, the first is empty after the scene: a `param` for Green's old Drive, from a page that sends no `shape` or from anything else that kept an `i`, is refused as a hidden parameter instead of landing on Red. Places given out afresh would take that away. (With `shape` the refusal is exact either way; this is the second line behind it, and the only one for a `param` without `shape`.)
- **A pedal that is in both scenes stays where it is.** Given out afresh, its parameters would move to another place at a recall for no reason anyone could hear or see.
- **Nothing is kept by place.** The settings name pedals by id in the board's order (`<Board>`, read), the Mac's page reads `board()`, and a phone keeps nothing by `i` beyond its `shape`. So no file and no screen is any different for the choice.
- **It would mean changing `Amp.cpp` after its review and before the room, for nothing.**

**What follows for a phone is section 15's rule, and more strongly:** which place a pedal gets depends on what stood on that amp before, so the same scene can give two lists in one evening, not only "tomorrow". This is what makes a base for `shape` necessary (point 1), and it is why `board`, not the order of the cards, says the order.

**3. The page (`Assets/remote.html`).** Read, and it does what `docs/protocol.md` 7 says: the list is asked for again when `shape` differs or `states` does not fit `board`, and until it arrives none of the new values is drawn; `param` carries the `shape` held when the knob was turned (taken when the command is made, not when the 70 ms wait ends); the cards are put in `board`'s order by the `i` of each entry's switch; a pedal the band does not have gets a card with its name and the reason; "computer at its limit" dims the card and leaves it working, as on the Mac. For every other plugin the screen is as before but for one plain `div` around a card's controls, which changes no rule of the page's styles (read).

- **Required before the deploy: the page drawn, once (mobile-app writes it, qa-tester runs it in the round before the deploy).** `Tests/phone_pedals.py` and `phone_pan.py` talk to the desktop as the page would, through a `Phone` class in Python that copies `loadPlugin`, `poll` and `setParam`; neither loads `remote.html`. A test copy answers on 127.0.0.1 only, so no phone can open this page before a deploy: **as things stand its first drawing would be on the band's phones.** And the new parts of My mix (a channel's name opening its pan and M) run for every player on every phone, amp or no amp. `Tests/page.py` already drives the page in WebKit and collects its errors. One pass, with a band of the check's own (`lr.own_band`): My mix with a channel opened, on a pair, on one output and with a doubled amp in it; the amp's Pedals section with the Boost and two made-up pedals, one of them without room and one whose file has gone; the Levels section with the Doubler on, the player's mix on one output and on a pair; the same on a narrow phone; no page error in any of them, and the pictures looked at.
- **Noted, asked for with the phones' own amp page (phase 6): cards by `board`, not by name.** The page still files a place's parameters by the group's name, and then finds each entry's card by its switch. Two pedals of one name on a board, or a pedal a player has named "Boost", share one card under that name, and the second gets a card with a name and nothing in it. `board` has each entry's `on` and `knobs`: the cards can be built from those and the names left to be only names. Read, not tried; nothing checks that two saved pedals have different names.

**The tests' band.** `phone_pan.py` and `phone_pedals.py` begin with `lr.own_band()` and read nothing of the band's folder (5e section 15, asked for 3: in). `Tests/amp_page.py` (D7) begins with `lr.fixture_band`, which still copies the band's plugin list and audio device settings (`plugins.xml`, `audio.xml`), not its band and not a take. Whether the owner's "made-up only" reaches those two files is the question already put in 5e section 15; it is not this step's to settle.

**Not checked.** The page in a browser or on a phone (required, above). A phone asleep across a real restart of the installed app. The iOS wrapper. Whether `Tests/wk.swift` still builds. Nothing was run but the parse.

## 5e. The Doubler (planned by the architect, 2026-12-12; the owner chose Neural DSP's way by ear the same day, and sections 1 to 12 are that plan; a first class of another method was built and reviewed, section 13; the class was written again for the owner's choice and reviewed, section 14: safe and ready for the amp; the owner listened again, D2b, and said "Ours, equal loudness."; in the amp, D3, and in the engine, D4, and reviewed, section 15: safe; the detector changed after harder made-up playing, D1d, and read, section 16: safe, accepted; the phones' mixes, D6, and the control on the page, D7, built and read, section 17: safe, the block on a deploy before D7 lifted; the phones' one rule, D9, built and read; **the deploy may come before the room, D8, on six conditions: section 18**; not deployed)

The owner asked for it in these words: "add a doubler". It goes on Neural Amp Modeler's page, in the right group of the top strip, which holds only Output level and its meter today (`Design/07-built-in-amp.md` A3 and A14.7). A doubler makes one guitar sound like two takes of the same part, one on each side. This section is the method, what stereo means through the app, the rules for the audio thread, the settings and the order of work, written before the ux-designer designs the control. **Built so far, in no program a player runs: the measurement of Neural DSP's doubler (D0), and a first class that made the second take by a slowly drifting distance (D1). The owner listened to both on 2026-12-12 and chose Neural DSP's way: a new distance at each struck note, then held. Sections 1 to 12 are the plan for that; the class has been written again for it (D1b, `bdb50a3`) and reviewed (D1c, section 14). Section 13 is the record of the first class, its review, and what was found in Neural DSP's.**

**What the numbers are.** Sections 1 to 12 were written before the class was, so every figure of the class's own in them is a target and says so; what the class as built measures is in section 14. What the method rests on was measured: Neural DSP's doubler (D0), and review programs that were not kept (the attack detector and the held distance in section 13, the crossfade's length in section 2). Nothing was measured for the engine's part (sections 3 to 5), and the only listening was the owner's, to the first class's files and Neural DSP's. What it rests on was read in the code as it stood (with plugin-host's unfinished pedal engine in the tree): `Source/Amp.h`; in `Source/Amp.cpp` the end of `Impl::piece`, the constructor's buses, `isBusesLayoutSupported` and `processBlock`; in `Source/Engine.cpp` `rewire`, `GainProcessor::processBlock`, `MasterProcessor::processBlock`, `mainSides`, `sendSides` and `updateMixer`; in `Studio.cpp` the channels of a wet take; `givesTwoSides` in `Remote.cpp`; and, for the plugins the band knows, only the names of their doubler's parameters in `Assets/remote.html` ("Doubler Active", "Doubler Spread"). The band's saved session was read, and only read: the Main mix and all three players' mixes play from pairs of outputs today. Not read: `AmpPage.cpp`, the Mixes tab.

**Order of work.** The pedal engine has landed and is reviewed (5d section 15), and its step P4a is in (`9cbad30`; 5d section 15a), so `Amp.cpp` is free for D3. The class is written and reviewed (section 14), and the owner has listened to it beside Neural DSP's (D2b, 2026-12-12): **"Ours, equal loudness."** The class as built, the right side as loud as the left, no 1.3 dB. The owner did not answer on Spread's start, so it stays the 6 ms planned, and the knob's bottom stays 5 ms. **D3 and D4 are built and reviewed (section 15, 2026-12-13), and so is the detector's change (D1d, section 16). P4b of 5d is in and read (5d section 15c), so the amp's cost no longer holds up a deploy. The phones (D6) and the page (D7) are built and read (section 17, 2026-12-13). Next: the room (D8, with 5d's P7); what stands before the deploy is listed at the end of section 17.**

### 1. The decisions in one page

1. **What it is.** One copy of the amp's finished sound, the very samples, between 5 and 30 ms behind. How far behind is drawn anew each time the player strikes a note (Spread, plus up to 10 ms by chance) and then held until the next. No pitch movement at all, no second pass through the amp sound, no pitch shifter. This is what Neural DSP's doubler does (D0), and **what the owner chose by ear on 2026-12-12** over a copy whose distance drifts slowly, which was this plan until then (section 13).
2. **Where the two takes go.** The played take stays on the left, **the very samples the amp gives today**; the second take is on the right, **as loud as the played one**. This is the sound the word promises: two guitars, apart. The owner's choice, by ear, over the other placing (5.5).
3. **The amp's output becomes two-sided** (mono in, stereo out). Everything after the amp is two-sided already, the wet take's file included: only the amp's own output is one channel today. With the Doubler off, every byte everywhere is what it is now.
4. **A mix that plays from one output gets the played take alone:** the plain guitar, exactly as with the Doubler off. The two takes are never added together by Live Room's own mixes. Three small rules in the engine do it (section 5); only one of them touches the audio thread.
5. **While a channel is doubled its pan is not used** (it plays on both sides; the pan is kept and comes back), so no listener can be left with only the late take.
6. **No delay is added to what the player plays** and the amp goes on reporting 0. The second take is late on purpose; that is the effect, not latency.
7. **The controls:** a switch (off at the start) and one knob, **Spread: how far behind the second take plays, 5 to 20 ms, starting at 6 ms.** The same two the players know from their other amp plugins, with the same meaning. Theirs goes down to 3 ms; ours stops at 5 so that a struck note is never split between two distances (section 2).
8. **The settings stay with the player**, like Input level, Output level and Transpose: a preset neither holds nor moves them, a scene puts them back.
9. **Phones** switch and turn it through the list they already have. No new command.
10. **Cost:** one delay line, a small attack detector and one or two reads for each sample; a target of under 1 microsecond for a 64-sample piece (under a tenth of a percent; a review program of the method took 0.24), the same for every piece. It is not counted in the band's room.

The trades, said plainly. **The sound over simplicity:** two takes apart cannot be added together without sounding hollow, so the engine gets three small rules that a "wide but always safe" effect would not need (5.5). **The sound the players know over certainty:** how it sounds now depends on finding the struck notes in what is played, which the drifting copy did not have to do; in return the copy is exact and its pitch never moves. **Stability over freedom:** a doubled channel cannot be panned, and Spread stops at 5 ms where the players' other plugins go to 3. **Nothing for latency:** the played take is never delayed, so the left side cannot lose its timing to this.

### 2. What a doubler is here

**The method.** `c`, the second take, is the amp's sound `d` read from a ring of its last 8192 samples, `D` samples behind the newest. `D` is a whole number, so nothing is read between samples: outside a change, `c` is the played take's own samples, later. At each attack a new `D` is drawn, `Spread + r`, with `r` by chance anywhere from 0 to 10 ms, and it is then held until the next attack. Two players never strike a note together by the same amount twice, and that is the difference this makes; a distance that does not move is a pitch that does not move.

An attack is looked for in **`heard`: the player's sound after Transpose and before the pedal board**, the same piece of time as the amp's output. There a struck note stands out. In the amp's finished sound it often does not: a driven amp's level hardly moves at an attack (section 13: a plain detector found 49 of 49 hits of a muted riff in the bare strings and 1 of 49 in the driven sound, and Neural DSP's own, fed driven sound, kept one distance for a whole riff).

The move from the old distance to the new one is **a linear crossfade between two taps, 3 ms long**. A jump would click and a glide would bend the pitch.

| Constant (at 48 kHz; worked out from the rate in `prepare`) | Value | Why |
|---|---|---|
| Ring | 8192 samples (32 kB in each amp) | 30 ms is 5760 samples at 192 kHz: memory is safe at any rate. A power of two |
| Spread, the knob | 5 to 20 ms, starts at 6 | Section 6. Theirs: 3 to 20, loads at 6 |
| The drawn part | 0 to 10 ms, every length as likely as another, in whole samples | Theirs (D0) |
| **The bound** | the copy never nearer than 5 ms nor further than 30 ms, whatever the knob or the rate does | |
| The crossfade | 3 ms, linear, moved on every sample | The shortest that measured clean (below) |
| Finding an attack | within 2 ms of its start on a cleanly struck note (a target, checked by the test) | The review's plain detector: 0.5 ms on average, 0.8 at worst on the riff. As built: 0.07 ms on average and 0.31 at worst on the test's riff; 1.76 and 2.50 when its strings are struck softly and dully (section 14) |
| **The rule that ties those three** | the crossfade and the time to find the attack together are no longer than the nearest distance: 3 + 2 = 5 | Else the attack's copy comes out while the fade is still running and is heard half at the old distance and half at the new |
| The wait | 80 ms after a new distance before the next attack is taken | A strum's strings are one attack. Theirs takes one no more often than every 75 to 150 ms (section 13) |
| On and off | a 30 ms ramp of one mix value | As the Boost's switch |
| The copy's level | 1: as loud as the played take | Section 4. **The owner's choice by ear (D2b, 2026-12-12: "Ours, equal loudness.")**, over Neural DSP's 1.3 dB; see "weighed" |

**Why the fade is 3 ms and the knob stops at 5, not 3.** Measured by a review program (not kept; made-up playing through the test's made-up amp, a new distance between 8 and 18 ms at every attack): the sound above 6 and 10 kHz during a change, against the same sound just before it, on chords left ringing (the hardest case: a loud tail under the change; the table) and on a muted riff. The stretch compared is as long as the fade and never shorter than 2 ms, so the rows are not quite like for like.

| The change | Above 6 kHz | Above 10 kHz | Largest step |
|---|---|---|---|
| None at all (what the sound does by itself) | -0.6 dB on average, +2.8 at worst | -0.4, +2.1 | 1.00 times the played sound's |
| A jump | +10.7, +18.4 | +17.1, +26.7 | 1.31 (3.05 on the riff) |
| A fade of 0.5 ms | +1.1, +8.8 | +1.5, +9.0 | 1.00 |
| 1 ms | +0.1, +7.9 | +0.1, +8.0 | 1.00 |
| 2 ms | -1.3, +5.1 | -1.3, +5.2 | 1.00 |
| **3 ms** | **-2.3, -0.3** | **-2.4, -0.3** | 1.00 |
| 5 ms | -2.0, -0.5 | -2.1, -0.6 | 1.00 |

From 3 ms on a change adds nothing that the sound does not do by itself; below that the worst cases show. (On the riff every fade from 0.5 ms on is clean.) The transposer's splices are 4 ms. So the fade is 3 ms, and with 2 ms to find the attack the nearest the copy may stand is 5 ms. **Neural DSP's 3 ms cannot stay: to keep an attack whole there the fade would have to be 1 ms or less, which did not measure clean; theirs does not keep it whole below about 8 ms (section 13).** The review of 13 said 5 ms and a floor of 9; this measurement is why both are lower. Nobody has listened to any of it: D2b does.

**Weighed and not taken:**

- **A distance that drifts slowly** (this plan until 2026-12-12; built as D1 and reviewed, section 13). The owner listened to both and chose the other. It needed a reading between samples, which dulled the top a little and could pass the input's largest sample; a held distance needs none.
- **Both at once** (a new distance at each attack and a slow drift between). Possible; it brings the reading between samples back. Not unless the owner asks by ear.
- **The detector listening to the amp's finished sound.** Above.
- **A second pass through the amp sound** (the copy made before the amp and played through a second model and a second cab). It doubles each player's amp: 2.7 % of a piece more at Full, 16 % for six players, which is more than half the band's room of 30 (5d 3.3) for one switch. And it buys almost nothing: the amp sound answers the same to a note played a moment later. Refused.
- **A pitch-shifted copy** (the transposer again, a few cents off). The transposer splices; on chords the splices are heard, and a steady few cents between two copies is the sound of a chorus pedal.
- **One fixed distance and no detector.** Two copies a fixed time apart are heard as an echo or a tone, not a second player. It is what a missed attack leaves until the next one is found.
- **Neural DSP's right side, 1.3 dB louder than its left** (probably to make up for the ear leaning to the side that plays first). Not taken: the owner did not ask for it, and with equal levels neither side is ever louder than the plain amp. **But the files the owner chose from had it.** So D2b renders ours both ways, and if the ear wants it, it is one constant in the class and section 4's line on limiters changes. **Decided at D2b (2026-12-12), with ours rendered both ways beside theirs: "Ours, equal loudness." The right side stays as loud as the left.**
- **Spread from 3 ms.** Above.
- **A fade that is 5 ms where there is room and shorter where there is not.** 3 and 5 ms measured the same; one constant is simpler.

**Known weaknesses, accepted:** the two takes are the same performance, so it is a doubler and not a second guitarist (pick noise and mistakes are doubled too); the played take always comes first, so the picture leans a little to the left; **an attack that is not found leaves the old distance** (a few in a row are a fixed delay for that long); **a false one is 3 ms of two copies**; a strum that begins on a quiet string may be found late (13 ms in the review's try), and its first string is then heard at the old distance; on fast muted playing a long Spread may be heard as two hits, which is what the knob is for. **Found by the review of the class as built (section 14):** the detector is sure of notes struck out of quiet and of muted playing; of strums, and of notes struck over strings that still ring brightly, it found 3 to 10 of 16 and 11 to 22 of 24 on a second kind of made-up string, where the test's own strings give 16 of 16 (their notes begin with a burst of noise that no real string has); a note below about 36 Hz with one sharp edge in each turn of its wave (no guitar; the lowest string of a five-string bass could) is taken as an attack every few turns, ten new distances a second; playing struck softly and dully is not found once its largest sample is under about 0.005 (46 dB under full scale); and a turn of Spread can land its fade on an attack's copy. Each leaves the old distance or costs one 3 ms fade; none is a click.

### 3. Where it sits, and the amp's output

`... the gate closes -> tone -> cab -> THE DOUBLER -> Volume, Output level -> output meter`

- **After the cab:** it copies the finished sound. **Before Volume and Output level:** both sides then get the same level on the same sample, and a turn of either knob is not heard a moment later on the right.
- **The amp's bus:** mono in, **stereo out**, the one layout it accepts. `description()` says 2 outputs. Nothing else has to learn it: `Engine::rewire` already joins a plugin's two outputs to the two sides of the player's channel, as it does for the amp plugins the band uses today. A saved band, scene or kept set names the amp by format and number, never by its channels (`isSamePlugin`, `createIdentifierString`), so every stored thing loads as before.
- **In the code.** `Impl::piece (left, right, n)`. Earlier in the piece, after Transpose and before the board, the player's sound is copied into a member, `heard` (64 floats): what the doubler looks for attacks in. After `convolution.process`: the doubler takes `post` and `heard` and fills a scratch piece `second`. The last loop then does for each sample what it does today for the left (`post[i] * outputGain`, the same arithmetic, so **the left side is the same bytes with the Doubler off, on, and in the middle of a fade**) and the same gain times `second[i]` for the right. The last look for bad numbers looks at both sides and clears both; the output meter takes the louder side.
- **The second channel arrives holding anything** (the graph's buffer): the amp writes all of it in every block.
- **Off:** the right side is the left side, bit for bit, as `processBlock`'s copy makes it today. The ring is still written (a copy of each piece), so that switching on starts from real sound, as the transposer's is. The detector does not run.
- **P3 cuts the loop before Gain; this adds to the end of `piece`.** They do not meet, but it is one file and one agent: after P3, not beside it.
- **Later after-amp effects** (delay and reverb, phase 8) will need the two-sided output too. It is made once, here.

### 4. Stereo through the app

The path from a player's plugin to the outputs has been two-sided since pan was built (`docs/architecture.md` sections 2 and 3). What a doubled amp means at each place:

| Place | Today (the amp is one channel, copied to both sides) | With the Doubler on |
|---|---|---|
| The player's channel (`GainProcessor`) | Two sides, the same | Left: the played take. Right: the second take. No code changes for this |
| Main mix volume | One gain on both sides | The same |
| **Pan**, in the Main mix and in each player's mix | Places the guitar | **Not used while doubled** (5.3): the channel plays on both sides; the stored pan comes back when the Doubler is off |
| A player's mix on a pair of outputs | The guitar in the middle | Two guitars, left and right. Level, mute and More me as before |
| **A player's mix on one output** | Both sides added: the guitar | **The played take alone** (5.1): the same sound as with the Doubler off |
| The Main mix on a pair | The guitar where it is panned | Two guitars, left and right |
| **The Main mix on one output** | Both sides added | **The played take alone** (5.2) |
| Limiters | | No harder: the right side is the played take's own samples, later, so neither side is ever louder than the plain amp, and on one output the level is the plain amp's. (The owner chose equal levels at D2b, so this holds as written.) |
| The wet take | A two-channel file already (`Studio.cpp`: wet is 2 channels, dry 1), both the same | The same file format; left the played take, right the second. **No project or file format changes.** `Take::shift` is unchanged (the amp reports 0) |
| The dry take, MIDI | The bare input | Unchanged: there is no doubler in it. Whatever plays a dry take through the amp again one day carries the Doubler with the amp's other settings |
| A Studio track playing a doubled wet take | | A two-sided track like any other; its pan is a balance, as for every two-sided track (fully left is the played take alone). The Studio does not know a take was doubled |
| Export | | The mix and the stems carry both sides |
| Superior Drummer, the amp plugins, microphones, sources | | Nothing changes. They never pass through this amp, and their channels were two-sided already |
| Meters | | The channel's meters read the louder side, as they do for any two-sided channel |
| Phones | The amp's parameters in the list; `sends[].stereo` false for it | Two more parameters in the list (section 6); `sends[].doubled` (new, read only) so the page can show the pan as off |

**What is honest to say about recordings.** Inside Live Room's live mixes the two takes are never added together. A recorded doubled take is a two-sided file, and anything that later adds its two sides into one (a mix or the Main mix on one output playing the Studio's sound, a phone's speaker playing an export) gives both takes on top of each other: a comb, a little hollow, and differently at each note because the distance is (Neural DSP's two sides added and halved are 2.3 dB down, D0). That is true of every doubler, the band's other amp plugins' included, and the dry take is always beside it. Accepted; section 12, item 8.

**How loud.** Each side carries one guitar at the level the plain amp had, so meters and limiters see nothing new. To the ear two different sides add up a little less than two equal ones: a doubled guitar may seem wider and slightly quieter (up to about 3 dB through speakers). Nothing makes it up automatically, because that would make a side louder than the plain amp; Output level or the mix does. And the side that plays first is heard as a little nearer, so the picture leans left; Neural DSP's raises its right side 1.3 dB, probably for that. Both for the owner's ear at D2b. **The owner heard both at D2b (2026-12-12) and chose equal loudness.**

### 5. One output, and pan: the rules in the engine

`Engine::isDoubled (const Member&)`: the member's plugin is this amp and its Doubler switch is on. Message thread. The amp tells the engine when the switch changes (one callback given through the library, as `bandChanged` is; the switch is only ever set on the message thread: the page, a phone's `param`, a scene), and the engine pushes its gains again in the same turn when the band is whole, else with the `touch()` that ends the build, and never later than the next meter tick.

**5.1 A player's mix on one output.** `MasterProcessor` adds the two sides of the whole mix and halves them (`mixMono`), before that mix's limiter. For a doubled channel in such a mix `Engine::sendSides` gives **twice the level on the left and nothing on the right**: the half of the sum is then the played take at the level, the same sound as with the Doubler off. **Message thread only**: two gains, ramped by the code that ramps every send today. Alone in a mix the result is the same bits as with the Doubler off; among other channels, the same within rounding.

**5.2 The Main mix on one output.** There the two sides are added after the Main mix's limiter and after the taps that keep the Main mix in stereo, so the same trick would put the guitar 6 dB up on one side of the limiter and of anything recorded from it. Instead `GainProcessor` gains one value, **`mainPlayedSide`** (an atomic, 0 or 1, ramped over 30 ms like its gains): in the Main mix's path only (after the copy for the players' mixes, before the Main mix volume), `right += k * (left - right)`. At 1 both sides are the played take and everything after it sees a plain guitar in the middle. At 0 and settled the loop is not run: a band with no doubled amp has the same bytes as today (`--test-mix`). The take's tap and the copy for the players' mixes are before it and never see it. The engine sets it to 1 when the channel is doubled and the Main mix plays from one output.

**5.3 Pan is not used while doubled.** `mainSides` and `sendSides` take the centre for a doubled channel, as they do for a mix on one output, and the stored pans are kept and used again when the Doubler is off. Why: a pan here is a balance (`docs/architecture.md` section 3), and a doubled channel balanced to the right is the late take alone. A player who panned their own guitar right would hear themselves up to 30 ms late with nothing saying why. Message thread only. Recorded tracks keep following the stored Main mix pan as before (`TrackState::mainGainL/R`): they are not the live channel.

**5.4 Why none of this clicks.** Every value is a gain that is ramped. Switching on: the amp's right side starts as the played take and fades to the second over 30 ms, and for a mix on one output "both sides equally" and "the left twice" are the same sound for as long as the two sides are the same, so the two changes need not land on the same sample. Switching off is the same backwards; if the gains go back a moment before the fade has ended, a listener on one output hears at most 30 ms of a fading second take. This is the kind of pair `docs/realtime-rules.md` 3.1 allows, because every part is ramped and no routing changes.

**5.5 The other placing, weighed.** The played take in the middle of both sides and the second take added on one side and taken away on the other (`left = d + w * c`, `right = d - w * c`). Added into one, by anything, anywhere, for ever, it is the plain guitar; the played take is on both sides, so any pan is safe; rules 5.1 to 5.3 would not exist and the engine part (D4) would be nothing. Against it: it is one guitar made wide, not two guitars apart; each side alone carries both takes on top of each other; each side is louder than the plain amp unless everything is turned down to make up for it; and the left side is no longer the amp's own bytes. **The plan takes two guitars apart**, because that is what a doubler is to a player, and three small rules are a fair price. Both were rendered for the owner at D2 from the same playing, because the difference is one of sound. **The owner chose two guitars apart (2026-12-12).**

**The smallest honest version**, if D4 had to wait: the amp alone (D3), with a mix on one output hearing both takes added together and the page saying so. Not recommended: D4 is small, and without it a player on one output hears a different guitar from the one the others hear. **In mono a doubler is not worth having:** the right thing for one output is the plain guitar, which is what 5.1 and 5.2 give.

### 6. The parameters, the settings, the phones

| | `doubler` | `doublerSpread` |
|---|---|---|
| Shown as (the ux-designer settles the words) | **Doubler**, a switch | **Spread**, a knob |
| Range, start | off | **5 to 20 ms**, in hundredths; **starts at 6 ms** |
| Means | A second take of what is played, on the other side | **How far behind the second take plays.** At each struck note it is this far behind, plus up to 10 ms more by chance. Low: tight. High: looser and wider, and on fast playing it can be heard as two hits |
| Place | Group **Levels**, after `transpose`. `input` stays first and `cabOn` last | |
| Audio thread | Both read as atomics once for each piece and handed to `set` | |

- **Why 6 ms to start from.** It is what the players' other amp plugins load with, so the same number means the same thing in both; and the tight end is the kind one for fast muted playing (6 to 16 ms behind, where 20 to 30 can be two hits). The owner has not heard 6: the Neural DSP files were at 3, 11.5 and 20 ms. **D2b settles it by ear, before D3, because a start can never move once settings are written with it.** **At D2b (2026-12-12) the files were ours at 5, 6, 11.5 and 20 ms beside theirs; the owner chose ours at equal loudness, and the question of the start was not answered. So the start is the 6 ms planned, and from D3 on it cannot move.** If the owner wants another start, it has to be said before D3 writes its first settings.
- **Why 5 and not 3 at the bottom:** section 2. A scene or a phone that asks for less gets 5.
- **The id stays `doublerSpread`**; only its meaning and range changed, and nothing has been written with it yet.
- **On and off:** `right = d + mix * (c - d)`, the mix 0 or 1, ramped over 30 ms and advanced on every sample while the doubler runs. Only during those 30 ms does the right side carry both. Linear on purpose: the right side is never louder than the louder of the two. **Spread has no part in the mix** (it had, when it was a placing: section 13, deviation 7). The left side is never touched by either control.
- **Spread turned:** it is the distance the next draw starts from. So that a turn is heard without striking a note, **a changed Spread is taken as an attack**: a new distance is drawn by the same crossfade, as soon as no fade runs and the wait is over, so within about 80 ms. Never a jump.
- **Spread is the players' other amp plugins' word and now their meaning too** ("Doubler Spread", beside "Doubler Active"): a time.
- **No knob for the placing, for the copy's level, or for how much is left to chance.**
- **The player's, like Input level, Output level and Transpose.** `playersOwn` becomes `input`, `output`, `transpose`, `doubler`, `doublerSpread`. Why not the preset's: presets are the band's and every one saved so far has no Doubler in it, so if a preset held it, picking any preset would switch the Doubler off; and whether a guitar is doubled depends on the band (one guitarist or two) and the song, not on the amp's tone. A scene holds it, as it holds everything in the amp's settings: a doubled chorus is a scene.
- **Written only when not at the start** (`doubler` only when on, `doublerSpread` only when not 6), on the four conditions `docs/realtime-rules.md` 3.4 sets for `input`: one writer, `setState` gives a missing setting its start, **the starts can never move** (so Spread's start had to be settled before any settings are written with it: 6 ms, as planned; the owner was asked at D2b and did not name another), and this is not a general rule. Settings from before the feature are the same bytes when written again; an old scene recalled switches the Doubler off.
- **During a take** both change like any knob: the switch a 30 ms ramp, Spread a 3 ms crossfade, nothing loaded.
- **Phones.** `/params` lists both in Levels (a switch and a knob whose value reads in ms) with no change to `Remote.cpp` or the page, and `param` sets them. By convention the player's own. **As for Transpose: no `./deploy.sh` from a tree that has D3 until the Mac's page has the control (D7)**, and not before D4 either.
- **For the phones' pan:** `sends[].doubled` (new, read only, from `Engine::isDoubled`), and `sends[].stereo` made exact for this amp (true only while doubled; today's rule would say true for it always). `sendPan` still stores a pan for a doubled channel; it is used again when the Doubler is off. `docs/protocol.md` section 7.
- **For the phone's Doubler row:** `mix.hearsTwoSides` (new, read only, one for each player, from `Engine::hearsTwoSides`), so the phone can say "Not heard in your headphones: one output" under the row while the Doubler is on and that player's mix plays from one output (`Design/07` A3b, from the beginner-advocate's review).

### 7. Real-time rules for the build

`docs/realtime-rules.md` section 2 in full, and what 3.4 says of the amp. For the doubler itself, a class of its own, **`amp::Doubler` in `Source/AmpDoubler.h`**, with no JUCE in it, tested alone as the transposer is. It replaces the class of `65ecc69` (step D1b):

```
void prepare (double rate) noexcept;                        // clears; nothing is allocated: everything is in the object
void set (bool on, float spreadMs) noexcept;                // audio thread, at the start of a piece
void process (const float* played, const float* heard, float* second, int n) noexcept;   // n <= 64. Fills `second`; writes neither of the others
bool active() const noexcept;                               // false once the mix has reached 0
void clear() noexcept;                                      // with the amp's other memories
// for tests, the audio thread's own: the distance now, its least and most; attacks taken; fades begun
```

- **No memory is asked for anywhere, `prepare` included.** The ring and a handful of numbers, fixed-size members, inside `Impl`.
- **All of it is the audio thread's own.** Shared with other threads: the two parameters, each read as an atomic once a piece. No lock, no logging, no thread.
- **The same work for every sample:** one write, the detector's step, one read (two while a fade runs), the mix. No search, so no lumps: the worst piece is the average piece. **Target:** under 1 microsecond for a piece of 64 on average and at worst (a review program of the method: 0.24 and 0.33), and at off no more than the copy into the ring (0.015). Not counted in the band's room (5d 3.3): it is beside it like the tone controls.
- **`played` is `const`, and so is `heard`.** The class cannot touch the left side; the amp's left is `post[i] * outputGain` as today. The print of the fixed run (5c 9.2) must hold on the left with the Doubler on.
- **The distance is a whole number of samples and the read is one sample out of the ring.** Outside a fade and with the mix at 1, `second[i]` is `played[i - D]`, the same bits. So the copy is never larger than the played take's largest sample, exactly as loud, and exactly in tune.
- **Two taps, and the rules that guard them.** Never more than two: the one playing and the one being faded to. A fade, once begun, always ends, 3 ms later, moved on every sample. A new distance is taken only when no fade runs. Both distances are inside the bounds (5 to 30 ms, and inside the ring at any rate). **And the tie: the fade and the time to find an attack together are no longer than the nearest distance.**
- **The detector does the same work on every sample:** a quick follower and a slow follower of the level of `heard`, one comparison, one counter for the wait (80 ms). No search and no memory but those. It runs only while the doubler is active; switched on, its followers start from nothing, so the first sound is an attack. Its constants are plugin-host's to set against the test (9.1); what is fixed is the work, the wait, and that a cleanly struck note is found within 2 ms. **As built (section 14): what the two followers follow is the size of the step from one sample of `heard` to the next, not its level** (one subtraction more; the level could not meet 9.1 on the made-up playing), and an attack is the one sample at which the quick follower first passes 1.7 times the slow one: an attack that begins inside the wait is passed by, not taken when the wait ends. **The detector's constants, and what it follows, are in no settings, preset or scene: they may be changed after the first real guitar (D8) without anything stored moving.** Spread's start may not.
- **`heard` is the player's sound after Transpose and before the pedal board**, the same piece as `played`: the amp has it in its hands earlier in the same `piece` and keeps a copy (64 floats, a member). A few samples early or late do not matter; a millisecond does. If anything between that point and the cab ever delays the sound, `heard` is delayed by as much.
- **The draw** is a small generator of whole numbers in the object, started from a fixed number in `prepare` and `clear` and stepped only when a distance is drawn. The first distance is Spread plus 5 ms. So the prints are the same on every run.
- **A changed Spread is taken as an attack**, by the same rules (no fade running, the wait over). The knob never moves a tap by any other way.
- **The mix (on and off) is advanced on every sample while the doubler is active, and it is active until the mix has reached 0** (the rule the Input knob's review wrote down). Inactive: `second` is `played`, copied; nothing is multiplied and `heard` is not read.
- **Block sizes:** the detector, the wait, the fade and the mix are counted in samples inside the object, never in pieces: the same bits in pieces of 1, 32, 64 and 1 to 64, and for any device block.
- **Numbers.** A sample is taken into the ring only if `std::fabs (x) < tooLarge` (1.0e30f), else silence, and `heard` is read the same way: false for an infinity and a not-a-number, and no sum in the class can leave a float (section 13, "For plugin-host", item 1). **And the amp's last look clears the ring with the filters** (item 2): a piece the amp refuses is not heard a moment later on the right. Nothing feeds back; the followers fall towards nothing, and the amp's block has denormals flushed.
- **`reset` and `prepare`:** `prepare` clears, starts the draw again and snaps the mix to the switch; `clear` empties the ring and the detector on the audio thread (32 kB, bounded) and keeps the switch. The amp calls `set` before both (item 3).
- **Latency: 0 reported, and nothing hidden.** The played take is not delayed by a sample. This is not the exception Transpose needed (rules, section 5): the right side's time is the effect itself, as a delay pedal's repeats are. `setLatencySamples` stays 0; the graph's latency does not move.
- **Other rates:** times are worked out from the rate, each to a whole sample; memory is safe at any rate; beyond 192 kHz the furthest distance is held at what the ring allows.
- **In the engine (D4):** 5.1 and 5.3 add nothing to the audio thread. 5.2 adds one atomic, one ramp and, only while it is not 0, one multiply-add for each sample of one channel in `GainProcessor`; it stands after the send copy and before the Main mix gains, and `docs/architecture.md` section 2's order gains that one step. It is cleared nowhere special: it is a gain, not a tap.
- **Reviewed by the architect:** the class before it goes into the amp (D1c), and D3 and D4 against section 8 of the rules before they are merged (D5).

### 8. What the page must be able to ask

All on the message thread. The screens and the words are the ux-designer's.

| The page wants to | The engine gives |
|---|---|
| Draw and set the switch and the knob | The two parameters, as the Gate's (`setValueNotifyingHost` inside a gesture) |
| Say when the player cannot hear it | `Engine::hearsTwoSides (player)`: the player's own mix plays from a pair of outputs (with no mix of their own: the Main mix does). Through the page's host, as `whose` is. Words to start from: "Yash's mix plays from one output, so Yash hears one guitar. Players on two outputs hear two." |
| Show the output meter | `readOutputPeak` stays one figure, the louder side. Two bars, if the designer wants them, need two peaks: say so before D3 |
| Show pan as off in the Mixes tab | `Engine::isDoubled (member)`. Words to start from, beside "One output: pan is off.": "Doubled: it plays on both sides." |

**The page may not** draw the control before D3 and D4 are in, nor offer a control the engine does not have (a placing, a level for the copy, a mix of the two). **Spread reads as a time** (to start from: "6 ms"), and its help says how far behind the second guitar plays, not how far apart the two are.

### 9. The tests

All in `Tests/`. None makes a sound.

**9.1 `Tests/amp_doubler.py` with `Tests/amp_doubler.cpp`** (a program of its own, including only `Source/AmpDoubler.h`; no test copy, no device; written again for the new class, its made-up playing kept), in pieces of 64, of 32 and of every length from 1 to 64. Where it matters, `played` is the made-up playing through the made-up amp and `heard` is the same playing bare:

- **Off is untouched:** `second` is `played` bit for bit from the first piece, and again 30 ms after switching off; `active()` false; `heard` may hold anything.
- **The copy is the played take:** between changes `second[i]` is `played[i - D]`, the same bits, on every kind of sound (white noise and a full-scale square among them). So: no sample of the right larger than the input's largest; the level 0.000 dB; the pitch of a sine 0.00 cents.
- **The distance:** at Spread 5, 6, 11.5 and 20, over ten minutes of the made-up playing: always a whole number of samples, between 5 and 30 ms, each draw between Spread and Spread plus 10 ms, and the draws spread over all of that (each fifth of the range gets its share within a few percent over a thousand draws). Asked for a Spread of 0, 3, 60 and not-a-number: inside the bounds.
- **The attacks:** every hit of the muted riff (49 of 49), whatever the drive of `played`; the strummed chords (at least 15 of 16); the six plucks; each found within 2 ms on the riff and the plucks (the strums' times are printed). Nothing found that is not there: a steady tone for 20 s, a chord held for 8 s, steady noise for 10 s (one allowed). Never two within the wait. And the same with `heard` 32 samples early and 32 late. **Asked for by the review (section 14, step D1d), told and not checked so that the constants stay free to move:** the same on a second kind of made-up string that does not begin with a burst of noise (strums, single notes over ringing ones, held chords, a riff), hiss under quiet playing, narrow bands of noise, the level at which soft playing is lost; **and checked:** a sawtooth from 41.2 Hz up takes no more than one after its first.
- **No attack is split:** for every attack found, the fade has ended before that attack's copy comes out at the nearer of the two distances. At Spread 5.
- **No click:** the largest step from one sample to the next never more than 1.1 times the played sound's, through every change of distance, with on and off thrown at 200 places chosen by a fixed seed inside pieces, and with Spread thrown end to end; and during a change the sound above 6 kHz is no more than 3 dB over what the same sound does by itself (section 2's table). **Corrected by the review (section 14): 1.1 holds on playing (1.000 as built) and cannot hold on a bare low tone.** What holds on any sound, by arithmetic: no step larger than the played sound's largest step, plus its largest sample times two over the fade's length in samples (2/144 at 48 kHz), plus that sample times 2/1440 while the switch's ramp runs. The test bounds a bare tone by what a 3 ms fade between two taps of that tone can make (1.69 times at 110 Hz; 1.58 as built). And the comparison above 6 and 10 kHz is made only where the top is less than 60 dB under the sound's own loudest top; what is left out is at least 61.7 dB under the sound's loudest 3 ms.
- **Spread turned with nothing struck:** a new distance within the wait and one fade.
- **Numbers:** silence, a steady offset, a full-scale square, noise, a signal at 1e-39, now and then an infinity and a not-a-number, and a piece at 1e20, 1e30, 3e37 and 3e38 of both signs, in `played` and in `heard`: every sample out a number, none a denormal.
- **No heap call** on the processing thread from the first piece (`malloc_logger`, as `amp_heap.cpp` counts). 0 is the rule.
- **The same bits** however the blocks are cut; the same on a second run; `clear` in the middle is a fresh start. **Rates:** 44.1, 48, 96 and 192 kHz: the times in milliseconds, whole samples at each, memory at 192.
- **Cost:** average and worst for a piece of 64, on and off, against section 7.
- **For the owner's ears (D2b), not played by the test:** `.wav` files in the test's work folder (never the repo) from the made-up playing: ours at Spread 5, 6, 11.5 and 20 beside Neural DSP's at 3, 6, 11.5 and 20 (`Tests/ndsp_doubler.py` renders the 6); ours with the right side as loud as the left and 1.3 dB louder; and each added into one channel, as a mix on one output without the rules would give it. **Made-up playing only: the owner was asked whether a take of the band's could be read for this and said no (2026-12-12, "No, made-up only"). No recording is read by this test, by D2b or by any check of the detector, and it is not asked again.** The detector meets a real guitar for the first time in the room, at P7 or D8.

**9.2 `--test-amp` (`Source/AmpTest.cpp`) and `Tests/amp_engine.py`:**

- **Before `Amp.cpp` is touched,** the prints of the fixed run as they then stand (at Transpose 0 and -5, with the board). After: the left side gives the same prints with the Doubler off **and on**; off, the right side is the left bit for bit, while Volume and Output level are swept too.
- The bus is mono in, stereo out; the description says 2; a block handed over with one channel still plays.
- The parameters: there, in Levels after `transpose`, a switch and a knob of 5 to 20 ms, their starts (off, 6 ms), the knob's text in ms; asked for 3 it gives 5; `input` first, `cabOn` last.
- Settings: neither written at the start; written on and at 12 ms and read back; settings without them switch it off and put the knob at 6 with it at 15 before; the same bytes there and back.
- Presets, the tests of `6db8ec9` for the two new settings: a saved preset holds neither; loading leaves the player's; neither marks "edited"; put back leaves them; a scene puts them back.
- On, through the whole amp: heap calls 0, `latency` 0, bad blocks 0, in blocks of 32 and 64 and pieces of 1 to 64. Switched under a tone: no step on either side. A model gone wrong: one bad block for each piece and a clean right side straight after; a piece the last look refuses (if it can be made to fire offline: section 13, item 2): nothing of it on the right afterwards. A change of rate and back; `reset`.
- The attacks through the whole amp: the made-up riff in, a new distance at each hit with a clean amp sound and with a driven one, with pedals on the board, and with Transpose at -5 (`heard` is taken after Transpose and before the board); between changes the right side is the left, the same bits, that many samples later.
- Cost through the whole amp, on against off.

**9.3 `Tests/amp_band.py`** (one muted test copy): `/params` lists the two; `param` sets them, `/values` and the settings say so; two scenes each put it back; `preset` leaves it and `presetEdited` stays false; `graphLatency` unchanged; a band take with it off (the wet file's two sides the same), and on (they differ, and the right is the left 5 to 30 ms later by their correlation); the dry take as before; six amps doubled and switched: no late block more than without.

**9.4 The engine's rules, a new `Tests/mix_doubler.py`** (audio-engine with qa-tester; one muted test copy, a steady tone in place of the input, the ear in one player's mix that `capture` already has):

- A mix on a pair: left the played take, right the second.
- A mix on one output: the same samples as with the Doubler off (alone: bit for bit; with the band: within 1e-6); the level steady within 0.01 dB while the Doubler is switched on, and no step on or off.
- The Main mix on one output: the same; and what the Main mix's own tap keeps has the guitar equal on both sides.
- A stored pan of -0.6: both sides equal while doubled, the pan back when off; `/state` says `doubled`.
- `--test-mix` still holds bit for bit (no doubled amp: nothing changed). A two-sided plugin of another maker in a mix on one output: both sides added, as before.

**9.5** `Tests/phone_pan.py` gains `doubled` and `mix.hearsTwoSides` (a mix on a pair, on one output, and no mix with the Main mix on each) (companion-sync). `Tests/amp_page.py` gains the control (ux-designer, qa-tester). `Tests/umc_six_amps.py` (P7) runs with every Doubler on.

**Not covered by any of this:** how it sounds. Only the listening files, on headphones, and then a guitar in a test copy can say, and both need the owner.

### 10. Who builds what, in order

| Step | What | Who | When |
|---|---|---|---|
| DD | The design: the control in the strip's right group, its words and help, what it says when the player's own mix plays from one output, pan shown as off for a doubled channel (Mixes tab and phone), the glossary. `Design/07` A3 loses "no doubler"; A14.7 is answered. Then the beginner-advocate's review. **Done once; to be changed for Spread's new meaning (a time, 5 to 20 ms, starts at 6) and reviewed again** | ux-designer, beginner-advocate | Now |
| D0 | **Done (`02c2694`; section 13).** What the band's own amp plugins' doubler gives, measured offline (`Tests/ndsp_doubler.py`) | plugin-host | |
| D1 | **Done (`65ecc69`), reviewed (section 13), and replaced by D1b.** The first class, a drifting distance | plugin-host | |
| D2 | **Done, 2026-12-12. The owner listened and chose: Neural DSP's way, two guitars apart.** | **the owner** | |
| D1b | **Done (`bdb50a3`).** The class again, as sections 2, 6 and 7: whole-sample distances, the detector listening to `heard`, a new distance at each attack and held, the 3 ms crossfade under its rules, the draw with a fixed start, `process (played, heard, second, n)`, the bound on what is taken in (D1a, item 1). `Tests/amp_doubler.*` written again as 9.1. The listening files | plugin-host | Done |
| D1c | **Done 2026-12-12: section 14. Safe; nothing required in the class; ready for D3.** The real-time review of the new class against section 7 and `docs/realtime-rules.md` section 8 | architect | Done |
| D1d | **Done 2026-12-13 (`a8a2ba2`), read: section 16. Safe; accepted as built; nothing required.** The detector on harder made-up playing: the test's new lines, on a second kind of made-up string, through a made-up pickup and with hiss; the difference taken twice, between samples two apart, kept. Worse than the first detector in one told line (quiet playing through the pickup with hiss a fortieth of it): accepted, and what to try in the room if it matters is one number | plugin-host, architect | |
| D2b | **Done, 2026-12-12. The owner listened to ours beside Neural DSP's, made-up playing only, and said: "Ours, equal loudness."** The class as built; the right side as loud as the left, not 1.3 dB louder. Spread's start was asked and not answered: it stays the 6 ms planned. Whether 5 ms is tight enough at the bottom was not answered either: the knob stays 5 to 20 ms | plugin-host rendered, **the owner** | Done |
| D3 | **Done (`457e041`), reviewed: section 15.** The amp: the stereo bus, the doubler in `Impl::piece` with `heard` kept from before the board, the two parameters, the settings and `playersOwn`, the callback for the engine; the rest of D1a (the ring cleared at the last look's refusal, `set` before `prepare` and `clear`, the figures for tests kept to the audio thread); **and section 14's list for the amp: `heard` copied in every piece, `process` called in every piece, the counts of attacks and turns and the distance given to a test copy's `/amps` through atomics, Transpose in the attack test**; `--test-amp`, `amp_engine.py`, `amp_band.py` | plugin-host | Done. Spread's start, 6 ms, is now fixed for good |
| D4 | **Done (`93d28ab`), reviewed: section 15.** The engine: `Engine::isDoubled`, `hearsTwoSides`; `sendSides` and `mainSides` (5.1, 5.3); `GainProcessor`'s `mainPlayedSide` (5.2); `Tests/mix_doubler.py`. `/state` already carries `sends[].doubled`, `stereo` exact and `mix.hearsTwoSides` (read only) | audio-engine | Done |
| D5 | **Done 2026-12-13: section 15. Safe; nothing required for the audio thread; three things asked for; a file's cost on a slowed Mac decided (5d section 15b).** The real-time review of D3 and D4 against `docs/realtime-rules.md` section 8; the docs brought up to date | architect | Done |
| D6 | **Done (`56e3588`), read: section 17. Safe. The line goes by the player's own mix alone; the Main mix for a player with none is asked for, D9.** The phone's pan shown as off and the line under the Doubler row when the player cannot hear it (the three fields are in `/state` since D4); `docs/protocol.md`; **`Tests/phone_pan.py` with a band of its own and its limiter checks asking until it is so (section 15, asked for, 3); `Engine::isDoubled` asking `amp::Processor::doubled()` (asked for, 1)** | companion-sync, mobile-app, audio-engine | Done |
| D7 | **Done (`f28f9f7`), read: section 17. Safe: the interface only. Changes on top of it stood uncommitted in the tree when it was read (section 17, point 4): to be committed, with `Tests/amp_page.py` run once, before D8.** The page's control and the Mixes tab's line; `Tests/amp_page.py`; the beginner-advocate's last pass | ux-designer (plugin-host wires), qa-tester, beginner-advocate | Done |
| D8 | With P7: six amps doubled at 64 samples on the band's interface; **and the first time the detector meets a real guitar: a player plays single notes, strums and a muted riff with the Doubler on, and the ear and the count of attacks taken say whether it finds them.** What to play, what the count should say and which way to move the detector if it does not: section 14, "For the room", and section 16's addition (a noisy pedal in front, and three apart). **Put off to the band's next time at the interface (section 18, 2026-12-13): the deploy may come first. Played at 128 samples, the band's buffer; a held chord and a bend are exactly 1 for each hold, each hold read by itself; heard through a plain one-tap amp sound with Cab off; nothing of the detector is moved in the room. Prepared: `Tests/umc_guitar_doubler.py`, `docs/room-check-d8-p7.md` (`f38d96b`)** | qa-tester, architect, the owner | At the band's next time at the interface |
| D9 | **Done (`4952c52`), built before the deploy and not after; read: section 18. The message thread only.** Asked for in section 17, point 2. One answer from the engine for what a player hears: `Engine::hears` (two sides, one output, none; their own mix or the Main mix), used by the amp's page in place of `MainComponent`'s own sum; `mix.hears` in `/state`; the phone's line shown on `"one"`, with words of its own for a player who hears the Main mix; `Tests/phone_pan.py` gains the row; `docs/protocol.md` | audio-engine, companion-sync, ux-designer, beginner-advocate | Done |

D1b touches no file that is built into the app; D3 is the first change to `Amp.cpp` and D4 the first to `Engine.cpp`. With the Doubler off D3 and D4 change no byte anywhere, but from D3 on a phone lists the switch: **no deploy between D3 and D7.** **(Lifted 2026-12-13: D7 is in and read, section 17.)** (The second block, none before P4b of 5d, was lifted on 2026-12-13: P4b is in and read, 5d section 15c.)

### 11. Not built now

- A distance that drifts, alone or between attacks (section 13); more than one extra take; a choice of which side the played take is on.
- Spread below 5 ms (section 2); a knob for how much of the distance is left to chance (it is 10 ms, as theirs).
- The right side raised by 1.3 dB: the owner heard both and chose equal loudness (D2b, 2026-12-12).
- A doubled channel that can be panned (it needs each side sent to both sides of a mix: four gains a channel in the mix loop, not two).
- Keeping the lowest notes in the middle for a doubled bass. The Doubler works on any instrument this amp plays; on a bass it is rarely wanted and nothing stops it.
- The Studio knowing that a take was doubled (to fold it to one safely on playback).
- Making up the loudness (section 4).
- The Doubler for other makers' plugins: theirs is their own, and a mix on one output goes on adding their two sides.

### 12. For the owner

1. **Decided, 2026-12-12, by ear: Neural DSP's way, two guitars apart.** The played guitar on the left, untouched; an exact copy on the right, a little behind, a different little at each struck note.
2. **A switch and one knob, Spread: how far behind the copy plays, 5 to 20 ms.** Proposed start: 6 ms, where the other amp plugins start. **To hear before it is wired in (D2b):** ours at 5, 6, 11.5 and 20 beside theirs. **Asked at D2b, 2026-12-12. The start was not answered, so it is 6 ms as proposed; once the amp has it (D3) it cannot be changed without moving every saved setting, so say before then if it should be another.**
3. **Ours stops at 5 ms where theirs goes to 3.** Below 5 a struck note would come out split between two distances, as theirs does at its tight end. Recommended: accept; D2b shows whether 5 is tight enough. **Asked at D2b; not answered, so it stays 5.**
4. **Equal levels, or the right side 1.3 dB louder as in the Neural DSP files you chose from?** Planned: equal, so that neither side is ever louder than the plain amp. D2b has both. No recommendation before the ear. **Decided by ear at D2b, 2026-12-12: "Ours, equal loudness."**
5. **It listens for struck notes in what you play.** The made-up playing says it finds them; a real guitar has not been tried. **Decided, 2026-12-12: no take of the band's is read for it ("No, made-up only").** The listening files and every check are made-up playing, and the detector meets a real guitar for the first time when it is tried in the room (P7 or D8). **What the review of the class found (section 14):** it is sure of notes struck out of quiet and of muted riffs. Whether it finds every strum over strings that are still ringing is not known: on a second, harder kind of made-up string it found between a fifth and two thirds of them. A struck note it does not find keeps the gap of the note before, which is what the Neural DSP files you chose from do through a whole riff; it is never a click. How it listens can be changed after the first real guitar without touching anything saved.
6. **It stays with the player**, like Input level, Output level and Transpose: picking a preset does not switch it, a scene does. Recommended: yes.
7. **A player whose mix plays from one output hears the plain guitar**, and the page says so; so does the Main mix on one output. Recommended: yes. (Today all three of the band's mixes and the Main mix are on pairs, so everyone hears two.)
8. **A recorded doubled take is two-sided for good.** Played back later through one speaker it is both takes on top of each other: a little hollow, and differently at each note. Every doubler does this, and the dry take is always kept beside it. Recommended: accept.
9. **A doubled guitar cannot be panned**: it is on both sides; its pan comes back when the Doubler is off. Recommended: accept.
10. **No deploy between the engine part and the page's control**, as for Transpose.
11. **The phone's name for the group these controls are in** (proposed in the design review, `Design/07` A3b): "Before and after the amp" in place of "Levels", which no longer says what Transpose and the Doubler are. Only the shown name; the id `levels` stays, so settings, scenes and presets are untouched. Recommended: yes. The tests that find the group by its shown name (`Tests/amp_band.py`) follow.

### 13. The first class as built (D0, D1), and its real-time review (architect, 2026-12-12)

**Since this was written the owner has listened and chosen Neural DSP's way (2026-12-12). Sections 1 to 12 are now the plan for it, and the class reviewed here is being replaced (D1b). What still holds from this section:** "For plugin-host" item 1 for the new class and items 2 to 4 for D3; what was found in Neural DSP's figures and files; the detector's measurements. **What does not:** the judgments of deviations 1, 2, 3 and 7 are of the first class only (the new one reads nothing between samples, does not drift, and Spread is no longer a mix); two figures below were changed by a later measurement (section 2): the crossfade is 3 ms, not 5, and the nearest distance 5 ms, not 9; and where the text below speaks of reading a dry and wet take of the band's with the owner's leave, the owner has since said no: made-up playing only. The text below is left as it was written.

**Verdict.** `amp::Doubler` as built (`Source/AmpDoubler.h`, `65ecc69`) is **safe to call on the audio thread**: nothing is asked for, locked, logged or shared, the work is the same for every sample, and the tap cannot leave the ring. It may go into the amp (D3) once the owner has chosen at D2. **Two things are not right yet**, neither a danger while the class is in no program a player runs: very large numbers that are still numbers come back out as not-a-numbers 18 ms later (one line in the class), and a piece the amp's last look answers with silence is still in the ring and plays on the right 18 ms later (one line in the amp, at D3; this plan's section 7 said "either, or" and it has to be both). Both are written out for plugin-host below. Nothing in `Source/` or `Tests/` was changed by the review.

**What was read and run.** Read whole: `Source/AmpDoubler.h`, `Tests/amp_doubler.cpp` and `.py`, the parts of `Tests/ndsp_doubler.cpp` and `.py` that say how each figure was taken, and the end of `Impl::piece` in `Source/Amp.cpp`, where the class will stand. Run: `python3 Tests/amp_doubler.py --no-listen`, ALL PASS, 137 (the other two checks are the listening files, which were not written again: the owner is listening to them); the same program built with the address and undefined-behaviour sanitizers, `measure` to its end, no report. Read, not measured again: D0's saved figures (`build-art/ndsp-doubler/results.json`). Measured by review programs, written for the review and not kept: large numbers through the class as built and with the bound below; a bad piece through the class with the amp's last look copied beside it; how far behind the right side is, every 50 ms, in the Neural DSP listening files (`build-art/doubler-listen/5_neural_dsp__*`, made-up playing, only read); and a held-distance doubler with an attack detector (below). No test copy of Live Room was started, nothing was played, and nobody has listened to anything for this section.

**The usual list** (`docs/realtime-rules.md` section 8), for the class alone:

| | |
|---|---|
| Memory | A ring of 8192 floats and a handful of numbers, 32,936 bytes, all members. No heap call in 107 runs, 143 minutes of sound, `prepare` included |
| Locks, logging, threads, atomics | None. Everything is the audio thread's own. `prepare` may be called from another thread only while `process` is not running, which is how the amp is prepared today |
| Bounded work | One write, two turns of the drift, one cubic read, one mix for each sample; off, one copy into the ring and one across. A piece of 64: 0.226 microseconds on average and 0.334 at worst, on; 0.007 off (measured here; the target was under 1 and, off, 0.015) |
| The ring | The cubic reads four samples, the nearest `whole` and the furthest `whole + 3` slots behind the one about to be written. `whole` is never less than 72 (9 ms at the lowest rate the class takes, 8 kHz) nor more than 8184 of 8192, so it reads neither that slot nor one already written over. The counters are unsigned and wrap with the ring's size. Asked to stand 0, 5, 60 and a thousand million ms behind, the tap stays between 9 and 30 ms; held at a bound 0 times in every run |
| The drift | Two turns kept by multiplication and put back on the circle every 65,536 samples; counted in samples, so the same bits in pieces of 64, 32, 1 to 64 and 1 (one print, `a5b78c0c6f70cc8f`). Its speed is at most 0.449 % of real time, and the class will not compile with constants that could pass 2 % |
| Ramps | On, off and Spread are one value moved on every sample while the doubler runs; it runs until the value is 0. Largest step at 200 changes: 1.012 times the steady sound's |
| The played take | `const`, never written |
| Denormals | Nothing feeds back; the amp's block has them flushed, and the test runs the same way |
| Numbers that are not numbers | Written into the ring as silence. **Large numbers: not right yet, below** |
| Latency | None added to the played take; nothing to report |

**Not right yet: large numbers, and the piece the amp refuses.**

- **The cubic overflows.** A sample of 3e37 or more is a number, so it goes into the ring; the cubic multiplies samples by up to 5 and adds four of them, and the result is not a number. Measured: one piece of 64 at ±3e37 (and at 1e38, 3e38) gave 61 to 66 samples that are not numbers in two pieces, 18.5 ms later; at 2e37 and below, none. So the header's sentence "while the Doubler is on `second` is always a number" is not true as built. In the amp it would be one or two more bad blocks 18 ms after the first, each clearing the tone controls and the cab again. With the bound below: none at any size, every line of `measure` the same as before (the print too), the cost the same (0.236 and 0.375). Tried in a copy outside the repository.
- **A refused piece is still in the ring.** The amp sound's own bad numbers never reach the Doubler: the first look, after the amp sound, clears `post`. The last look does: when a tone control or the cab goes wrong, the samples before the first not-a-number are wrong too, they are numbers, and the Doubler has already written them into the ring when the last look clears the piece. Measured with the last look copied beside the class: a piece of ±1000 ending in an infinity was answered with silence on both sides, and 18.5 ms later the right side played 849.7 for 1.3 ms. Section 7 offered "a bad sample written as silence, **or** the ring cleared at the last look". It has to be **both**: the first keeps the class's own arithmetic sound, the second keeps the amp's promise that a refused piece is not heard.

**For plugin-host (D1a; the first with or before D3, the rest in D3).**

1. **`Source/AmpDoubler.h`, the two places a sample is taken into the ring** (off: the copy loop; on: `d`): `std::fabs (x) < tooLarge ? x : 0.0f` in place of `std::isfinite (x) ? x : 0.0f`, with `static constexpr float tooLarge = 1.0e30f;` (the comparison is false for an infinity and a not-a-number too; twelve times 1e30 is far inside a float). The header's paragraph on numbers says what the bound is for. `Tests/amp_doubler.cpp` `numbers()` gains noise with one piece at 1e20, 1e30, 3e37 and 3e38 of both signs: every sample out a number. The print of `sameBitsHoweverCut` does not change.
2. **In `Impl::piece` (D3): the last look's refusal also calls `doubler.clear()`**, beside `clearFilters()` and `convolution.reset()`, and the look is at both sides (section 3). `--test-amp` gains the case if the last look can be made to fire offline without test-only code in the amp (a cab that overflows is one way; plugin-host's to find): with the Doubler on, nothing on the right in the 40 ms after a refused piece is larger than the sound's own. If it cannot be made to fire, the test's notes say so.
3. **`set` before `prepare`, and before `clear`** (D3): both snap to the switch and Spread last given to `set`, so `Impl::prepare` reads the two parameters and calls `doubler.set` first, and `reset` does the same before `doubler.clear()`. A doubler prepared without it fades in from whatever it was last told.
4. **The figures for tests** (`tapNow`, `leastTap`, `mostTap`, `heldAtABound`, `mixNow`) are the audio thread's own. `--test-amp` may read them offline, between blocks it runs itself. Nothing reads them from another thread while a device runs; if a test copy is ever to show them, they go through an atomic first.

**The seven deviations.**

| | As built | Judged |
|---|---|---|
| 1 | No sample of the right beyond 1.05 times the input's largest: not met on bright sound (1.11 on bare plucked strings, 1.15 on a full-scale square, 1.20 on white noise; 1.00 through a cab) | **Accepted; the plan's figure was wrong.** The four weights of the cubic are -1/16, 9/16, 9/16, -1/16 half-way between samples: they add up to 1 and their sizes to 1.25, so 1.25 is the bound and it cannot be passed. On sound that reaches the top of the band a value between two samples is larger than both of them in the true sound as well. It matters only with the cab off; the mixes' limiters see it as they see any peak. Section 4's line on limiters is corrected. The test's bounds (1.05 through a cab, 1.25 otherwise) are the right ones |
| 2 | As loud as the played take within 0.1 dB: not met on white noise (-0.91 dB) | **Accepted.** The cubic's loss half-way between samples is 0.04 dB at 5 kHz, 0.23 at 8 kHz, 2.5 at 15 kHz, and none on a sample; over the drift about half of that (0.12 dB at 8 kHz, 1.1 at 15 kHz). A guitar cab leaves little up there: through the test's made-up one (two high cuts at 4.5 kHz) the second take is 0.07 dB down on noise and 0.00 on chords. A real cab was not tried. The test's bounds for each pitch stand (0.02 dB at 4 kHz, 0.06 at 6, 0.15 at 8, 0.35 at 10, 1.3 at 15) |
| 3 | Pitch +0.07 cents on average over a minute, 0.000 over 100 s | **Accepted; the plan's sentence was loose.** The drift comes round every 100 s. Over any other stretch the tap ends up to 5 ms from where it began: 5 ms in a minute is 0.14 cents. The test's bounds (0.15 over a minute, 0.005 over 100 s) are right |
| 4 | Off, a not-a-number in the played sound is copied into the second take | **Accepted, and wanted:** off, the right side is the left bit for bit, whatever the left is, and the amp's last look is after it and covers both sides. (The ring does not get it.) |
| 5 | `prepare` and `clear` snap to the switch and Spread last given to `set` | **Accepted.** `prepare` is the plan's. `clear` snapping too is right: the ring has just been emptied, so the right side is silent for the tap's distance whatever the mix does, and everything else with a memory steps at a reset as well. It makes item 3 above necessary |
| 6 | Beyond 192 kHz the times are held at what the ring allows | **The plan's own** (section 7). At 384 kHz, 12 and 18 ms are still exact and 25 ms is held; the band's interface stops at 96 kHz |
| 7 | At Spread 7 and 4 the right side is 2.5 to 3 dB quieter | **The plan's own figure, and the smaller half of what happens there.** Between the ends the right side is the played take and its copy in one ear: a comb. The dips are every 49 to 65 Hz up the whole band (one over the tap's distance) and move as the tap drifts; they go down to nothing at Spread 5, 14 dB at Spread 4, 8 dB at Spread 7. That is the sound of a chorus pedal, which this plan refused for the pitch-shifted copy. No law that mixes the two takes in one ear avoids it. **For the owner's ear at D2** (the `3_spread` files): if 7 and 4 sound like a chorus and not like two guitars nearer together, Spread should not be a mix: either no knob (a switch alone, the simplest thing for a beginner) or Neural DSP's meaning, a time |

**A better way to read between samples, or a shelf to make up the top? Neither.**

- **Deviation 1 is not the cubic's fault and no reading fixes it.** Only reading in a straight line never passes the samples either side, and that loses 1.25 dB at 8 kHz and 5.1 at 15 kHz half-way. A longer reading is nearer the true sound, whose peaks between samples are higher still (six points: the weights' sizes add up to 1.39).
- **Deviation 2 would be fixed by six points or more, at about twice the cost, for a tenth of a decibel where a guitar amp has sound.** Two real takes differ by far more at the top. The transposer reads with the same cubic.
- **A high shelf fixes neither.** The loss is none when the tap is on a sample and 2.5 dB at 15 kHz half-way, and the tap crosses a sample up to 216 times a second at 48 kHz: a fixed shelf makes up the average, leaves the movement, and raises the peaks of deviation 1. It would also be one more filter with a memory to clear.
- **What does remove both, and deviation 3:** a distance that is a whole number of samples, which needs no reading between samples at all. That is only possible if the distance does not drift, which is Neural DSP's way, next.

**Neural DSP's way: what D0 found, and what is in its figures beyond the summary.** D0 (`02c2694`): the left side untouched; the right one copy, Spread (3 to 20 ms) plus 0 to 10 ms behind, the distance drawn anew at an attack and then held; no pitch movement; the right side 1.3 dB louder; no delay added to the left. Read from its saved figures and measured in its listening files by the review:

- **On the muted riff the distance never changes.** In all three riff files (`5_neural_dsp__riff__*`) the right side is one fixed distance behind from the first hit to the last, 49 hits at eight a second: 7.3, 17.3 and 21.9 ms. **On driven, muted playing what the owner hears from Neural DSP is a fixed delay, 1.3 dB louder on the right, not a new distance at each attack.** In the chords file (Spread 11.5 ms) a new distance comes at 11 of the 15 strums after the first, perhaps 13 (two land within 0.1 ms of the old one), and at two there is none; in the plucks file at 4 of the 5 after the first. Its detector misses attacks too.
- **It was measured with every section of the plugin off**, so its detector was listening to sound that our made-up amp had already driven. Where it listens when its own amp is on (its input, or its amp's output) was not measured.
- **A new distance is not taken more often than about every 75 to 150 ms** (clicks 25 ms apart: each distance held for three to six of them).
- **Below about 8 ms the attack is split.** With clicks 100 ms apart, at Spread 3 ms 136 of 300 clicks came out as two copies at two distances, each quieter; at 7.25 ms, 21 of 300; from 11.5 ms on, none (one, the first click of a run). That fits a change that takes about 8 ms from the attack.
- **A click's copy is between 0.88 and 1.45 times the click, in step with the part of the distance that was drawn** (longer is louder), while the body of a 250 ms note is steady at +1.2 to +1.4 dB. Something is drawn for the attack's level as well. Not understood; not measured further.

**If the owner picks it: what the class needs.** It is a different class in the same place, about the same size. What stays: the ring, the bound on what goes into it, the one mix value for on, off and Spread, `played` as `const`, everything in the object. What goes: the drift and the cubic. What is new:

1. **The distance is a whole number of samples and the read is one sample out of the ring.** Outside a change the second take is the played take's own samples, later: deviations 1, 2 and 3 are gone (largest sample 1.00 times the input's, level 0.000 dB, pitch 0.00 cents, measured below).
2. **An attack detector, the same work for every sample:** two followers of the level, a quick one and a slow one, a comparison, and a counter that keeps the next attack from being taken for about 80 ms. No search, no memory but those four numbers; cleared in `clear`.
3. **The detector must listen to the guitar before anything has driven it**, not to the amp's finished sound. Measured with a plain detector of this kind on the test's made-up playing, at the most sensitive of three settings tried: listening to the bare strings it found 49 of 49 hits of the muted riff (0.5 ms after the hit on average, 0.8 at worst) and 16 of 16 strums (1.7 ms on average, 13 at worst, where a strum begins on a quiet string); listening to the made-up amp's sound it found **1 of 49** hits of the riff through a crunch, and 9, 3 and 1 of 16 strums as the drive goes from light to heavy. A driven amp's level hardly moves at an attack. (On a steady tone for 20 s and a chord held for 8 s it found nothing after the first; on steady noise for 10 s, one.) So `process` gains an argument: `process (const float* played, const float* heard, float* second, int n)`, where `heard` is the same piece of the player's sound taken after Transpose (so that it is in time with the amp's output) and before the pedal board. The amp has that piece in its hands earlier in the same `piece` and keeps a copy of it (64 floats, a member). A few samples early or late do not matter; a millisecond does. It is read only and gets the same bound as `played`.
4. **The move to a new distance is a crossfade between two taps**, the old and the new, linear, 5 ms, moved on every sample. A jump would click and a glide would bend the pitch by semitones. Linear, between two copies of the same sound, it is never louder than the louder of them.
5. **The four rules that guard two taps** (the transposer's, for this case): never more than two taps; a fade once begun always ends; a new distance is taken only when no fade is running (the 80 ms wait is longer than the fade, so an attack never finds one); both distances inside the bounds.
6. **The fade and the detector's lateness together must be shorter than the nearest distance**, or the attack is half heard at the old distance and half at the new, which is what Neural DSP's does below 8 ms. With a 5 ms fade and an attack found within 2 ms, the nearest distance stays at 9 ms, as now. Neural DSP's shortest times (3 to 8 ms) are not offered.
7. **The draw:** a small generator of whole numbers in the object, started from a fixed number in `prepare` and `clear`, stepped only at an attack. The prints stay the same on every run and however the samples are cut.
8. **Nothing is added to the left side and nothing is reported**, as now.

**Is that still safe? Yes.** It has no allocation, no lock, no search and no feedback, and its worst piece is its average piece. A review program of the eight points (not kept; not the class to build from): a piece of 64 costs 0.239 microseconds on average and 0.334 at worst, 32,904 bytes; the same bits in pieces of 64 and of 1 to 64; on white noise and a full-scale square the largest sample out is the largest in and the level is +0.000 dB; largest step through 49 changes on the muted riff and through the strummed chords 1.000 times the played sound's. What it loses is not safety but certainty about the sound: **the result depends on a detector, and the detector was tried only on made-up strings.** A missed attack leaves a fixed delay (heard as a slap or a tone on steady sound; D0's riff files are that); a false one is 5 ms of two copies. It needs a round of its own before D3: the class and its test again (attacks found and not found on the made-up playing and, with the owner's leave, on a dry and wet take of the band's read together; no change taken inside the wait; the fade's bound; the prints), and this review again.

**What it would change in the rest of this plan.** The engine's rules (section 5), the two-sided output, the settings, the phones: nothing. Section 2 and 7 are rewritten for the method. **Spread would have to be decided again:** in Neural DSP's it is a time (how far behind), not a placing. As a time, with a 9 ms floor: 9 to 20 ms from the knob plus 0 to 10 ms drawn, inside today's 9 to 30. The page's help and the design (DD) say "how far apart"; they would follow. **The 1.3 dB** on the right is a constant in the class if the owner wants it (probably there to make up for the ear leaning to the side that plays first); it makes the right side 1.16 times the plain amp, so section 4's "no harder on the limiters" would no longer be exactly true. **Both at once** (a new distance at each attack and the slow drift between attacks) is possible and keeps the cubic and its deviations; not recommended unless the owner asks for it by ear.

**The trade, said plainly.** Ours is built, tested, the same for every kind of playing, and nothing in it has to guess; its right side is a hair duller at the very top and its pitch strays by design. Neural DSP's way is an exact copy and what the players know from their other plugins, and it stakes the sound on finding attacks. Neither costs latency or stability. For simplicity, ours.

**For the owner's listening (D2), three things that are true of the files:**

1. The Neural DSP riff files are a fixed delay throughout (above). To hear its new distance at an attack, listen to the chords and the plucks.
2. In its files the right side is 1.3 dB louder than the left; in ours the two sides are equally loud (measured in the chords and riff files). The louder of two things is easily taken for the better one.
3. Our `3_spread` files at 7 and 4 carry the comb of deviation 7. Neural DSP's three Spreads are three times, not three placings: the two knobs share a name and not a meaning.

**Not checked.** How any of it sounds: nobody has listened for this review. The class inside the amp (D3 is not built): the left side's prints, the order of `set` and `prepare`, the last look. Neural DSP's doubler with its own amp on, and what its attack's level is drawn from. The review's detector on a real guitar. `Tests/ndsp_doubler.py` was not run again; its saved figures and files were read.

### 14. The class as written again (D1b), and its real-time review (D1c; architect, 2026-12-12)

**Since D1d (`a8a2ba2`, 2026-12-13) the detector follows the difference taken twice, between samples two apart. What this section says of the detector's own figures (what it finds, the print, 0.44 microseconds) is of the one first built; the one that is built now is in section 16. Everything else here stands.**

**Verdict.** `amp::Doubler` as written again (`Source/AmpDoubler.h`, `bdb50a3`) is **safe to call on the audio thread and ready to go into the amp (D3) as it is: nothing is required in the class.** The bound asked for in section 13 (item 1) is in, on both inputs. **The owner has since listened (D2b, the same day): "Ours, equal loudness." So D3 can begin**, with the short list of its own below. **One thing the test cannot show and the review found:** the detector is sure of notes struck out of quiet and of muted playing, and much less sure of strums and of notes struck over strings that still ring. The test's 16 of 16 strums rest on its made-up strings, which all begin with a burst of noise that no real string has. That is a matter of how it sounds, not of safety: a struck note that is not found keeps the distance of the note before, which is what Neural DSP's own does through a whole riff. Nothing in `Source/` or `Tests/` was changed by the review.

**What was read and run.** Read whole: `Source/AmpDoubler.h`, `Tests/amp_doubler.cpp` and `.py`; in `Source/Amp.cpp`, `Impl::piece` and `processBlock`, where the class will stand. Run: `python3 Tests/amp_doubler.py --no-listen`, its work folder elsewhere, ALL PASS, 168 (the other three checks are the listening files, not written again: the owner was listening to them); the test program built with the address and undefined-behaviour sanitizers, `measure` to its end, no report. Review programs, built round the test's own signal makers and a copy of the class whose detector's constants can be set while it runs, and not kept: the detector over a grid of its constants; sounds that might make it take attacks that are not there; the level at which it stops finding; the same playing at 96 kHz; the playing after `amp::Transposer`; a second kind of made-up string; the difference taken twice. **All of it made-up playing: no recording was read, no test copy was started, nothing was played, and nobody has listened to anything for this section.**

**The usual list** (`docs/realtime-rules.md` section 8), for the class alone:

| | |
|---|---|
| Memory | A ring of 8192 floats and a handful of numbers, 32,920 bytes, all members. No heap call in 203 runs, 89 minutes of sound, `prepare` included |
| Locks, logging, threads, atomics | None. All of it is the audio thread's own; `prepare` is called only where `process` is not running, which is how the amp is prepared today |
| Bounded work | For each sample: one write, one subtraction, two followers, one comparison, one read (two while a fade runs), the mix. Its only loops are over the samples of the piece. A piece of 64 in the review's run: 0.44 microseconds on average and 0.50 at worst, on; 0.009 off (plugin-host's: 0.45 and 0.009) |
| The ring | Read at `write - 1 - distance`. The distance is always between `least` and `most`, and `most` is never more than 8190 of 8192: the slot read was written within the last turn of the ring and is never the one about to be written. The counters are unsigned and wrap with the ring's size. Asked for a Spread of 0, 3, -5, 60, a thousand million, an infinity and not-a-number: 5 to 30 ms behind |
| Two taps | A distance is drawn only when no fade runs. `prepare` makes the wait (3840 samples) longer than the fade (144), so an attack never finds one running. The fade's first sample is 1/144 of the new tap and its last the new tap alone |
| Ramps | On and off: one value moved on every sample while the doubler runs, 30.00 to 30.02 ms at 44.1 to 192 kHz; it runs until the value is 0, and that sample is the played sound |
| Samples, not pieces | One print (`bec11cd9ecad050e`) in pieces of 64, of 32, of 1 to 64 and of 1 |
| What it is given | `played` and `heard` are `const`. Off, `heard` is not read at all |
| Numbers | `taken()` stands at the three places a sample comes in (the copy into the ring while off, `played`, `heard`): under 1e30 or silence, so an infinity and a not-a-number are silence too. No sum can leave a float: the largest is a difference of two samples or a fade between two, under 4e30. Pieces at 1e20, 1e30, 3e37 and 3e38 in either input and in both: every sample out a number, none larger than the largest taken in |
| Denormals | Taken in as silence, so the ring never holds one. The followers fall towards nothing and rely on the amp's block having denormals flushed, as the header says and as every filter in the amp does |
| Latency | None added to the played take; nothing to report |

**The six things that differ from the plan, judged.**

| | As built | Judged |
|---|---|---|
| 1 | The detector follows the size of the step from one sample of `heard` to the next, not its level (quick up in 0.2 ms and down in 30, a slow follower of 25 ms, an attack where quick first passes 1.7 times slow plus 2e-4) | **Accepted.** One subtraction and one number more, the same work on every sample. The reason holds: with the level, no setting found the strums and kept the held chords quiet. Whether the margin is enough for a real guitar cannot be said from made-up playing: "The margin", below |
| 2 | An attack is taken only at the sample where quick first passes; one that begins inside the wait is passed by, not taken when the wait ends | **Accepted, and the better rule.** Taken late, its fade would run while its own copy comes out. Measured: two hits 79 ms apart are one new distance, 81 ms apart two; notes 50 to 75 ms apart get one for every two notes, 90 ms apart one each. It cannot stick: the slow follower follows the quick one, so on any steady sound quick falls back under 1.7 times slow (22 ms after a step) and the next rise is a new first passing |
| 3 | A denormal is taken as silence | **Accepted.** Every other sample is kept bit for bit, and with the amp's block flushing them a denormal is silence on the left as well. Off, `second` is still `played`, whatever it holds |
| 4 | "No step over 1.1 times the played sound's" does not hold on a bare low tone during a fade: 1.58 times at 110 Hz | **Accepted; the plan's figure was wrong for a bare tone.** A fade between two taps adds its own slope to theirs. What holds on any sound, by arithmetic: no step larger than the played sound's largest step, plus its largest sample times two over the fade's length in samples (2/144 at 48 kHz), plus that sample times 2/1440 while the switch's ramp runs. On playing the step is 1.000 times the played sound's. It is not a click (60 dB under the tone above 6 kHz). What it is: for 3 ms two copies of a tone that stand half a turn apart cancel. Whether that dip is heard on a clean held note is for the ear, in the room |
| 5 | Above 6 and 10 kHz a change is compared with the 3 ms before it only where the top is less than 60 dB under the sound's own loudest top | **Accepted.** In the changes left out the top during the fade is at most 61.7 dB under the sound's loudest 3 ms in all (74.9 where the fade adds most: 16 dB over the louder of the two taps alone, on plucks through the made-up cab above 10 kHz). And in no change at all is the top louder than the played sound's own loudest top (7.4 dB under it at the nearest) |
| 6 | Three weaknesses named by plugin-host | **Accepted, each.** A fade begun by a turn of Spread can fall on an attack's copy: only while the knob is turned or a scene sets it, one fade. An attack passed by in the wait plays at the old distance: that is what the wait is for. Strings struck softly and dully are found late (49 of 49, 37 within 2 ms, 2.50 ms at worst): at Spread 5 none of the riff's then had the fade still running when its copy came out (least margin 0.02 ms), and one of 13 soft strums did, for the last 0.73 ms of the fade |

**The margin: what the made-up strings can and cannot say.**

*The test's own strings (Karplus-Strong), by the ratio; the fall 30 ms as built.* Found of 49 riff hits (within 2 ms) and of 16 strums; attacks taken after the first in seven chords held for 8 s each:

| Ratio | Riff | Strums | Riff struck softly, dulled above 1000 Hz | Dulled above 500 Hz | Soft strums (1000, 500) | In held chords |
|---|---|---|---|---|---|---|
| 1.3 | 49 | 16 | 49 (49) | 49 (49) | 16, 16 | 12 |
| 1.4 | 49 | 16 | 49 (49) | 49 (47) | 16, 16 | 3 |
| 1.5 | 49 | 16 | 49 (49) | 49 (45) | 16, 16 | 0 |
| **1.7, as built** | 49 | 16 | 49 (49) | 49 (37) | 16, 13 | 0 |
| 2.0 | 49 | 16 | 49 (47) | 49 (24) | 14, 10 | 0 |
| 2.5 | 49 | 16 | 41 (33) | 32 (11) | 9, 7 | 0 |
| 3.0 | 49 | 16 | 23 (18) | 13 (4) | 6, 4 | 0 |

Steady tones, a tone shaken 2 dB and steady noise gave none at any ratio. With the fall at 15 ms the held chords give 4 at 1.5 and none from 1.6; at 8 ms, 4 at 1.7 and none from 2.0: plugin-host's figures hold. So on these strings 1.7 stands 1.7 dB above the first attack that is not there and more than 6 dB under the first bright hit lost.

*A second kind of made-up string, written for the review:* each string a sum of partials as a pickup sees a plucked string (sizes falling as one over the number, a little out of tune with each other as stiff strings are, the high ones dying sooner; "dull", "middling" and "bright" by how soon). It begins at once, with no burst of noise, and keeps its top far longer than a Karplus-Strong string. Not a guitar either. At the ratio as built, and at 1.5 and 2.0:

| | 1.5 | 1.7, as built | 2.0 |
|---|---|---|---|
| A muted riff, eight hits a second | 48 of 48 | 48 of 48, all within 2 ms | 48 of 48 |
| Strums, the strings 12 ms apart (dull, middling, bright) | 16, 11, 8 of 16 | **10, 7, 3 of 16** | 4, 2, 1 |
| Strums, the strings 3 ms apart | 16, 15, 12 | 16, 14, 7 | 12, 7, 4 |
| Single notes every 400 ms, each ringing on under the next two | 23, 22, 18 of 24 | **22, 19, 11 of 24** | 20, 11, 6 |
| The same, each stopped as the next begins | 24, 23, 19 | 24, 21, 17 | 21, 18, 13 |
| Seven chords held 8 s each | none | none (one in 56 s at 1.4, in three of six kinds) | none |

Stopping the last chord 20 ms before the next strum hardly helps (12, 8, 6 of 16), nor does a click of a tenth of the string's size at each string (11, 6, 5). The reason is in the method: a string that still has its top holds the quick follower up, and a new note as loud as the last is then less than 1.7 times it; a strum's six strings 12 ms apart are six small steps that the slow follower climbs with.

*Sounds that might be taken for attacks, as built:*

- **Low notes with one sharp edge in each turn of the wave** (a sawtooth, or one click a turn; 20 s each): from 41.2 Hz up none or one; at 36.7 Hz one; **at 30.9 Hz and below about ten new distances a second**, one every few turns for as long as the note lasts. A sine and a struck string at those pitches: none. No guitar goes there (a seven-string's low B is 62 Hz, an eight-string's F sharp 46); the lowest string of a five-string bass (31 Hz) played hard and bright could.
- **Noise in a narrow band** (10 to 300 Hz wide, round 500, 2000 or 5000 Hz): up to 2.4 new distances a second. Nothing a guitar makes by itself is known to be that; it is the nearest made-up thing to a bright chord's upper partials drifting against each other, and the second kind of string, which has them, gave none.
- **A level that goes up and down 10 dB five to twelve times a second:** one new distance at each swing. At 6 dB and less, and at 10 dB twice a second: none.
- **None:** two tones beating against each other at any rate from 1 to 60 Hz and any depth; steady white noise at any level from 3e-5 to 0.3; a string ringing out over hiss; hum with a buzz.

*How quiet.* The 2e-4 is a floor on the step between samples, so what it means for playing depends on how bright the playing is. The riff as the test makes it is found at a thousandth of its level (60 dB under full scale). Struck softly and dully it is found while its largest sample is over about 0.005 (46 dB under full scale: 48 and 46 of 49) and not at 0.0016 (13 and 1 of 49). The detector listens after the Input knob, so a player who has brought the page's meter into its zone is far above that. At 96 kHz the same playing meets a floor 6 dB higher (the step between samples is half as large); the amp is silent at any rate but 48 kHz today, so that is told and nothing is asked.

*After Transpose* (`heard` is taken after it; the review put the test's playing through `amp::Transposer` as it is in `Source/` and gave the result to the class as both inputs): at -12, -7, -5, -2, -1, +2 and +5 every hit of the riff, every strum and every pluck is found, none that is not there, none in the seven held chords or in four steady tones. The splices are not taken for attacks. The attack comes out of the transposer 2.5 to 4.7 ms after the bare hit, in what is heard and in what is played alike.

**Judged.** The detector does what the plan asked on the playing the plan named, and both of its ways of being wrong are mild: a note not found is a held distance (Neural DSP's own found 11 to 13 of 15 of the test's strums and none of the riff's hits after the first: section 13), and an attack that is not there is one 3 ms fade that measured clean. **What made-up playing cannot say is where a real guitar stands between the two kinds of string.** The test's strings flatter the finding (their burst of noise) and are hard on the held chords (dull strings whose level beats); the second kind is the other way round. They pull the ratio in opposite directions, so it is not moved now. **It does not have to be right now: the detector's constants, and what it follows, are in no settings, preset or scene, and can be changed after the first real guitar without anything stored moving.** Spread's start cannot, and it does not depend on the detector: on the listening files' playing every hit is found and nothing else, by the detector as built and by the one below, so what the owner heard at D2b holds whichever stays.

**The difference taken twice: tried by the review, for plugin-host to weigh (step D1d; since built, two samples apart and not between neighbours: section 16).** In the copy, the detector was given the step of the step (`now - 2 * before + beforeThat`: one subtraction and one kept number more) and nothing else changed, the ratio 1.7 and the floor 2e-4 as built:

| | As built | The difference taken twice |
|---|---|---|
| The test's strings: riff; struck softly, dulled above 500 Hz | 49; 49 (37 within 2 ms) | 49; 49 (49), and the same at every ratio from 1.4 to 2.5 |
| The test's seven held chords, at ratio 1.4 | 3 | none |
| Second kind: strums 12 ms apart (dull, middling, bright) | 10, 7, 3 of 16 | 16, 16, 7 |
| Second kind: single notes ringing on | 22, 19, 11 of 24 | 24, 24, 20 |
| Second kind (dull, middling), hiss at 0.001 under it: strums; single notes | 10, 7; 23, 19 | 16, 16; 24, 23 |
| The same at a tenth of the level, hiss at 0.0003 | 8, 3; 22, 13 | 14, 10; 22, 22 |
| The same at a tenth of the level, hiss at 0.001 | 1, 1; 12, 8 | 1, 1; 4, 2 |
| Held chords of both kinds, with and without hiss | none | none |

Better or the same everywhere but quiet playing over loud hiss, where neither does well and the one built does a little better. It listens higher up, where a struck string is sharpest and hiss is loudest. **Not tried with it: low notes with a sharp edge, narrow bands, what the floor should be, the split at Spread 5, other rates.** Not asked for as it stands: asked to be tried properly.

**For plugin-host.**

*Required in the class before D3:* nothing.

*In D3 (the amp). The first three are section 13's items 2 to 4; they stand.*

1. **The last look's refusal also calls `doubler.clear()`**, beside `clearFilters()` and `convolution.reset()`; the look covers both sides and clears both.
2. **`set` before `prepare` and before `clear`**, in `Impl::prepare` and where `resetAsked` is taken.
3. **The class's figures for tests are the audio thread's own.** New, for D8: the count of attacks taken, the count of turns and the distance go out through relaxed atomics, stored once a piece as `transposeTap` is, and a test copy's `/amps` shows them (`doublerAttacks`, `doublerTurns`, `doublerDistanceMs`). Without that the room has nothing to count. Nothing else reads the class from another thread.
4. **`heard` is copied in every piece**, straight after `transposer.process` and before the gate's loop: 64 floats, whether or not the Doubler is on. `set` may start the doubler later in the same piece, and it reads `heard` from its first sample.
5. **`process` is called in every piece, on or off** (off, it keeps the ring), after the first look has cleared a piece the amp sound got wrong.
6. **`--test-amp` gains:** with Transpose at -5 and at -12, every hit found and nothing taken in a held chord (9.2 has the hits at -5).
7. **The copy's level is 1, and Spread starts at 6 ms.** The owner's word at D2b (2026-12-12): "Ours, equal loudness." No multiply where `second` is written; the header's sentence on 1.3 dB can say that it was heard and not taken. The start was not answered and stays as planned; it is fixed for good by the first settings D3 writes.

*Asked for, before the room and not before D3 (step D1d; it touches only `AmpDoubler.h` and its test, and nothing stored):*

- **`Tests/amp_doubler` stops resting on one kind of string.** Told, not checked, so that the constants stay free: the second kind of string (strums at 3 and 12 ms a string, single notes over ringing ones, held chords, a riff); hiss at 0.0003 and 0.001 under playing at full level and at a tenth; narrow bands of noise; the level at which soft playing is lost. **Checked:** a sawtooth from 41.2 Hz up takes no more than one after its first (a later change of the constants must not reach a guitar's lowest notes).
- **The difference taken twice, tried properly** against the one built on all of that, with its own floor. Kept if it is better on both kinds of string and no worse under hiss at the levels a guitar comes in at; then the architect reads the change.
- **Two lines of the header:** the floor's comment says what it means for playing (soft, dull playing is found down to about 46 dB under full scale, bright playing far lower), and "2 ms, checked by the test" says on which playing.

**For the room (D8, or P7 if a guitar is there first).** With the Doubler on and a test copy's `/amps` read before and after each: twenty single notes struck softly and twenty hard, left to ring into each other; twenty strums of open chords, slow and fast, with no stop between; a muted riff; a chord held ten seconds, five times; a bend with vibrato held ten seconds. The count should go up by about the notes struck and not at all in what is held. **Which way to move if it does not:** strums or ringing notes not found, the ratio down towards 1.5 (the test's held chords give their first attack that is not there at 1.4) or the difference taken twice; new distances heard or counted inside held notes, the ratio up towards 2.0 (the test's softly struck strings are then found later: 24 of 49 within 2 ms in place of 37). If a five-string bass is ever doubled and flutters on its lowest string, a longer fall; nothing is done for that now.

**For the owner, in plain words.** The Doubler listens for each note you strike. On the made-up playing it finds every one. The review tried harder made-up playing and found that strums over strings that are still ringing may be found only some of the time; nobody can say how often on a real guitar until one is played through it in the room. When it does not find a note, the second guitar keeps the gap it had: that is what the Neural DSP files you chose do through a whole riff, and it is never a click. How it listens can be changed after that first try without touching anything saved.

**Not checked.** How any of it sounds. A real guitar. The class inside the amp (D3 is not built): the left side's prints, `heard` in the same piece, the last look, the count for a test copy. An Intel Mac (this one is an M5): the cost there, and the followers without the amp's flushing of denormals. `Tests/ndsp_doubler.py` was not run; the listening files were not opened.

### 15. In the amp and in the engine (D3, D4), and the real-time review (D5; architect, 2026-12-13)

**Verdict.** The Doubler as built in the amp (`457e041`, plugin-host) and in the engine (`93d28ab`, audio-engine) is **safe on the audio thread. Nothing is required of either for real-time safety.** What it adds there is what sections 5 and 7 planned and no more: in the amp one copy of 64 floats, one call of the class and three relaxed stores for each piece; in the engine one load and one compare for each block of a channel that is not a doubled amp in a Main mix on one output. One thing is required, and it is not the Doubler's: **a file measured while the Mac is in Low Power Mode is kept at twice its cost for good** (found by plugin-host while testing D3). Decided in 5d section 15b; step P4b there. Three small things are asked for, below, and one point is answered. **No deploy before D7 and P4b, as before.** Nothing in `Source/` or `Tests/` was changed by the review.

**What was read and run.** Read: the two commits' changes to `Amp.cpp`, `Amp.h`, `AmpDoubler.h`, `Engine.cpp`, `Engine.h` and `Remote.cpp` whole; `Impl::piece`, `processBlock` and `prepareToPlay` in the amp, `GainProcessor::processBlock` and `Engine::updateMixer` as they now stand; `Timeline.cpp` where a recorded track's own pan reaches a player's channel; the parts of `Tests/phone_pan.py`, `Tests/lr.py` and `Tests/mix_doubler.py` that make their bands, and `phone_pan.py`'s limiter checks. The tests the two wrote (`AmpTest.cpp` section 14, `Main.cpp --test-mix-doubler`) were not read to their end. Run by the review, through the shared lock, one muted test copy at a time, the Mac on mains and not in Low Power Mode, from the test build as the two had left it (newer than every source file): `Tests/mix_doubler.py`, ALL OK, 93 (in it `--test-mix`, its 27 lines as before, and `--test-mix-doubler`, 25 lines); `Tests/amp_engine.py`, ALL PASS, 417 (the left side's prints `b479ae159e0831ec` and, at Transpose -5, `33dc3951897317f2`, with the Doubler off, on and thrown about 301 times; 49 of 49 hits and none that is no hit through a clean amp, a driven one, two pedals, and Transpose -5 and -12, 3.33 and 4.67 ms after the hit at worst; a block of 64 through the whole amp 35.66 microseconds off and 35.98 on; one file measured five times 0.786 to 0.791); no test copy was left running. **Nobody has listened to anything; no guitar has been played through it.**

**In the amp, against section 14's list for D3.**

| Asked for | As built |
|---|---|
| The last look's refusal clears the doubler; the look covers both sides | In: `finite` takes both sides, both are cleared, and `clearDoubler()` stands beside `clearFilters()` and `convolution.reset()`. A refused piece costs one more `memset` of 32 kB |
| `set` before `prepare` and before `clear` | In, at all three places: `Impl::prepare`, the `resetAsked` path, the last look (`clearDoubler` is `set`, then `clear`) |
| The figures for tests are the audio thread's own; the counts go out through atomics | In: `tellOfDoubler`, three relaxed stores once a piece while the doubler runs and once after; the counts are added up in the amp, so a `clear()` does not take them back. A test copy's `/amps` shows `doubler`, `doublerAttacks`, `doublerTurns`, `doublerDistanceMs` |
| `heard` copied in every piece | In: one `memcpy` straight after `transposer.process`, before the gate's loop **and before the dip's fade**, so the dip of a new amp sound or board is not in what the detector hears and the sound coming back is not taken for a struck note |
| `process` called in every piece, on or off | In, after the cab and after the first look has cleared a piece the amp sound got wrong |
| Transpose in the attack test | In: 49 of 49 at -5 and at -12 through the whole amp, one and no more in a held chord |
| The copy's level 1, Spread's start 6 ms | In. `spreadAtStart` is the class's constant and the settings leave Spread out at 6: **the start is now fixed for good** |

And beyond the list, read for the rules:

- **Two outputs, one layout.** The right side is written whole in every block (the left's own samples while the Doubler is off), so nothing that arrives in the second channel is ever heard. A block handed over with one channel plays, the right going to a piece of the amp's own. The amp is never bypassed by the graph (nothing in `Source/` calls `setBypassed`), which matters because JUCE's bypass of a one-in, two-out plugin would leave the right side silent.
- **The left side is the arithmetic it was:** the class takes `post` as `const`, and the left is `post[i] * g` as before with `g` read once for both sides. The prints from before the amp had Transpose and before the board hold with the Doubler off, on, and thrown about.
- **One gain for both sides on the same sample; the meter the louder side; the latency 0.**
- **The listener on the switch** (`parameterValueChanged`) runs on whatever thread sets the parameter, under JUCE's own listener lock; the audio thread never sets a parameter, and from any thread but the message thread the listener does nothing at all (nothing posted). A phone's `param`, a scene, a band being read and the page all set it on the message thread (`Remote` hands every command over with `callAsync`).
- **A zero's sign (item 5 of what was asked).** The class takes in a sample smaller than the smallest ordinary float as +0, so a -0 in the played take is +0 in the second. Off, the right is the left bit for bit, -0 included. **Accepted:** the sign of a zero is not sound, no sum after it can tell, and the tests that hold "the left's own samples, that many samples earlier" count a zero as a zero.
- **Prepared or reset with the switch on, the right is silent until the distance has gone by** (5 to 30 ms), then the second take with no ramp. No click: what arrives is the played take's own beginning, later. Accepted.

**In the engine.**

- **`GainProcessor::mainPlayedSide` (item 1). Accepted as built.** An atomic 0 or 1, read relaxed once a block; `playedSide`, a `SmoothedValue` of 30 ms, is the audio thread's own. At rest at 0, which is every channel but a doubled amp in a Main mix on one output: `setTargetValue` with the value it has (nothing done), `isSmoothing()` and one compare, no sample touched, so the bytes are the ones from before (`--test-mix`, 27 lines; "a stage that was never told" in `--test-mix-doubler`). While it moves: `right += k * (left - right)` with `k` moved on every sample, so the ramp is 30 ms in any block size. At rest at 1: a plain copy of the left onto the right, which is cheaper than the sum and exact; the block in which the ramp ends is still the sum with `k` at 1, right to a last bit, and the copy follows. It stands after the take's tap (`wetSink`) and the copy for the players' mixes, which keep both sides, and before the Main mix volume, its meter, `tap` and `stemSink`, which then see a plain guitar. No lock, no allocation, nothing added to the latency.
- **The three rules are message-thread arithmetic** (`sendSides`, `mainSides`, `pushMainGain`), handed over as the gains always were, and ramped by the code that ramps them. `(1, 1)` to `(2, 0)` in a mix on one output is the same sound while the two sides are the same, and a straight line between two sums otherwise.
- **A recorded track's own pan cannot reach a doubled amp's channel.** `setTrim` is given only for a MIDI track that plays the player's plugin; the amp takes no MIDI, and an audio track never passes through a player's channel. (Had it, a track panned right would have been silent in every mix on one output.)
- **`doubledChanged` (item 3). Accepted.** The amp tells only on the message thread; every way the switch is set today is on the message thread, so the gains follow in the same turn; and `updateMeters` compares `isDoubled` with `Member::doubled` thirty times a second for anything that told nobody. Late by a tick, a listener on one output hears at most the two takes added for some tens of milliseconds, fading, with no step (section 5.4; measured by `Tests/mix_doubler.py`: at most a twentieth of the second take for one block when switched on, half of it fading over 30 ms when switched off). **Noted:** `doubledChanged` calls `updateMixer` whether or not the band is whole, where section 5 said "when the band is whole, else with the `touch()` that ends the build". `updateMixer` on a half-read band works the gains out for the players there are and may wire the outputs once more than needed; the `touch()` at the end puts it right. Message thread only, while a band is being read. Left as it is.

**Asked for (1 to 3), and answered (4). None of it holds up D6 or D7.**

1. **`Engine::isDoubled` asks the amp (item 2): `amp::Processor::doubled()`**, in place of walking the amp's parameters for the one whose id is `doubler` (six casts and string compares a call; thirty times a second for each amp in `updateMeters`, twice for every row of every mix each time `/state` is made, and in every `updateMixer`). It is the message thread and it is not slow; but it is one typed read against a search by a name that the engine has no other reason to know. `doubledForTest` stays in front of it. audio-engine, with D6.
2. **A file handed over just before a take begins (item 4).** The refusal is asked when the file is handed over; the answer is taken up to a third of a second later, after the check and the measurement, and by then the band may be counted in. What can follow is one dip in each amp that was waiting for that file, in the first moment of a take. **Not to be closed by refusing again when the answer is taken:** a copy that was damaged has been written again by then, and a refusal would leave it whole with no amp told, so that adding the file once more would find nothing to do. **If it is closed, by putting the answer off:** `Library::accept` and `acceptPedal`, finding a take running, try again a little later, as `measureUnmeasured` does. Accepted as it stands until then: the page has been grey since the count-in began, and the dip is in the count-in. plugin-host, with P4b or not at all.
3. **`Tests/phone_pan.py` reads the band's own folder (item 8),** as every check that begins with `lr.fresh_band()` does: `session.xml`, `plugins.xml`, `audio.xml` and `levels.xml` are copied from `~/Library/Application Support/LiveRoom`. For the Doubler the owner's word is that nothing of the band's is read. **The change, with D6 (companion-sync):** `own_folder`, `EMPTY` and `NO_PLUGINS` move from `Tests/mix_doubler.py` into `Tests/lr.py` as one helper (`lr.own_band()`), and `phone_pan.py` begins with it: its three plain players are already its own, and as far as it was read nothing else in it needs the band but one check, "the drummer's plugin with two outputs is stereo", which becomes the built-in amp's (`stereo` false with the Doubler off, true with it on: the check D6 needs anyway). **Its limiter checks (lines 239, 240 and 250) fail now and then because they read once after a fixed wait:** the read-out falls by a fifth at each meter tick and is 0 only once it is under 0.05 dB (two thirds of a second from 4.5 dB), the words are held 3 s from the last tick at 3 dB or more and not from the command, and `/state` is made ten times a second. They should ask `/state` every tenth of a second until what they wait for is so, and then check how long it took (idle within 1.5 s; the words still there at that moment, and gone between 3.0 and 4.5 s after the last read at 3 dB or more). **And for the coordinator and the owner: `lr.fresh_band()` is how more than forty checks get their band.** Whether the owner's word reaches those is not the Doubler's to settle; it is put here so that it is asked.
4. **`sends[].stereo` (item 7) is exact for the amp as built:** `givesTwoSides` answers `isDoubled` for the built-in amp, so `stereo` is false while its Doubler is off, which is what the phones read before the amp had two outputs, and true while it is on. It is not "always true": without that line it would have been, since the amp now has two outputs. Nothing to change; D6 shows the pan as off from `doubled`.

**Not checked.** How any of it sounds, and a real guitar: D8 (section 14, "For the room"). The six amps doubled at 64 samples on the band's interface: D8. An Intel Mac. `Tests/amp_band.py`, `amp_tsan`, `amp_hold`, `amp_heap` and `Tests/phone_pan.py` were not run by the review (plugin-host's and audio-engine's runs are relied on). The Mac in Low Power Mode was not tried by the review: it would mean changing the Mac's settings. The page (D7) and the phones (D6) are not built.

### 16. The detector on harder made-up playing (D1d), read by the architect (2026-12-13; `a8a2ba2`)

**Verdict.** Safe on the audio thread, and **accepted as built**: the detector now follows the difference taken twice, between samples two apart. The one place where it does worse than the first detector is accepted and written down below; **no floor that follows the hiss is asked for**, because the floor is not what loses those notes. Nothing is required of plugin-host. Nothing stored has moved, so what the owner chose at D2b stands.

**As built.** What the two followers follow is the size of `now - 2 * before + beforeThat`, the three samples `apartMs` apart (1/24 ms: two samples at 48 kHz, four at 96), the last 32 samples of `heard` kept in a ring of the class's own. The ratio 1.7 and the floor 2e-4 are as they were; the followers, the wait and everything after the detector are untouched. The object is 33,056 bytes. One print in pieces of 64, of 32, of 1 to 64 and of 1: `24540edfe21e2dbc` (it was `bec11cd9ecad050e`; the distances fall at other samples).

**For the audio thread, by reading and by the review's run.** For each sample one more subtraction, one more read and one write into a ring of 32 floats, indexed through a mask; no loop and no include added; `apart` is whole samples, set in `prepare` and held to 1 to 15 at any rate; `start` clears the ring and its counter, so a doubler switched on hears nothing of what was played before. `heard` is still read through `taken()`, so nothing not finite and nothing tiny reaches the followers, and the largest value they can be given is four times the guard's bound, far inside a float. Nothing stored, latency 0. `Tests/amp_doubler.py --no-listen`, run by the review: ALL PASS, 170; no heap call in 475 runs; on, 0.407 microseconds a piece of 64 on average and 0.458 at worst (the first detector: 0.44); off, 0.0074. Inside the amp (`Tests/amp_engine.py`, run by the review through the lock: ALL PASS, 426; on the test build as plugin-host left it, which is eight minutes older than the header's last change, a sentence of comment by plugin-host's account; it was not built again, and its figures are the new detector's): 49 of 49 hits and none that is no hit, bare, driven and with two pedals, at worst 0.33 ms after the hit; 3.00 ms at Transpose -5 and 4.67 at -12; a chord held 8 s, its beginning and nothing after.

**What it finds: the review's own count.** The review built the test's program twice, against the header before `a8a2ba2` and after it, and once more with the samples three apart (`apartMs` 1/16), and ran all three on the test's told lines. Dull, middling and bright strings of the second kind; the muted riff has 48 hits, the strums 16, the single notes 24:

| | The first detector | Two apart (built) | Three apart |
|---|---|---|---|
| Bare: strums 12 ms a string; 3 ms; notes ringing on | 10, 7, 3; 16, 14, 7; 22, 19, 11 | 16, 15, 7; 16, 16, 12; 24, 24, 19 | 16, 9, 4; 16, 15, 8; 24, 24, 15 |
| Bare at a tenth of the level, hiss at 0.001: the same three | 1, 1, 1; 8, 6, 3; 13, 8, 3 | 12, 4, 2; 16, 15, 8; 23, 22, 15 | 13, 6, 2; 16, 13, 7; 24, 21, 12 |
| Through the made-up pickup: the same three | 10, 5, 2; 16, 9, 8; 23, 17, 8 | 15, 6, 3; 16, 14, 7; 24, 19, 11 | 15, 6, 3; 16, 13, 7; 24, 19, 11 |
| Pickup, at a tenth, hiss at 0.0003: the same three | 2, 1, 1; 10, 4, 4; 18, 9, 5 | 7, 4, 2; 15, 8, 5; 24, 14, 7 | 13, 6, 3; 16, 10, 6; 24, 18, 10 |
| **Pickup, at a tenth, hiss at 0.001 (a fortieth of the playing): the muted riff** | **42, 40, 39** | **33, 32, 28, and 4 that are no hit** | 48, 48, 48 |
| The same: strums 12 ms; 3 ms; notes ringing on | 1, 1, 1; 1, 1, 1; 2, 1, 1 | 1, 1, 1; 2, 1, 1; 2, 2, 1 | 4, 3, 1; 12, 5, 4; 20, 10, 3 |
| The test's own riff; struck softly and dully (of 49; within 2 ms) | 49; 49 (37) | 49; 49 (42) | 49; **47 and 2 that are no hit (20)** |
| The softly struck riff with its largest sample at 0.005; at 0.0016 | 46; 1 | 49; 40 | 42 and 6 that are no hit; 24 |
| A sawtooth at 41.2 Hz and at 46.25 Hz, new distances after the first in 20 s | 1; 1 | 0; 0 | 0; 0 |
| A chord whose strings end dead, each in one sample | 1 | 2 | 2 |

In the 72 told lines of the second kind (three strings each), two apart finds as many as the first detector or more everywhere but in the line in bold, and by one in three other places: the bright string's strums 3 ms apart through the pickup (7 of 16 against 8, with no hiss and with hiss at 0.0003) and the beginnings of the seven held chords through the pickup under hiss at 0.0003 (3, 4, 4 of 7 against 4, 4, 4). plugin-host's figures are the review's, to the digit.

**The trade, judged (asked: accept, or ask for something else such as a floor that follows the hiss).** **Accepted.**

- *What is lost and what is gained.* Lost: about a quarter of the hits of a muted riff, and on two of the three strings two fades that no note asked for in six seconds, when the playing is quiet (its largest sample 0.043, 27 dB under full scale, below where the page's meter asks for it) and hiss stands a fortieth of that under it. In that same state neither detector finds a strum or a ringing note at all (1 of 16, 2 of 24), so the Doubler is already holding its distance through most of what is played. Gained, at every level with no such hiss: the strums and ringing notes that the review of D1c found the first detector losing (16, 15, 7 where it found 10, 7, 3), soft playing found about 10 dB lower, the low sawtooth quiet.
- *How likely the bad line is.* A guitar straight into the interface, which is what the app is for, does not hiss a fortieth of its playing: an input's own hiss is some thousands of times under a guitar. What a guitar brings is mains hum, and that is low and steady, which the difference taken twice passes by better than the first did (the sawtooth line). Hiss that loud means a pedal with a lot of gain in front of the interface. That is a guess about real rigs, not a measurement: nobody has put a guitar through it.
- *Both ways of being wrong are as mild as before.* A hit not found keeps the distance of the note before; one taken that is no hit is one 3 ms fade under the two-tap rules.
- *Why not a floor that follows the hiss.* The comparison already does: an attack is `quick` over 1.7 times `slow` plus the floor, and `slow` is the hiss's own size 25 ms long. What loses the notes is where the detector listens. The difference taken twice is loudest at a quarter of the rate, 12 kHz, where a pickup has left little of the string and hiss is all there. A floor raised with the hiss would find fewer, not more.
- *What does help is known, and is one number.* Three apart listens at 8 kHz: under the pickup with hiss it finds every hit of the riff and most of the notes, and with no hiss it is the same as two apart through the pickup. It is not taken now because of what it costs where there is no hiss: the test's softly struck strings (47 of 49, two that are no hit, 20 within 2 ms where two apart has 42) and the bright bare string's strums. Which of the two a real guitar is nearer cannot be said from made-up playing, and the choice is in nothing stored.

**A sound cut off dead in one sample is taken as an attack** (the last line of the table; the test tells it). An end that sharp is a step. No hand ends a string so, and nothing in the amp before `heard` does (Transpose fades its changes; the gate and the dip come after). A dropout before the amp or a kill switch on the guitar would, and costs one fade. `Source/AmpTest.cpp`'s held chord was changed to die away over its last 10 ms for this; that change is right, the test was asking of the detector what no playing asks.

**For the room (D8): added to section 14's list.** One of the guitars through the noisiest thing the band owns that goes before the interface (a drive or a compressor pedal, turned up), a muted riff played softly, the count read from `/amps` before and after. **Which way to move, now:** hits lost or distances counted in the rests under hiss, `apartMs` to 1/16 (three apart at 48 kHz); strums or ringing notes lost on a clean guitar, the ratio down towards 1.5 (it flutters on a sawtooth at 41.2 Hz there, so a bass is then tried too); new distances in held notes, the ratio up towards 2.0 (it loses strums). Section 14's "the difference taken twice" as a way to move is used up: it is what is built.

**Not checked.** A real guitar, real hiss, real hum. How it sounds: nobody has listened since the change, and the listening files the owner chose from were made with the first detector (on their playing both find every hit and nothing else, so the files would differ only in which distances were drawn; the review did not make or open them). 96 kHz (the amp is silent there today). An Intel Mac. `Tests/amp_band.py`, `amp_hold`, `amp_heap` and `amp_tsan` were plugin-host's runs, not the review's.

### 17. The phones and the page (D6, D7), read by the architect (2026-12-13; `56e3588`, `f28f9f7`)

**Verdict.** Safe. **Neither commit touches the audio thread:** `Engine::isDoubled` is the only line of the engine that changed and it runs on the message thread; the rest is `Remote.cpp`, the phone's page, `AmpPage`, `MixerPanel`, `MainComponent` and one help line of `ChannelStrip`. Nothing is required of either for real-time safety, and no full round of tests follows from them. **The block "no deploy between D3 and D7" is lifted:** the Mac's amp page has the control, the Mixes tab says what a mix on one output hears, and the phones show a doubled channel's pan as off. What still stands before a deploy is listed at the end.

**What was read, and what was not run.** Read whole: both commits' changes to `Source/Engine.cpp`, `Remote.cpp`, `AmpPage.cpp` and `.h`, `MainComponent.cpp`, `MixerPanel.cpp` and `.h`, `ChannelStrip.h`, `Assets/remote.html` and `docs/protocol.md`; every caller of `Engine::isDoubled`, `hearsTwoSides`, `mixIsMono` and `mainIsMono`; `assignPlugin` and `clearPlugin`. Nothing was run again: the builders' figures are relied on (`Tests/amp_page.py` ALL OK 245, `phone_pan.py` 84 and 0 failed, `mix_doubler.py` ALL OK 92, `phone_pedals.py` ALL PASS 29). The page's script was parsed, not drawn (5d section 15d).

**1. `Engine::isDoubled` asks the amp (section 15, asked for 1): in, and safe wherever it is called.**

- **Every caller is on the message thread:** `updateMixer` and `pushMainGain`, `updateMeters` (called from `MainComponent`'s timer), `Remote::describeBand` (the desktop's ten-a-second timer) and `givesTwoSides`, `MixerPanel` (`fillChannel`; `hearsDoublerPlain` from `paint` and `mouseMove`), the Studio's `noteDoubled` (a take's start, its stop, and the journal written from the Studio's timer), and a test copy's `StudioTest` (through `liveMainGains` and `sendGains`, which nothing else calls). None is reached from `processBlock`.
- **The pointer cannot outlive what it points at.** `Member::processor()` is `pluginNode->getProcessor()`. `pluginNode` is set in the load's callback and cleared in `clearPlugin`, both on the message thread, and it is a counted reference: the amp lives at least as long as the player points at it. `isDoubled` takes the pointer, asks and lets go within its own call; nothing keeps it across a turn of the message loop, so a plugin swapped between two calls is simply the other plugin at the second. `clearPlugin` takes the node out of the graph before it clears the pointer; in between, the amp is still whole.
- **The cast.** `dynamic_cast` to `amp::Processor` on a live plugin of any maker's gives null or the amp; the app does the same in a dozen places. `doubled()` then reads one atomic of the switch's parameter. Thirty times a second for each instrument, and a few more for each `/state`: nothing.
- **The rule to keep** (`docs/realtime-rules.md` 3.4): `isDoubled`, `hearsTwoSides` and `processor()` are the message thread's. The audio thread learns that a channel is doubled only from the gains and `mainPlayedSide` pushed to it.

**2. The phone's line: should it fall back to the Main mix as the Mac does? Yes. Asked for (step D9), not required for the deploy.** As built, with the Doubler on:

| The amp's player | The Mac's amp page | The phone, under the Doubler row |
|---|---|---|
| A mix of their own, on a pair | nothing | nothing |
| A mix of their own, on one output | "Yash can't hear the Doubler: one output" | "Not heard in your headphones: one output" |
| No mix of their own; the Main mix on a pair | nothing | nothing |
| **No mix of their own; the Main mix on one output** | **"Yash can't hear the Doubler: one output"** | **nothing** |
| No output anywhere | nothing | nothing |

- **The reason written in the page and in `docs/protocol.md` covered only the last row.** "`hearsTwoSides` is false with no output chosen too, and then the Mac says nothing": with no output of their own, `hearsTwoSides` follows the Main mix, and the Mac is silent only when the Main mix has no output either. The protocol's two places are corrected.
- **A phone cannot tell the fourth row from the fifth:** `/state` does not say what the Main mix plays from. So it is not a change to the page alone.
- **Decided: one rule, worked out on the Mac, as `mix.limiting` is.** `Engine::hears (player)` gives what `MainComponent`'s `hearing` now puts together by itself: two sides, one output or none, and whether that is the player's own mix. ("A mix of their own" is `mixIndex >= 0 && mixOutput >= 0`, and it is written out in `Engine::hearsTwoSides` and again in `MainComponent`; it should be said once, in the engine.) `/state` gains **`mix.hears`: `"two"`, `"one"` or `"none"`** beside `hearsTwoSides`, which stays and is true exactly when it is `"two"`. The page shows its line while the Doubler is on and `mix.hears` is `"one"`. A page that does not know the field goes by `mono`, as today.
- **The words for the fourth row are not the second row's.** "Not heard in your headphones" is wrong for a player who has no headphones chosen and hears the room's speakers. `mix.output` under 0 already tells the page which row it is. The words are the ux-designer's, with the beginner-advocate.
- **Why not required.** The fourth row needs a player with no headphones output chosen, the Main mix on a single output, and their Doubler on. The sound is right in that case (the plain guitar, section 5.2) and the Mac says so; only the phone is silent about it. A player whose own mix is on one output, which is the case a band short of outputs will really meet, is told on both.

**3. The Mac's page and the Mixes tab (D7).** All of it is the message thread's: painting, the page's timer, mouse moves.

- **`amp::pageHost().hearing`** is set by `MainComponent` and cleared as it ends; unset, the page takes "two sides" and says nothing. It finds the amp's player by comparing pointers and asks the engine three questions. The page asks it three times for each look at whether to lay itself out again: three walks of the band, nothing.
- **The switch and Spread** are the two parameters set inside a gesture, as the Gate's are; the amp's own listener then tells the engine (section 15). Drawn only when the amp has both.
- **The Mixes tab:** `hearsDoublerPlain` walks the shown mix's channels on a paint and on a mouse move. A doubled pan reads "doubled", and one output wins over it in the read-out and now in the help too (`ChannelStrip::panLockedHelp`), as `docs/protocol.md` says for the phones ("`mono` wins").
- **The words** are the ux-designer's and the beginner-advocate's and were not judged here.

**4. In the tree and not committed while this was read.** `Source/AmpPage.cpp` and `.h`, `MainComponent.cpp`, `MixerPanel.cpp` and `.h`, `Tests/amp_page.py`, `Design/04`, `Design/07` and the glossary stand changed on top of `f28f9f7`: the one-output line made a button that opens the Mixes tab with Hears through open (`PageHost::openHearsThrough`), and the Mixes tab's line naming a free pair of outputs. **Not reviewed:** it is somebody's work in hand. Glanced at: the interface only, on the message thread. **It matters for the order of work:** `./deploy.sh` builds the tree as it stands. Whatever of this is meant to go must be committed, with `Tests/amp_page.py` run once on it, before the room; else the room checks one program and the deploy installs another.

**Before the deploy, in order.** **(Replaced 2026-12-13 by section 18: D8 and P7 no longer stand before the deploy, and six things stand in their place.)**

1. The work in hand of point 4 committed, or put aside.
2. D8 with P7, on the band's interface (sections 14 and 16, "For the room"; 5d section 15, "The band's room"; 5d 15b, once in Low Power Mode).
3. The phone's page drawn once in WebKit (5d section 15d, point 3). A test copy cannot be reached from a phone, so this is the only look at the page anyone gets before the band's phones.
4. qa-tester's round before a deploy (`CLAUDE.md`).
5. The owner's yes.

**After it, asked for:** D9 (point 2); one count for every amp of a run (5d section 15d, point 1); the phone's cards by `board` (5d 15d, point 3).

**Not checked.** How the Doubler sounds, and a real guitar (D8). The page on a phone or in a browser. The amp's page and the Mixes tab on screen: no picture was looked at by this review. The work in hand of point 4. Whether the beginner-advocate's last pass on the built page is done (the row D7 asks for it; the changes in hand look like its outcome). An Intel Mac.

### 18. The deploy before the room: decided (architect, 2026-12-13)

**Asked.** The owner is not at the interface and the UMC1820 is not on this Mac. May the tree be deployed, with the owner's yes, before D8 and P7? qa-tester ran P7's rig on the Mac's own output in their place (`f38d96b`).

**Verdict: yes.** D8 and P7 are put off to the band's next time at the interface and no longer stand before a deploy. Six things stand before it in their place (below). One of them is a number: **`bandRoom` is 22 from this deploy until P7, not 30.** Nothing that is built is held back, and the app is given no new words. Decided by reading; nothing was run.

**Why the room can wait.**

- **Neither check guards anything the band meets without choosing it.** The installed app was built on 2026-12-11 at 23:23, at about `9373a54`: before the built-in amp existed. Every player stays on the plugin they have, and Live Room chooses a plugin for nobody. The built-in amp comes with no amp sound (8a: players' own files first), so it is silent until a player adds a `.nam`; a board holds only the Boost until somebody adds a pedal file; the Doubler is off for every player.
- **Both ways of being wrong are mild, heard at once, and undone by the player.** Too much on the boards is late blocks: crackle, ended by taking a pedal off. A detector that misses struck notes leaves the second take at the distance it had, never a click (section 14), and the switch goes off. Nothing saved depends on either answer: the limit is one constant, and the detector's constants are in nothing stored (section 16).
- **For players who stay on their plugins the mix gives the bytes it gave** (`--test-mix`, its 27 lines, in every run of `Tests/mix_doubler.py`; section 15).
- **The computer's half of P7 has been measured on the band's own Mac** (qa-tester, `f38d96b`: the Mac's own output at 64 samples and 48 kHz, muted, on mains, ten minutes). Six made-up amps, every Doubler on, Transpose on three, Superior Drummer played, boards counted 26.58, 27.14 and 28.04 of 30, a scene every 4 s, footswitches, a file added and taken away every half minute. **0 late blocks, 0 device overruns; the slowest block 836 microseconds, 62.7 % of the block (an earlier run: 53 %); the average 33.4 %; 1.10 % of a block for each point of the count**, under the 1.5 of 5d section 15.

**What that run did not measure. P7 still must.**

| Not measured | What is known |
|---|---|
| The interface: its driver's timing, with its inputs and outputs open | The run had no input device at all. The work in a block is the same work on any device |
| A drummer who costs what a drummer costs | Superior Drummer was as it starts, no kit loaded: about 80 microseconds a block |
| Transpose on all six (5d section 15, point 3) | On three. Six searches falling in one piece were worked out at about 115 microseconds, 9 % of a block (5d 3.3); three is about half of that |
| The limit itself | The boards reached 28.04, not 30 |
| The Mac on battery in Low Power Mode (5d 15b) | Tried by nobody since P4b |
| Point 1 of 5d section 15, a file's figure repeating while the band plays | Not in the script. **Dropped from the room:** it was asked because the measurement was too quick (P4a put that right), and `Tests/amp_engine.py` holds one file measured five times to 1.1 at every run |

The band plays at 128 samples unless it has chosen otherwise (the app's first setting, `Engine.cpp`). A lump of a fixed length is half the share of a block there that it is at 64, so the run at 64 is the harder case of the two.

**`bandRoom`: 22 until P7. Why not 30.**

- **The rule gives 22.** 5d section 15, point 5: eight tenths of the highest count that passes. 0.8 times 28.04 is 22.4, taken down to 22. The two tenths are what pays for the table above. It is not under 21, so there is nothing for the owner to choose.
- **30 cannot come back from P7 as the rule stands.** For 30 a run has to pass at a count of 37.5. At 1.10 % a point that is some ten points on top of the stand-in's 62.7 %, over the 70 % mark (worked out, not measured). So 30 would be installed in the knowledge that P7 takes it down.
- **Down is the direction that costs a band something:** a board that fitted yesterday has a pedal passed by today. Up costs nothing. So the app starts low and P7 may raise it. **This trades room for pedals against safety on the interface, on the side of safety,** and no band is yet near either number.
- **What 22 holds:** six A2 amp sounds at Full with three two-size pedals each (20.5; 5d section 15). Not six players with three A1 Nano pedals each (28.9). An amp sound is never refused; only a pedal is. The band as it is has two players an amp is for.
- **The change (plugin-host).** `amp::Library::bandRoom` in `Source/Amp.h`, with its comment. The checks that write 30 read the limit from the copy as they begin and put that back: `Tests/amp_engine.py` ("the band's limit starts at 30"), `amp_band.py` (three places), `amp_page.py` (three), `phone_pedals.py`, `phone_page.py`. `amp_band.py`'s "six amp sounds and eighteen small pedals count under the band's limit" is printed and not checked, or made with two-size pedals. `Tests/umc_six_amps.py` already takes the limit it tries from `--room`. The limit is the message thread's alone (`Library::room`: "the audio thread never sees the count"), so nothing is to be reviewed for the audio thread; the architect reads the change.

**Before the deploy, in order. This replaces section 17's list.**

1. **`bandRoom` 22**, as above, and its checks run once by plugin-host.
2. **The tree stands still.** From 1 until `./deploy.sh` has run, nothing changes in `Source/`, `Assets/` or `CMakeLists.txt`. **Found while reading: two sets of pictures are built into the app from the working tree and are not in git.** 275 changed files under `Assets/stage/equipment` (the equipment room's version 3, rendered 2026-12-12 at 01:18; git holds version 2) and the whole of `Assets/amp` (98 files, 20 MB: the pictures of the amp's page), which git has never held. The checks ran on them and a deploy would install them, so the room and the app agree today; but a `git stash`, `checkout` or `clean` by any session would put the old room back under code that expects the new one and take the amp page's pictures away, and nothing would say so. **Either they are committed first (their size in a public repository is the owner's yes, as every picture set before them was), or they are left as they are and qa-tester writes `HEAD` and `git status --short | wc -l` at the top of the round's report and again just before the deploy.**
3. **The round, once, by qa-tester, on that tree: the list below, with `Tests/mixer_pan.py` moved onto a band of its own.** Every check passes, or the deploy waits.
4. **A way back.** `deploy.sh` removes `dist/Live Room.app` before it copies the new one. Before that, the app as installed is zipped into `backups/` (as `backups/2026-11-25-before-studio/app.zip` was). Copying out of `dist/` does not touch it; putting the old app back would, and is a yes of the owner's like any deploy. **Asked of the owner with the yes, and his to refuse:** the band's data folder zipped beside it as on 2026-12-02, or its settings files alone if the takes are to be left unread, or neither. Why this is asked: no check has opened the band's own band in this build (the last part of this section), and the first time the build meets the interface the band will be standing there.
5. **The owner's yes to `./deploy.sh`.** The Mac on mains and not in Low Power Mode if it can be (`pmset -g`, read only; said in the report either way): the reference of 5d 15b is timed four seconds after the start.
6. **Straight after, read only:** `GET /state` on 8750 shows every player of the band, each plugin loaded and none with an error; then the list of processes shows the installed app and nothing else. With the interface away the app will be on another device: said, not judged.

**At the band's next time at the interface: P7, then D8.** Thirty minutes with the band's Live Room quit, as `docs/room-check-d8-p7.md` says; best before the band adds pedals of its own, and nothing is forbidden if it comes after.

- **P7's script, before then (qa-tester):** Transpose on all six; the drummer with a kit of Superior Drummer's own library loaded and played (the preset the drum checks load); the report naming the device's inputs and outputs. Run at `--room 30` first. If it passes with the slowest block under 60 %, once more at `--room 36`.
- **`bandRoom` after P7** is eight tenths of the highest count that passed on the interface, and no more than 30 without a new decision. If that is under 22, it comes down, and the owner is told first which of the band's boards, if any, lose a pedal.
- **Low Power Mode** stays the optional third run (5d 15b).

**D8: three answers for qa-tester.**

1. **The buffer: 128 samples, the band's.** What the detector finds is the same at any buffer: the class works sample by sample and gives one print in pieces of 64, of 32, of 1 to 64 and of 1 (section 14). So the buffer is chosen for the ear, and the ear should hear what the band will hear at rehearsal. One amp at 128 also leaves no question about the computer in a check that is about the detector; 64 is P7's. If the band has set 64 in Audio settings, D8 is played at 64: the script cannot know, so the owner says. `Tests/umc_guitar_doubler.py` starts at 128 and prints which.
2. **A held chord is exactly 1 for each hold, and a bend is exactly 1. Not "4 to 6" and not "1 to 2".** Section 14: the count goes up "by about the notes struck and not at all in what is held". Five strikes are 5 and one strike is 1; the 6 and the 2 that the script lets pass are the very thing these two steps are there to catch, a new distance inside a held note. And the step as built cannot tell what it counted: between two holds the player either stops the strings, and a hand landing on ringing strings is a struck sound, or strikes over them, and a strum over ringing strings is what the detector may miss (section 16's table). **So each hold is read by itself:** strings still, Enter, one strike, ten seconds with no hand on the strings, Enter, and only then the strings are stopped. Expected 1. 0 is a strike out of quiet that was lost (the detector is surest of those: look at the input level first); 2 or more is an extra. The chord five times, the bend three times.
3. **An extra is reported, and one alone moves nothing.** One new distance in eighty seconds of held notes is one fade of 3 ms. The ratio is looked at again if two or more of the eight holds count an extra, or if the ear hears a held note move.

And three more things found in the script while reading it:

- **What the guitarist hears is not a guitar.** The script plays through a made-up amp sound (random numbers) and a made-up cab that is 43 ms of fading noise. The cab smears every struck note over more time than the Doubler's whole distance, so "did it sound right?" would be answered about that sound and not about the Doubler. **D8 is heard through the plainest thing the amp can play:** a made-up amp sound of one tap (`amp_models.one_tap`, what goes in comes out) with Cab off, so that the played guitar is on the left and its second take on the right and nothing else is in the way. qa-tester checks in the dry run that the amp takes that file as an amp sound. If the owner has an amp sound of his own with him, once more through it (`--sound <file>`).
- **Spread at 6 ms**, the value a player gets, not 8. The detector does not care; the ear is judging what the band will meet.
- **The muted riff at an easy pace, under about ten notes a second.** After each distance the detector waits 80 ms before it takes another (`waitMs`), by design; a faster riff loses notes to that and says nothing about how it listens.

**Nothing of the detector is moved in the room.** Its constants are in `Source/AmpDoubler.h`. The table and the notes come to the architect; a change is plugin-host's, with `Tests/amp_doubler.py`, and is read before it is built into anything. **The ear decides whether, the count says which way:** a step the ear said yes to moves nothing by its count alone.

**Section 17's list, where each point stands.**

1. *The work in hand committed or put aside.* Section 17's own (the page's line as a link, the free pair) is in: `19b1a29`. What is in hand now is the pictures of point 2 above.
2. *D8 with P7.* Put off by this section.
3. *The phone's page drawn once in WebKit.* **Done, and enough** (`41672f7`, `Tests/phone_page.py`, 54 checks, 25 pictures looked at by its builder). It walks everything 5d 15d point 3 asked for: My mix on a pair, on one output and with a doubled amp; a channel opened; the Levels lines with the Doubler off, on, on one output and for a player who hears the Main mix; the cards with two pedals of one name and one named Boost; a board changed while the page is open; a pedal at the limit, unreadable, and not on this computer; a narrow phone; and it fails on any error of the page. It runs once more in the round because the page it loads is the one the deploy installs. **Not covered, and accepted:** a real phone, the iOS wrapper, a phone's older WebKit, and a phone that held the old page across the restart (its `param` carries no `shape` and works as it did: 5d 15d).
4. *The round.* Below.
5. *The owner's yes.* Stands.

**Read for this decision, since section 17.**

- **`19b1a29` (the reviewer's last pass on D7) and `4952c52` (the phones' batch, with D9 built before the deploy and not after).** The message thread only. `Engine::hears` is read from `hearsTwoSides`, from `MainComponent`'s page host and from `Remote::describeBand`; it reads `mixIndex`, `mixOutput` and `mainOutput` where they are written. `freePairFor` walks the outputs and the band for each player ten times a second: nothing. `PageHost::openHearsThrough` is cleared as `MainComponent` ends and posts through a `SafePointer`. `docs/realtime-rules.md` 3.4 says so now. **D9 is done.**
- **`5b0cc59` (P4c, which 5d 15c asked the architect to read).** As asked: `beside` is the file's lowest window over the middle of the sixteen windows' own ratios; only a figure the reference was really timed at lowers this Mac's reference; the mark stays "3". All of it is the measuring thread's and the message thread's, nothing in `Impl`. Its bars were set from ten runs (0.861 to 1.113 and 0.840 to 1.084 seen), and no file fell out as far as the 0.55 of 15c. **P4c is done.**

**The round before the deploy (qa-tester).** Each once, one muted test copy at a time through `Tests/lr.py`, from `build-drums` built from the tree of point 2. Made-up bands only: nothing that begins with `lr.fresh_band()`. A check qa-tester can show to be about files that have not changed since `9373a54` (`git log 9373a54..HEAD -- <its files>` is empty) may be left out, and the report says so.

| Area | Run |
|---|---|
| The built-in amp | `amp_doubler.py --no-listen`, `amp_transpose.py`, `amp_engine.py`, `amp_cost.py`, `amp_band.py`, `amp_page.py` |
| The amp under the thread sanitizer, held, and for the heap | `amp_tsan.py`, `amp_hold.py`, `amp_heap.py` |
| The mix engine | `mix_doubler.py` (in it `--test-mix` and `--test-mix-doubler`); **and `mixer_pan.py` on a band of its own, which it does not have yet: required, see the last part** |
| The phones | `phone_pan.py`, `phone_pedals.py`, `phone_page.py` |
| The Studio | every `studio_*.py` (22), `track_kept_level.py`, `strip_forms.py`, `plugin_effects.py` |
| The engine under the thread sanitizer build (`build-studio-tsan` through `LIVEROOM_TEST_APP`), one check for each change on the audio thread since the installed app | `track_kept_level.py` (M1), `studio_take.py` (M2), `studio_held_note.py` (`de2042f`), `mix_doubler.py` (D4). If that build cannot run one of them, say so and what ran in its place |
| The band's kind of plugins on made-up bands: `Presets.cpp`, the engine's choice of plugin, `PlayerScreen` and `GearSidebar` changed | `plugin_edited.py`, `plugin_kept.py`, `plugin_page.py`, `plugin_screen.py`, `stage_fold.py` |
| The room's two scripts, after their changes above | `umc_six_amps.py --dry-run`, `umc_guitar_doubler.py --dry-run` |

Forty-eight runs and two dry runs. **Not in it:** a session of a made-up band written new for this (the Studio redo's round had one this afternoon; if it was kept as a script it runs once more, else `studio_take.py`, `amp_band.py` and `phone_pedals.py` stand for it); anything with sound; anything on the interface.

**The checks that copy the band's files: the gap does not hold up this deploy, but for one check. It is a gap, and it is said to the owner.**

- **What is not run.** About forty checks begin with `lr.fresh_band()`, which copies the band's `session.xml` and `levels.xml` (who plays what, their plugins' settings, their mixes: no sound and no take). Eleven of them were in the Studio redo's set: `mixer_pan`, `mixer_tab`, `mixer_shots`, `one_home`, `stage_tab`, `stage_shots`, `nested_folders`, `track_buses`, `track_colours`, `track_effects`, `track_effect_timing`. The drummer's checks are among the rest. Whether the owner's "made-up only" reaches these files is the owner's to say (section 15, asked for 3). Until he says, qa-tester is right not to run them, and no agent may decide otherwise.
- **What stands in for them.** The mix engine's levels, pans, mutes and limiters: `phone_pan.py` and `mix_doubler.py` on bands of their own, `--test-mix`, and `track_kept_level.py` for pans in the Main mix. The Studio's model: `studio_tracks.py`, `studio_song_model.py`, `studio_edits.py`, `track_kept_level.py`. The Stage with real plugins: `stage_fold.py`, `plugin_screen.py`. The drummer's own files (`DrumNotes`, `DrumNotesPanel`, `SuperiorState`) have not changed since the installed app.
- **One of them is required all the same: `Tests/mixer_pan.py`, on a band of its own, in the round.** It is the mix engine's own check (pan in the Main mix and in each player's mix, mute in a mix, each mix's limiter, the meter before the Main mix volume): what every player hears at every rehearsal. The mix engine has changed twice since it last ran: M1 (`ca3aa26`, whose own words are that its lines in `mixer_pan.py` were changed and "NOT run") and D4 (`93d28ab`). Both changes were reviewed and the checks above stand in for most of it, but the one check written for the thing the band hears has not seen either. **qa-tester moves it onto `lr.own_band()`, as `phone_pan.py` was moved at D6, and runs it once.** If it turns out to need something only the band's own session has, qa-tester says what, and the architect decides again before the deploy.
- **What nothing stands in for, and is accepted.** **The Mixes tab and the Stage tab as wholes** (`mixer_tab`, `mixer_shots`, `stage_tab`, `stage_shots`, `one_home`): last run by their builders at step S of the Studio redo (`de6fb71`, 2026-12-13 at 13:37; `stage_tab` and `mixer_tab` each failed one old check about the View menu, which `9051c6c` changed and did not run again). Since then `MixerPanel` has changed by 72 lines and `MainComponent` by 89, for D7 and the amp's page; both were read (section 17 and above) and `Tests/amp_page.py` drives the Mixes tab's line and menu. **And the band's own band opened by this build:** no made-up band has its players, its plugins' settings and its scenes.
- **Why that much is acceptable once.** What is left untested is on the message thread and is seen, not heard: a wrong strip or a wrong line, not a click. The way back of point 4 and the look of point 6 are there for the band's own band.
- **Asked of the owner, once, with the yes:** may the checks copy the band's settings file (no recordings)? If yes, the eleven run before the deploy as they are. If no, or no answer, the deploy does not wait for the other ten.
- **Asked of qa-tester after the deploy, whatever the answer:** `mixer_tab` and `stage_tab` onto a made-up band first (as `bf00ca3` and `1cb2a02` did for the Studio's), then the rest. A round before a deploy should not go on resting on a question nobody has answered.

**Not checked.** Nothing was run and no test copy was started. The interface, a real guitar, Low Power Mode, an Intel Mac. Whether the Studio redo's round this afternoon ran on the tree as it stands (taken from the coordinator's word: sanitizer clean, hold and heap passed). Which commit the installed app was built from, beyond its date and what is in its bundle (the two rooms' pictures, no amp page). `Tests/umc_common.py`, `umc_six_amps.py` and `umc_guitar_doubler.py` were read whole; `Tests/phone_page.py` by its head and its commit; the other checks named in the round by their names and first lines. `docs/redesign-status.md` still says nothing of the redesign is installed: it is behind, and was not changed here.

## 6. Risks

| Risk | What we do about it |
|---|---|
| **No starter sounds with clean permission in time** | Adding one's own sound files ships with the page (Phase 5), so the band can play through it with sounds a player fetched for their own use. The app can ship with the amp and a short honest list rather than wait |
| Six amps do not fit at 64 samples with the drums | Phase 0 answers before anything else is built. Lite for the whole band is the fallback |
| Core changes under us | Pinned version, one wrapper class, an update is a task with its tests |
| A sound file that misbehaves (too heavy, wrong rate, bad numbers) | Checked on arrival, off the audio thread; refused in one plain sentence; the output guard in the amp |
| Pictures grow the repository (the pack is already 531 MB) | The budget in 4.2, approved before the files are added |
| The page is judged against Neural DSP's and looks plain | The stage-artist's renders are the page's substance; the owner sees the design and the pictures before the build (Phases 3 and 4) |
| Our gate, boost and tone controls sound poor | They are small and standard; qa-tester and the owner listen in Phase 5. The amp sound itself, the part that matters, is NAM's |

## 7. What the owner has to approve, in one list

1. Downloading NeuralAmpModelerCore v0.6.2 (MIT) and Eigen (MPL-2.0) into `third_party/`. Nothing is installed on the Mac outside the project.
2. If we capture our own sounds: installing the NAM trainer (Python, with a large machine-learning library) or doing the training elsewhere.
3. Every sound file that goes into `Assets/amps`, with its written licence or permission.
4. Any message to a capture author or to TONE3000 (the owner sends these).
5. The design and the amp's name.
6. The pictures and their size in git.
7. Sound from a test copy on the band's interface for the last measurements.
8. Each `./deploy.sh`.

## 8. Open questions for the owner

1. **Where do the starter sounds come from?** Does the band, or anyone it knows, have real amps and cabs we may capture (and a load box)? Or do we write to capture authors for permission? Or both? Until this is answered, the first release has the amp, the page and "add your own", and a starter list as long as the permissions we hold.
2. **Is it right that players add their own sound files from the first release?** It is what frees the band from waiting on question 1. Files a player downloads for their own use stay in the band's data folder.
3. **The name.** "Live Room Amp" is a working name.
4. **Delay and reverb:** acceptable to leave for a later phase, or wanted in the first release? They are the one thing a Neural DSP plugin gives a clean or lead sound that this amp will not at first.
5. **Lite for everyone if Full does not fit:** agreed as the rule, with no quality control shown to players?
6. **Picture budget:** 25 MB for the rooms and 12 MB for the page, with heads and cabs rendered as separate pieces. Enough, or should every head-and-cab pair be rendered whole (about 40 MB)?
7. **How many looks:** a head for every amp (six), or fewer heads with the sounds as channels of the same head?
8. **Should a new guitar or bass player be given this amp by default?** Today Live Room never chooses a plugin for anyone (T7). This one is always installed, so it could be the first one offered, or simply first in the list. Recommended: first in the list, still chosen by the player.
9. **Device rates other than 48 kHz:** is "works, a few milliseconds slower, and says so" acceptable, or should the amp simply ask for 48 kHz?

## 8a. The owner's answers (2026-12-12)

- **Downloads: yes.** NeuralAmpModelerCore (pinned) and Eigen may be downloaded into `third_party/` (git-ignored) for phase 0 and the engine.
- **Sounds: players' own files first.** The first release lets a player add their own `.nam` and `.wav` files, kept in their data folder, never in the repository. The bundled starter set is decided later.
- **Delay and reverb: a later phase.**
- **The built-in amp is listed first** for a new guitar or bass player, still the player's choice.
- Still open: the name, Lite-for-everyone, the picture budget, heads per amp, other sample rates (questions 3, 5, 6, 7, 9).

## 9. Sources, and what was and was not checked

Read on 2026-12-11 and 12:

- NeuralAmpModelerCore, github.com/sdatkinson/NeuralAmpModelerCore: MIT on the repository page; Eigen and AudioDSPTools as submodules (`.gitmodules`); releases to v0.6.2 (A2 support from v0.5.0, its fast path from v0.5.1, allocations removed from the real-time path in v0.3.0 and v0.6.0, LSTM real-time fix and file validation in v0.6.0); `NAM/dsp.h` ("Reset() may allocate and must be called outside real-time audio processing"; prewarm "should not be called during real-time audio processing"; `GetExpectedSampleRate`, loudness and level fields); the README's alignment warning.
- NeuralAmpModelerPlugin, github.com/sdatkinson/NeuralAmpModelerPlugin: MIT; VST3 and Audio Unit; built on iPlug2; its parameter list and its staging code in `NeuralAmpModeler.h/.cpp` (the model and cab are file paths in its state; a try-lock in the audio block; the retired model is destroyed when that function returns).
- AudioDSPTools, github.com/sdatkinson/AudioDSPTools: MIT.
- TONE3000: tone3000.com/terms (ownership, no bundling or redistribution, no bulk download), tone3000.com/policy (what may be shared, titles), tone3000.com/guides/nam-a2-the-complete-guide (A2, its sizes and the speed figures, MIT), tone3000.com/blog/understanding-nam-types (Standard, Lite, Feather, Nano in words). tonehunt.org answers with a redirect to tone3000.com.
- github.com/pelennor2170/NAM_models: GPL-3, file names.
- Slimmable NAM, arxiv.org/abs/2511.07470: no cost figures in the text.

Not checked, and said so where used:

- **No CPU figure is ours.** The makers' figures do not say which M-series Mac or how many cores. Phase 0 replaces them.
- Eigen's licence was not re-read on this pass, and whether Core carries nlohmann/json in its own tree; both are settled by reading the licence files when the code arrives.
- The exact size of `.nam` files, A2 ones especially.
- What "T3K" on a TONE3000 tone's page permits. The site's terms above are stricter than any reading of it we could rely on.
- The licence of each free cab pack: only that no search turned up one that plainly allows redistribution.
- That `juce::dsp::Convolution` never allocates on the audio thread when a response is changed: expected from its design, to be confirmed in the sanitizer builds.
- Whether Core's "variable sample rate support" lets a 48 kHz model run at another rate without a resampler.
- The licence the band's Neural DSP plugins come with, as to capturing them. The plan does not depend on it: it does not capture them.

## 10. Parametric captures: a trial (audio-engine, 2026-12-21)

The owner asked whether the built-in amp can play a capture in which one model covers every setting of the amp's own knobs, and said "Start the trial" (2026-12-21). **Nothing is built into the app and no product code was changed.** A program of its own was built against `third_party/NeuralAmpModelerCore` (v0.6.2) and Eigen as they are, with no Live Room, no audio device and no sound. It is in the scratch folder of the session that ran it, which a restart may clear (`/private/tmp/claude-501/s/031819990123/scratchpad/parametric/`: `trial` the program and its scripts, `src` the downloads, `results` the figures, `listen` the listening files); a build puts what is worth keeping into `Tests/`.

**The format** is ParametricWaveNet, github.com/jojopas/parametric-nam: MIT ("Copyright (c) 2026 Murphy Research, LLC"), one maker's and new (its `SPEC.md` is at version 1.1, dated 2026-11-22). A file is an ordinary NAM WaveNet whose conditioning is widened from the audio alone to the audio and up to 8 knob rows, each 0 to 1; `config.knobs` names them. An optional `knob_scale` also multiplies each layer by the knobs. Fetched at commit `c84acdb6e045e279df565a29cd593d462c89823b` (2026-12-09), and nothing else: `LICENSE`, `NOTICE.md`, `SPEC.md`, `cpp/ParametricWaveNet.h` and `.cpp` (its reference loader), `configs/model_wide.json`, `fixtures/`, `parametric_nam/format.py`. The C++ was read before it was compiled: no file, network or system call in it. Nothing was installed.

**This Mac while it ran:** 5a's Mac (Apple M5), on battery, in Low Power Mode, the whole time. Everything timed here is therefore nearly twice what the Mac gives unslowed: the two reference shapes of `Amp.cpp` took 21.0 and 30.8 microseconds a piece where its note says about 10 and 17 (1.92 times), and A2 Full took 64 where 5a has 35 to 37 (about 1.75 times). Both figures are given below: as timed, and "counted", which is the timed figure divided by 1.92 and by 1.75, as `countedOf` would count it. Timed runs were made while no test copy was alive, but for one repeat (it agreed with the first run to half a percent). **The cost wants measuring once more with the Mac plugged in and Low Power Mode off.**

### 1. Does it play what the file says

- **The reference loader compiles and runs against v0.6.2 unchanged.** It subclasses `nam::wavenet::WaveNet` and overrides `_get_condition_dim` and `_set_condition_array`, both of which v0.6.2 has as protected virtual hooks. It does not go through `nam::get_dsp`: the file is read and handed to its own `fromJson`.
- **The file's own null test** (`panama_demo.nam` on `panama_demo_in.wav` with knobs 0.5, 0.2, 0.5, 0.7, 0.5, 0.8, against `panama_demo_out.wav`, one second, loaded as `loadNam` loads: sized for 64, warmed, pieces of 64 and of every length from 1 to 64): with the exact tanh the largest difference is 2.8e-7 (-131 dBFS) and the RMS difference 5.0e-8, 125 dB below the signal. **With the fast tanh the amp switches on** (`enable_fast_tanh`, as for every amp sound of the older kind) the largest is 8.7e-4 (-61 dBFS) and the RMS 1.7e-4, 54 dB below the signal: that is the fast tanh, not the loader. Not warmed, the first samples differ by up to 0.10: the file's reference starts from a model at rest.
- `widened_zero.nam` against `plain.nam`, at three knob settings: **the same samples, bit for bit.** `widened_rand.nam` differs from `plain.nam`, as it should.
- **Against the SPEC's own arithmetic:** a plain WaveNet worked out from a parametric file at one knob setting ("Plain files" in `SPEC.md`; written here from its words, not with the repo's script) and played by Core alone gives what the loader gives, to 7.5e-8 for `widened_rand.nam` and 2.9e-7 for the demo. **No fixture has a `knob_scale`**, so one was made up and added to two of them: the loader's folding and the SPEC's formula agree to 2.6e-7.
- A class of our own on the same two hooks (about forty lines, in the trial's program) gives the same figures as the reference loader in each of these, but those with `knob_scale`, which it does not do.

### 2. What it costs

The demo is small (16 and 8 channels: A1 Standard's size), so files were made with random weights in the shape of `configs/model_wide.json` (32 and 16 channels, twice A1 Standard's width; about 56 000 weights), with 4, 6 and 8 knobs. Measured as 5a measures: pieces of 64 at 48 kHz, the median piece of the quietest of five one-second runs, flat out on one thread, A2 Full and A1 Standard in the same program. A piece lasts 1333 microseconds.

| | One, as timed | One, counted | Six, as timed | Six, counted |
|---|---|---|---|---|
| A2 Full | 64 us, 4.8 % | 2.5 to 2.8 % | 388 us, 29 % | 15 to 17 % |
| A1 Standard | 73 us, 5.5 % | 2.9 to 3.1 % | 446 us, 33 % | 17 to 19 % |
| The demo (A1 Standard's size, 6 knobs) | 78 us, 5.8 % | 3.0 to 3.3 % | 476 us, 36 % | 19 to 20 % |
| Wide, no knobs | 193 us, 14.5 % | 7.5 to 8.3 % | 1160 us, 87 % | 45 to 50 % |
| **Wide, 4 knobs** | 196 us, 14.7 % | **7.7 to 8.4 %** | 1186 us, 89 % | **46 to 51 %** |
| **Wide, 6 knobs** | 199 us, 15.0 % | **7.8 to 8.5 %** | 1205 us, 90 % | **47 to 52 %** |
| **Wide, 8 knobs** | 201 us, 15.1 % | **7.9 to 8.6 %** | 1215 us, 91 % | **47 to 52 %** |

- **One wide amp passes the 12 % limit** as the app counts it (about 8 %). As timed on this slowed Mac it read 15 %, which is over; `countedOf` exists for exactly that.
- **Six do not fit.** One wide amp is three A2 Full amps (3.0 to 3.1 times) and 2.7 times A1 Standard, whatever the Mac's state. Six would take about half of the block before the cabs, Superior Drummer and the mixes, where six A2 Full take a sixth. Against the band's room (`bandRoom`, 22 until P7): **two wide amps and one A2 fit (18 to 20); three wide amps do not.**
- **The knobs cost next to nothing:** 6 knobs add 6 to 7 % to A1 Standard's size, 8 knobs 4 % to the wide shape.
- **The largest that stays under 12 %** (two layer arrays of ten, 6 knobs, counted): 36 and 18 channels (9.5 to 10.4 %). 40 and 20 is at the bar (11.0 to 12.1 %). 48 and 24 is over (14.5 to 15.9 %; 5a refused that width at 14 to 24 %). 28 and 14 is 6.8 to 7.5 %, 24 and 12 is 5.2 to 5.7 %.
- **Paced as a device paces it** (the audio thread's scheduling, as timed, slowed): six A2 Full took a median of 915 us with 11 pieces of 1500 over the block's time, six A1 Standard 950 us with 37 over; six wide took 1183 to 1236 us, nine tenths of the block, with 9 to 774 over. On a slowed Mac this harness runs late even with what the band plays today, so it settles nothing by itself; it agrees with the flat-out figures that six wide leave no room.

### 3. Turning a knob while playing

One knob of the demo moved at a time, the others at 0.5, under a 220 Hz tone, a made-up guitar and silence. The figure is the largest step from one sample to the next around the move, against the largest step of the same sound with the knob still (the amp holds its own parameters to 1.2 times; 2 is the coarse guard).

| How the knob moves | Tone | Made-up guitar | In silence, against the tone's level |
|---|---|---|---|
| **Set at once** (all the reference loader does: `setKnob` is heard whole in the next `process`) | up to 6.9 times | up to 6.8 times | a step 6 dB under the tone's level |
| A new value for each piece of 64, along 30 ms | up to 1.43 | up to 1.33 | steps 17 dB under, one each piece: a buzz |
| The same along 100 ms | up to 1.11 | up to 1.02 | 27 dB under |
| **Glided from sample to sample along 30 ms** (the class of our own: the knob's row is a line, not a constant) | **up to 1.08** | **up to 1.04** | **42 dB under** |
| The same along 100 ms | up to 1.02 | up to 1.00 | 52 dB under |

- **Set at once is a click**, and under silence a thump, on every knob that does much. The model's rest moves by less than 0.001 with a knob; the thump is the whole network being pushed at once.
- **Gliding is free.** The rows are written for every sample anyway. A file without `knob_scale` costs the same with a knob moving as with it still (201.8 against 201.9 us, the wide shape).
- **`knob_scale`'s folding** runs inside `process()`, so on the audio thread, in the first piece after a knob has moved: every scaled weight is worked out again from a kept copy and all of the model's weights are written back into Core's matrices. **It does not touch the heap** (0 calls with a knob moved before every one of 3000 pieces), takes no lock and is bounded by the size of the file. **It costs 48 to 49 us for the wide shape as timed (3.6 to 3.7 % of a block; about 2 % counted) and 13 us for the demo's size, in every piece in which a knob moved**; the worst single piece was 677 us on the slowed Mac. It cannot be glided: the knobs are in the weights, so a move is a step each piece (up to 1.43 times at 30 ms, with the made-up scale). By the rules it is allowed (rule 1, 2, 6); it is a lump of the Transposer's kind, larger, and six amps' folds can fall in one piece.
- **A knob given something that is not a number** is kept as it is by the reference loader (`std::clamp` passes it) and every sample out is then not a number until the knob is put right; out-of-range values are held to 0 and 1.

### 4. The heap

Counted as `Tests/amp_heap.cpp` counts (`malloc_logger`, on the thread inside `process()`, from the first piece after `Reset (48000, 64)` with warming and four pieces of silence; 3000 pieces of 64, 3000 of every length from 1 to 64, half of each with a knob given another value before every piece): **0** for the demo, both widened fixtures, the wide shape with 4, 6 and 8 knobs, and the files with a made-up `knob_scale`, with the reference loader and with the class of our own. The counter was checked on a ConvNet: 22 in the first piece, 137 898 in all. Under the address and undefined-behaviour sanitizers the null test, the files against files, the folding, the moves and the heap run report nothing.

### 5. The listening files, and what the demo is

In `parametric/listen` of the scratch folder, written and never played: the demo on a made-up guitar phrase (plucked strings by arithmetic, three seconds), each knob at 0, 25, 50, 75 and 100 % with the others at 50 %, one file a knob; the defaults and the fixture's own setting; every knob in turn glided from 0 to 100 % while playing. Each twice: as the model gives it, and through three plain filters made up to take the fizz off (**not a cab**: the repository has no cab's sound of our own, only pictures). Positions are evened in loudness, none turned up more than 12 dB beyond the loudest; the highest peak is -3.5 dBFS.

**What the demo is, said plainly.** `NOTICE.md`: "converted from PANAMA's demo checkpoint" (PANAMA is ETH Zurich's training method). It is a trained model and it behaves like an amp. Measured: K0 and K4 each take the level from next to nothing to heavy overdrive (60 dB of travel), K1 moves the bass, K2 the middle, K3 the treble, K5 the top; it rolls off above 5 kHz as a speaker does. **But it names no amp, its knobs are called K0 to K5, it has no loudness figure and no input level, and it is one demonstration of a research method.** It shows that knobs in a model behave like knobs. It is not fit to judge how good a parametric capture of a real amp sounds, and no other file of the format was looked for.

### The ruling: go, with limits

The engine can play these files. The loader's two hooks are in the Core we pin, the file's own null test passes, nothing touches the heap, and a knob can be turned without a click. The limits:

1. **Size.** A capture of the demo's size costs what A1 Standard costs, and six fit as six of those do. The wide shape is three A2 Full amps each: one passes the 12 % bar, two fit the band's room, six do not. Today "amp sounds are always played, never refused" (5d 3.3); with files of this weight that rule needs the architect again.
2. **Never the reference loader's way of moving a knob.** Our own class, gliding each knob over 30 ms.
3. **No `knob_scale` at first.** The SPEC lets a host refuse a file that has it. No trained file with one was found to hear or to measure, the folding is a lump on the audio thread and cannot be glided.
4. **There is nothing to play yet** but one anonymous demo. Where players would get such captures was not looked into.

### What a build would need

- **The loader:** a class of our own in `Amp.cpp` on Core's two hooks (the trial's `Ramped` is the sketch), reached from `loadNamWith` before `get_dsp` for "ParametricWaveNet" (and "CoroParametricWaveNet", the name older files carry). It checks what the SPEC's "Constraints" list, refuses `knob_scale`, holds each knob to 0 to 1 and makes what is not a number the knob's default. Knob targets are atomics read once a piece; the gliding is the audio thread's own. The knobs are set before the model is warmed on the loader thread, so it comes in at rest at its own settings. `kindPlaysLive` gains the name only with `Tests/amp_heap.py` running made-up files of 1 and 8 knobs; the null tests of part 1 go into `Tests/` (they need no downloaded file but the demo's three, MIT). If any of the repository's code or fixtures enters ours, its notice goes into `Assets/software_credits.json`. **When Core's pin moves, all of it runs again:** the hooks are Core's protected members, not a promise.
- **Count the weights before building.** Found on the way: Core v0.6.2 reads past the end of the weights of a WaveNet file that holds too few (`Conv1D::set_weights_`, seen under the address sanitizer). **This is so today for a plain file of the older kind loaded as `loadNam` loads it**, not only for parametric ones; A2's fast path refuses such a file properly. For the architect.
  - **Done (2026-12-21, the owner: "Yes, fix it").** `checkWeights` in `Source/Amp.cpp` counts every model in a file, nested ones included, from Core's own parsed settings, before `get_dsp` builds anything, and refuses a file that does not hold exactly that many ("unreadable: weights: ..."), or whose sizes cannot be (a dilation below 1, more channels taken than fed, groups that do not divide, sizes above 65536, a size-holding WaveNet with a FiLM of groups other than 1). The kind check now comes before building too: **ConvNet also read past the end** (its `_verify_weights` is empty) before it was refused. No new words are shown: the damaged-file sentence. Proved outside the app under the address and undefined-behaviour sanitizers (242 files: HEAD faulted on 112, the patched order on none; every good file still loads); in the app, `Tests/amp_weights.py` (220 files) and `amp_wide_path` pass; `amp_engine` not run (Low Power Mode). Left in Core: a Linear of 0 taps loads, a container's own weights are ignored, a huge dilation loads.
- **The file's knobs in place of Gain, Bass, Middle, Treble, Presence.** A plugin's parameters are fixed when it is made, so: eight parameters `knob1` to `knob8`, 0 to 1, named by the file that is loaded (`name`, `default`, and `labels` for a switch). With such a sound chosen the page draws the file's knobs where ours are and ours rest (Gain multiplying by exactly 1, the tone controls flat, as with no knob turned today); Input level, the gate, the pedals, the cab, Volume and Output level stay. Never both sets at once. A change of amp sound follows the pedal board's rule (`readBoard`, `docs/realtime-rules.md` 3.4): the new file's knob values are never heard on the old model. ux-designer and beginner-advocate before plugin-host.
- **Settings, presets, scenes:** `<LiveRoomAmp>` gains the knob values, written only with a parametric sound, with fixed figures. They belong to that sound (its fingerprint): on another sound they mean nothing. A value that is missing is the file's own default, which the settings alone do not know: the four conditions of `docs/realtime-rules.md` 3.4 for "left out means the starting value" are answered again for these.
- **Phones:** the eight are ordinary parameters, so `param` works as it is; `/params` names them from the loaded file and leaves out the ones it has not, and a phone reads `/params` again after `ampSound`. `docs/protocol.md`, companion-sync, mobile-app.
- **Levels:** a file's `input_level_dbu` is kept with the sound and still not acted on (3.1: no calibration settings); with a gain knob in the model it matters more than for a snapshot, since "gain at 5" is only the amp's 5 at the level the capture was made at. The demo has none, and no `loudness` either: such a file is not evened to -18 dB, and no one figure could even a sound whose own knobs move it by 60 dB. Volume does it by hand.
- **Measured again before anyone relies on it:** the cost plugged in with Low Power Mode off, and two wide amps at 64 samples on the band's interface with Superior Drummer (P7's measurement).

### Not checked

- Any trained file but the one demo; any file with a real `knob_scale`; any file with stepped knobs (`labels`), a `panel`, a loudness or an input level. Whether such captures can be had anywhere.
- By ear: nothing was played. The owner has the files.
- An unslowed Mac, the running engine, the band's interface, 64 samples with Superior Drummer, Windows (the heap count there is the open question of `docs/realtime-rules.md` 9.3 for every kind).
- The thread sanitizer: the trial is one thread. A knob set from another thread while the audio thread reads it was read (atomics in the reference loader), not run.
- Rates other than 48 kHz, the swap to and from a parametric sound, and everything in "What a build would need": none of it is built.
- The repository's README, its trainer and its other scripts: not fetched.
