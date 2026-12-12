# Amps of our own: the plan for Neural Amp Modeler

Written by the architect on 2026-12-12 for the owner's request: "I want to figure out how to get Neural Amp Modeler support in here so we aren't reliant on only paid plugins. I do not like the NAM interface so we need to find a way to revamp that in some fashion to make it more similar to the Neural DSP interface. We will likely need to get some generic amp heads and cabs to be used with NAM since the interface does not show when like Neural DSP does. This is the next big push for the stage portion of this app."

Nothing here is built. Nothing was downloaded or installed to write it: the code and docs were read, and public web pages were read (section 9 lists them, and what was not checked). Where a number comes from somebody else's page and not from our own measurement, it says so.

Working name used below: **Live Room Amp**. The name is the owner's to choose (section 8).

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
- **No pedal as a second NAM model yet.** A captured overdrive before the amp is a second model for that player and doubles their cost. Later, if Phase 0's numbers allow.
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
| **8. Later, each its own decision** | Delay and reverb pedals after the cab (our own processing). A pedal as a second amp sound. The amp as a Studio track effect, to play a dry track through another amp (studio-features). A graphic equaliser page | as named | Each |

**Phases 0 and 1 are built (2026-12-12): section 5a.**

**Transpose (a pitch shifter before the amp, the owner's request of 2026-12-12) is planned and not built: section 5c.**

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

## 5c. Transpose (planned by the architect, 2026-12-12; not built)

The owner asked for a Transpose control on Neural Amp Modeler, like Neural DSP's: the guitar's pitch moved by whole semitones before the amp, so a player can play songs in drop tunings without retuning. The owner said "Yes, build it" to a pitch shifter of our own: in the time domain, short windows, no third-party library, nothing downloaded. plugin-host builds from this section. Nothing in it is built.

**What the numbers below are.** The method was written out in plain Python and run on made-up signals (sines, plucked strings made by Karplus-Strong, power chords of three of them, a riff of eight muted hits a second): `docs/transpose-design-check.py`, no audio, nothing of the app. Every figure marked "design check" comes from it. It is not the C++, it has not met a real guitar, and nobody has listened to it. `Tests/amp_transpose.py` replaces it.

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
- **Bounded work.** Each sample: one write, one or two cubic reads, a few additions. A search: at most 300 jumps of 96 thinned samples and 9 of 384, about 35 000 multiply-adds, at most once in a piece. In the worst case (-12 on a sound with no repeat) a search every 96 samples.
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
