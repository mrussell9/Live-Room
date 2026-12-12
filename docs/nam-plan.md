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
- MIT and MPL-2.0 sit happily beside whichever JUCE licence the app is under. The repository has no licence file of its own today; that is outside this plan.

### 2.3 How it fits the engine: a plugin like any other

Live Room already treats a player's sound as "a `PluginDescription`, a node in the graph, and a block of settings". The built-in amp is given the same three things, so nearly everything built for plugins works unchanged.

- **A third plugin format, inside the app.** `amp::Format`, a JUCE `AudioPluginFormat` of our own named "Live Room", added to `Engine::formatManager`. It offers one plugin, Live Room Amp, whose description is put into `knownPlugins` at launch (nothing is scanned). `Engine::assignPlugin` then loads it through `createPluginInstanceAsync` like any VST3.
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

### 2.7 Latency

- **None added at 48 kHz.** The model looks only backwards. The cab adds none. The amp reports 0 samples, so `Take::shift` and the click's delay are untouched.
- **At any other device rate** the model, made for 48 kHz, must be resampled, and that costs a few milliseconds. First release: the amp resamples, reports that delay honestly through `getLatencySamples`, and Gear says once, in grey, "Live Room's amps are quickest at 48 kHz." The band runs at 48 kHz (read from the installed app's `audio.xml`), so this is the rare case. Core added "variable sample rate support" in v0.6.0; plugin-host finds out in Phase 0 whether that removes the need.
- Remember the standing warning in `docs/realtime-rules.md` section 5: one player's delayed plugin delays everybody's live sound. An amp with no delay is a gain for the whole band.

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

Docs when built, not before: `docs/architecture.md` section 6 (the built-in format, the state, the files), `docs/realtime-rules.md` sections 1 and 3 (the amp's block, the loader thread, the three slots), `docs/protocol.md` (the new fields and commands), `docs/glossary.md` (the words).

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
