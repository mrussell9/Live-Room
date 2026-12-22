# Import a song and separate its instruments (stem split): plan

Plan only, written 2026-12-21 from the code at `aab2b92` (branch `devel`). Nothing is built in Live Room. The trial (section 10b) was run outside the repo on 2026-12-21; the rest of the figures are estimates or sources' measurements. Every time, size and memory figure is a source's measurement (linked in the appendices) or an estimate, and says which.

The owner, 2026-12-21: "In the studio, I want to be able to import a song and have it split into the individual stems so that they can be used as backing tracks." Then, after questions: "let's put this in an "Experimental" section in the studio".

Who did what (the team routing in `.claude/CLAUDE.md`): product-researcher (how other programs do it: `docs/competitive-research.md` section C), three research passes on separation models, music analysis and drum charts (appendices D to F), the architect (appendix A), the ux-designer (appendix B), the beginner-advocate (section 7, applied). Building waits for the owner's yes.

## 1. The owner's answers (binding)

Given 2026-12-21 in the planning session:

| Question | Answer |
|---|---|
| What for | All four: rehearse along, record over it, learn a part, remix or sample |
| Which parts | "All of them. The song split into its components that it was made of in the original recording. As close to the master as we think we can get" |
| Quality or speed | Best quality. A few minutes for a 4-minute song is fine, running in the background |
| Licences | Best quality for personal use: weights whose licence is non-commercial or unclear are allowed, as an optional download that never goes into a release |
| Band takes | The backing is kept apart: never in what a band take records. In exports by default, with a tick box to leave it out |
| Muting | Each player's own part is left out of their own headphones automatically, changeable on their phone |
| Where it goes | Asked at import: a new song, or the open song |
| Extras | Tempo and bars from the song; slow down without changing pitch; change key; chords and notes; drum charts following Drumeo's charting |
| Order | Separate and tempo first, then speed and key, then charts and chords |
| Charts read where | The drummer's phone, the Studio, print / PDF; editable first (a MIDI drum track, then notation) |
| Speed and key | For rehearsing only, never while recording |
| Labelling | All of it in an "Experimental" section of the Studio |

## 2. What exists today, and what is missing

Read in the code (nothing run):

- **No import.** The Studio cannot bring in a file from outside a song. `Arrange::songFiles` lists only `*.wav;*.aif;*.aiff` already in the song's `media/` folder, and `Arrange::placeFile` refuses anything else. There is no File > Import and no file drop on the Studio. `Design/05-studio.md` lists import as left out.
- **Playback could read the files.** `studio::Source` (`Timeline.cpp`) opens any format JUCE has registered (on a Mac that includes mp3 and m4a through CoreAudio) and resamples while loading with a 4-point curve, which the code itself calls "not a mastering-grade conversion". Only the first two channels play. A song whose rate differs from the device's is not played at all (`rateMatches`).
- **One tempo per song.** `bpm` and `beatsPerBar` on the project, no tempo map, no bar-1 offset. The click counts beats by adding the tempo every sample (`MasterProcessor`).
- **Headphones get all Studio audio as one channel.** Slot 23 ("Song" in a player's mix) is one level and one mute per listener for everything the Studio plays. No player can leave out one track. The phone cannot reach even that slot (`docs/protocol.md`).
- **Band takes already leave the Studio's playback out.** Takes are tapped before any mix, so a backing song is never in them. Two leaks: the old direct recorder's `Mix.wav` taps the Main mix, and a microphone hears whatever the room's speakers play.
- **Exports include everything the Main mix plays.** No way to leave a group of tracks out yet.
- **Track inputs** (`docs/track-inputs-plan.md`) were just built: tracks with no player. An imported song is also a track with no player.
- **No second program.** Live Room starts no other process today.

## 3. How to separate a song: the comparison

Full tables, sources and figures: appendix D. Quality is the separation figure (SDR, dB; higher is cleaner) on MVSep's 100-song set unless said.

| Option | Parts | Quality | Code licence | Weights licence | Run from C++ |
|---|---|---|---|---|---|
| **Demucs v4** (htdemucs, _ft, _6s) | 4 or 6 | Drums 10.9, bass 11.8, vocals 8.2; piano "not working great" | MIT | **Research only**: the author, "The model weights are not covered by the MIT license, and are provided only for scientific purposes" (facebookresearch/demucs issue 327; read 2026-12-21). Repository archived 2025 | ggml port (demucs.cpp), ONNX exports exist |
| **BS-RoFormer SW** | 6: vocals, drums, bass, guitar, piano, other | Drums 14.1, bass 14.6, vocals 11.3, guitar 9.1, piano 7.8: the best public 6-part model | MIT | **Unclear**: the original uploader is gone and no licence grant is found; mirrors say MIT or "unknown" | ONNX export exists (701 MB fp32) |
| **Mel-Band RoFormer, Kim** (vocals) | vocals / rest | Vocals 11.0 | MIT | **MIT** (model card, checked 2026-12-21) | Converted once to ONNX |
| **Karaoke, becruily + frazer** (lead / backing vocals) | lead / backing | Lead 10.1 | MIT | **Non-commercial** (the author's word) | Converted once |
| **MDX23C DrumSep** | kick, snare, toms, hi-hat, ride, crash | Kick 18.3, snare 13.6, toms 13.3, hi-hat 6.7, ride 5.4, crash 7.6 | MIT | **Unclear**; only on a mirror now | Converted once |
| **SC-Former Small** | 4 | Drums 11.3, bass 12.0, vocals 9.2 | MIT | **MIT** (release page); trained on research-only data sets, which is an open question for every model | Converted once |
| **UVR karaoke** (KARA_2) | lead / backing | Lead 8.3, backing 4.5 | MIT | MIT with credit | ONNX already |
| Spleeter, Open-Unmix | 4-5 | Far below the above | MIT | Spleeter not checked; Open-Unmix's best is non-commercial | - |
| Paid services (Moises, MVSep's best, Logic's) | | | | Account, upload or paid: ruled out | |

**Electric vs acoustic guitar, organ/synth/keys:** only "MVSep Mega 53" (licence not stated, wants 16 GB of graphics memory: too big for this Mac) and small models whose licence is unclear. Left for later.

**Running them with no Python on the user's Mac:**

| Runtime | Mac | Windows | Licence | Verdict |
|---|---|---|---|---|
| **ONNX Runtime** with Core ML on the Mac | GPU / Neural Engine | DirectML or CPU | MIT, 39 MB (v1.32.0, osx-arm64) | **Recommended**: one code path for both systems |
| MLX | Fastest on Apple chips (Demucs: 120 s of audio in 1 s on an M4 Max) | No | MIT | Fallback if Core ML is too slow; Mac only, we write the model |
| Core ML direct | Yes | No | - | Mac only |
| ggml (demucs.cpp) | CPU | CPU | MIT | Demucs only, whose weights are research-only |
| LibTorch | | | BSD | Hundreds of MB, rough from C++ |

The RoFormers export to ONNX once the spectrogram step is done by our own code around the model; public exports already do this. Python is needed once, on the developer's side, to turn the authors' files into `.onnx`; never on the user's Mac.

**Speed and memory on the M5, 16 GB (estimates; no RoFormer has been timed on an Apple chip by any source):** the whole best chain 3 to 7 minutes on the GPU, 15 to 45 minutes on the CPU alone; 2 to 4 GB per model, one at a time. Whether Core ML takes the RoFormer graphs whole is the biggest unknown: the trial (section 9, step T0) measures it before anything is built.

## 4. Recommendation

**The best chain, for the band's own use (personal use):**

```
Song ── Kim vocals model ──> Vocals, rest = Song - Vocals
Vocals ── becruily karaoke ──> Lead vocals, Backing vocals = Vocals - Lead
Rest ── BS-RoFormer SW ──> Drums, Bass, Guitar, Keys, Other = Rest - the four
Drums ── MDX23C DrumSep ──> Kick, Snare, Toms, Hi-hat, Ride, Crash, Drum room = Drums - the six
```

Twelve parts. Every step keeps "what is left", so **the parts always add up to the song, to the sample**: what a model gets wrong shows up as bleed between parts, never as a hole. Expected, from the figures: vocals, bass, drums, kick and snare clean; guitar and keys bleed into each other; hi-hat and cymbals the weakest.

**For a public release** (friends who download Live Room): the commercial-safe chain (Kim vocals, UVR karaoke, SC-Former 4 parts: no guitar, keys or kit pieces), or no separating at all. Decided later; nothing of the personal chain ever goes in a release or the repository.

**Other parts of the plan, with what each uses** (appendix E):

| Need | Recommended | Licence | Commercial-safe alternative |
|---|---|---|---|
| Tempo, beats, bars (follows a drifting band) | **Beat This!** (CPJKU, 2024): beats F 89.1, downbeats 78.3 on GTZAN, the best published | MIT code **and** weights | - (it is) |
| Sample-rate conversion at import | **r8brain-free-src** | MIT | - |
| Slow down, change key | **Signalsmith Stretch** first (best 0.75x to 1.5x); Rubber Band R3 is better at 50 % | MIT; Rubber Band is GPL or paid | Signalsmith |
| Chords, key | BTC (ChordMini 2026 checkpoint), our own key finder | MIT code, weights unstated: personal use | Our own chroma decoder, weaker |
| Notes of bass, guitar, vocals | **Basic Pitch** (Spotify) | Apache 2.0 | - (it is). MuScriptor is far better but CC BY-NC |
| Drum transcription | Onsets on the separated kit pieces plus simple rules (open/closed hat, tom height, ghosts); ADTOF is stronger | ADTOF is CC BY-NC-SA | Our own rules |
| Notation (Studio, phone, PDF) | One web page drawing SVG (Verovio, or our own on a music font such as Bravura), shown in the phone page, in the Studio in a web view, and printed to PDF | Verovio LGPL-3, Bravura OFL | - |

**The band's own songs need no transcription for a drum chart**: Mason's takes are already kept as MIDI from the kit. Only imported songs do.

## 5. How it works (the architect's design, appendix A)

1. **A helper program does all the heavy work.** `liveroom-media`, a command-line program inside the app bundle: it decodes the file, converts the rate, runs the models, finds the beats, makes stretched copies. If it crashes or runs out of memory, the job fails with a sentence; the band's sound cannot stop. When the app quits or crashes, the helper exits by itself.
2. **It only works while the room is quiet.** Stopped outright (`SIGSTOP`) before the count-in of any take; paused while the song plays or any instrument was heard in the last 20 seconds; otherwise it runs at low ("utility") priority. A separation started mid-rehearsal moves only in the breaks; the habit to teach is to import songs before the band arrives. Running while the band plays is a later switch, only after a measurement on the UMC1820 shows no late block.
3. **Memory ceiling 4 GB**, one model at a time; it refuses to start when the Mac is short of memory, and pauses when the system warns.
4. **Files.** The original is copied into the song's `media/` at the song's rate (32-bit float), with the parts beside it, a manifest (which models, versions, a hash of the original), and a job folder while it runs. About **1.2 GB of disk per separated 4-minute song** (twelve parts), checked before starting. The user's own file is never touched and its path is never kept.
5. **The models live in the data folder** (`<data>/Models/`), each file hashed before it is loaded, never in the app or the repository.
6. **Lined up to the sample**, proven by two tests with made-up audio: the parts minus the original below -120 dBFS, and a built-in test engine (a known filter with a deliberate delay, no model) whose exact output the test can compute.
7. **Into the song as one undo step.** A folder "Parts of <song>" under the original (kit pieces in a "Drums" folder inside it); the original kept, muted. Import into the open song is one undo step and the separation a second.
8. **Who hears what: six "part" channels.** Drums, Bass, Guitar, Keys, Vocals and Other become six more channels of the existing mixer, beside today's Song channel. Each player's mix has a level and a mute for each. Left alone, a part is **off for a player whose live instrument is that kind** (Yash's mix has no Guitar, John's no Bass, Mason's no Drums), and follows when they change instrument. No new per-listener arithmetic on the audio thread: the existing send matrix does it, and it fits the graph's width (62 of 63 channels). The parts are mixed like any recorded track: in the Main mix and in an export a part goes through its effects, sends, its bus and the Song master (changed by the owner, 2026-12-21: "I don't just want to play along with my part muted, I also want to be able to mix it like I would a song I recorded"; built so in step E1, `docs/architecture.md` section 3). The price is in the headphones only: while a song has parts, each player's mix takes every track after its own effects, level and pan and before its bus and the Song master, so bus and Song-master effects are heard in the room and in exports, not in a player's headphones. **Mix them like other tracks** on the folder is the way to stop leaving each player's part out (the headphones then get the whole song after the Song master again), one undo step; it is no longer needed in order to mix.
9. **Phones.** My mix gains a "Song" group: one switch per own part first ("Hear the original drums"), then the six parts with a level and a mute each. A part set by the rule says "auto"; one the player changed says "set by you" with Reset.
10. **Takes and exports.** A band take never contains the backing (already true; a test will prove it). Export: "Include the backing song", ticked by default.
11. **Tempo is a ruler, not a warp.** The found beats become a beat map in the song: the ruler, grid, bar numbers, snapping, click and count-in follow the song; no audio, clip or note moves (everything is already in samples). While a song with a map is open, it sets the band's tempo ("From the song", with **Use a steady tempo**). Fixes: drag the **1** in the ruler, half or double tempo, the time signature.
12. **Speed and key are other files.** The helper renders stretched copies of the parts; practising at 80 % plays those, with editing and every Record take locked ("Playing at 80 %. Back to full speed to record."). Drums are slowed but never pitch-shifted. The band's own recorded tracks are silent at practice speed, and that is said once. Nothing new on the audio thread.
13. **Charts** come from a MIDI drum track (edit it first), drawn as notation by one page for the phone, the Studio and PDF; chords as a lane on the ruler. The drum key is one table in data, set from a real Drumeo chart once someone with an account has looked at one (the research could not read Drumeo's key: it is a picture behind a login).
14. **Windows.** All of the above is shared code; the differences (m4a decoding, DirectML or CPU, how the helper is paused, PDF) are listed in appendix A section 11. On a PC without a suitable graphics card, "a few minutes" may be tens of minutes.

## 6. What the band sees (the ux-designer's design, appendix B, with section 7's changes)

All of it sits under **Experimental**: a menu of its own in the menu bar, a flask button with the word **Experimental** in the Studio toolbar opening the same menu, and a small grey flask on everything it made ("Made by the computer from the song. It may be wrong in places: check by ear."). No banners.

```
 1. File > Import audio... (Shift Cmd I), or drop a file on the Studio
      Put it in:  (•) This song   ( ) New song
      [x] Separate instruments   [x] Find tempo and bars
      Best done before the band arrives.                    [Import]

 2. On the clip:   ORIGINAL   Everlong          ▓▓▓▓▓▓▓░░░ 62 %  Cancel
                   Paused while you play · carries on when you stop

 3. Done (one undo step):
      ▾ Parts of Everlong  ⚗
          Lead vocals             OFF FOR YASH
          Backing vocals
          ▸ Drums                 OFF FOR MASON
          Bass                    OFF FOR JOHN
          Guitar                  OFF FOR YASH
          Keys
          Other
        Everlong  ORIGINAL (muted)

 4. Tempo field: 126 (follows the song). "Not on the first beat? Drag the 1 in the ruler."
```

- The command is **Separate instruments...** (on the clip's right-click menu, in Experimental, and ticked in the import sheet). "Split" already means cutting a clip. "Stems" appears once in the help line, for people who know the word.
- An empty song shows one quiet line: "Play along to a song: Import audio... or drop it here".
- The Separate sheet has every part ticked; a part left unticked goes into Other, so the tracks always add up. One grey line: "Guitar and keys bleed into each other; hi-hats are the weakest." No quality question.
- During a take: "Starts when the take ends". After a quit or crash: "Separating stopped at 60 %. Carry on · Start again · Remove". It never restarts by itself.
- Mixes tab: in a player's mix the Song strip gains a row per part, each with its M ("Muted in this mix").
- Failures, one sentence and a next step each: a file that cannot be read or is copy-protected; not enough disk ("Separating this song needs about 1.6 GB free. There is 0.9 GB."); "Separating isn't set up on this Mac. **Import without separating**."; "A separation file is damaged. Separating isn't available until it is replaced."; "Not enough memory. Close other programs, then **Try again**."
- Later: **Practice speed** ("75 %") and **Key** ("Up 1 half step") as a pill in the toolbar; a **Chart** tab in the lower zone (key C); a Chords lane under the markers.
- Glossary entries to add when built: Import audio, Separate instruments, part, Parts of <song>, Original, Off for <player>, Experimental, Practice speed, Key, Follows the song.

## 7. The beginner-advocate's review (applied above)

Required changes, all taken: one name for the folder ("Parts of <song>"; no BACKING kind word); **OFF FOR MASON** (three or more: **OFF FOR 3 PLAYERS**) instead of "NOT IN MASON'S"; vocals not left out for everyone with a microphone (below); the phone combines a switch for your own part with six rows, "auto" / "set by you" and Reset; no download button the app cannot back; the pause said plainly so a bar standing at 42 % does not look broken; "Up 1 half step", "126 (follows the song)" instead of "~126"; error words with a real next step; **Mix them like other tracks** / **Leave each player's part out again** instead of "Use as ordinary tracks".

Two places where the review and the architect differ, settled here (the owner may overrule, section 10):
- **Vocals.** Mason sings harmonies from behind the kit; leaving the record's vocals out of Mason's mix would lose the lyrics and cues Mason plays to. Vocals are **never left out automatically**: a singer turns them off with one switch on the phone.
- **A player's own changes last for this song only**, not every song. If Mason turned the drums back on last week to learn a fill, a new song should start with them off again. (The architect proposed every song; the engine can store them with the song instead.)

## 8. Downloads (none made; each needs the owner's yes by name)

For the trial (step T0) and then for the band's Mac. Sizes read from the hosts' file lists on 2026-12-21 unless marked.

| What | From | Size | Licence | Use |
|---|---|---|---|---|
| ONNX Runtime 1.32.0 (macOS, Apple chip) | github.com/microsoft/onnxruntime releases | 39 MB | MIT | Runs the models |
| Kim Mel-Band RoFormer (vocals) | huggingface.co/KimberleyJSN/melbandroformer | 913 MB | MIT | Vocals |
| BS-RoFormer SW, 6 parts (already ONNX) | huggingface.co/elicwhite/bs-roformer-sw-6stem-onnx | 701 MB | Unclear (tagged MIT by the converter; no grant from the original author) | Drums, bass, guitar, keys |
| becruily + frazer BS-RoFormer karaoke | huggingface.co/becruily/bs-roformer-karaoke | 204 MB | Non-commercial (the author's word) | Lead / backing vocals |
| MDX23C DrumSep, 6 parts | huggingface.co/noblebarkrr/mvsepless_resources (a mirror; the original is gone) | 438 MB | Unclear | Kit pieces |
| Beat This! | github.com/CPJKU/beat_this | about 80 MB (estimate) | MIT | Tempo and bars |
| Python with PyTorch, in a throw-away folder | python.org / pytorch.org | about 1 to 2 GB (estimate) | PSF / BSD | Converting the three `.ckpt` files to `.onnx` once; deleted afterwards |

Models in all: about 2.3 GB. Later, with their own yes: r8brain-free-src (MIT, small), Signalsmith Stretch (MIT, small), Basic Pitch (Apache 2.0, small), a notation renderer.

## 9. Build steps

In order; each step names its owner. Details, tests and file ownership: appendix A section 12.

| Step | Who | What |
|---|---|---|
| **T0** | audio-engine, qa-tester | **The trial**, a program of its own, no Live Room, no device, no sound: convert and run the chain with ONNX Runtime and Core ML on this Mac; time, peak memory, the two alignment tests; files from songs of the owner's choosing for the owner to hear. Pass: whole chain in 8 minutes or less, 4 GB or less, both tests passed. If Core ML fails: MLX, or a shorter chain |
| D1, D2 | ux-designer, beginner-advocate | Revision U of `Design/05-studio.md` and the Mixes / phone parts of `Design/04-mixer-and-phone.md`, with a mock-up; review |
| M1 | studio-features | The song model: imported song, part, the edit group (the parts move together), Mix them like other tracks, export's tick box |
| H1 | audio-engine | The helper, part 1: decode, convert (r8brain), loudness, the job protocol, cancel, the test engine |
| E1 → R1 | audio-engine → architect | The six part channels, sends, the automatic mute, meters → real-time review; docs brought up to date |
| J1 | studio-features | Import in the app: start, watch, cancel, new song or this song, failures |
| C1, P1 | companion-sync, mobile-app | The phone: Song group in My mix, the job line |
| H2, G1, J2 | audio-engine, studio-features | The models in the helper (packs, hashes, chain, carry on after a crash); the pause rule; Separate in the app |
| U1 | ux-designer | The Studio's and Mixes' screens |
| Q1, B1 | qa-tester, beginner-advocate | Tests (made-up audio only), the benchmark on the interface with the owner's OK; the final pass |
| T1-T3 | audio-engine, studio-features | Tempo: beat map, click, ruler, the Beat This! stage, the fixes |
| S1-S2 | audio-engine, studio-features, companion-sync, mobile-app | Practice speed and key |
| K1-K3 | studio-features, companion-sync, mobile-app, ux-designer | Drum chart and chords |

M1, H1, E1 and D1 can run side by side after T0; E1 needs no model at all (it is tested with a hand-made song of six tones). Installing the result on the band's Mac stays the owner's yes, each time.

## 10. Decisions

**Only the owner can make these:**
1. **Start the trial (T0)** with the downloads of section 8.
2. **The unclear and non-commercial weights by name**: BS-RoFormer SW (unclear), the becruily karaoke (non-commercial), MDX23C DrumSep (unclear). Kept in the band's data folder only.
3. **Live Room's own licence** (open since the Windows plan). It decides whether Rubber Band can be the stretch engine; needed only at step S1.
4. **A photo of one real Drumeo chart and its key**, when we reach charts (step K1).

**Settled by default, unless the owner says otherwise** (the recommendation of the architect, designer or reviewer in each case):
- Six part channels per player (Drums, Bass, Guitar, Keys, Vocals, Other); lead and backing vocals are separate tracks but one "Vocals" in a mix.
- Vocals never left out automatically; a singer turns them off on the phone.
- A player's own changes last for the song they were made in.
- Parts go through buses and the Song master like any track in the Main mix and in exports; while a song has parts the players' headphones take every track before them. **Mix them like other tracks** stops leaving each player's part out (changed by the owner, 2026-12-21: "I don't just want to play along with my part muted, I also want to be able to mix it like I would a song I recorded"; built so in step E1, `docs/architecture.md` section 3).
- The helper waits while the band plays; running alongside is a later switch after measuring.
- Float WAV files (about 1.2 GB per separated song); FLAC later if disks fill.
- An imported song starts turned down to sit with the band (the same amount on every part, an ordinary fader).
- A song with a found tempo sets the band's tempo and click while it is open.
- Practice speed and key can be set from any phone (the drummer learning a part should not need the computer).
- The old recorder's Mix.wav: its menu line says it records the backing too.
- Limits: separate up to 20 minutes, import up to 60.
- Separating a band take of our own is allowed, without the automatic muting.
- A public release gets no separating until decided.

## 10b. The trial (T0), 2026-12-21: results

Run by audio-engine in `~/dev/drum_hardware/stem-trial/` (outside the repo; its `README.md` and `scripts/` say how to repeat it). Made-up audio only: a 4-minute synthesised song at 112 bpm, noise, clicks. On mains, Low Power Mode off, except two early figures marked in the trial's notes. Downloads as section 8; their SHA-256 sums still match.

**Not passed: the time holds, the memory does not.**

| Pass mark | Result | |
|---|---|---|
| Whole chain in 8 min or less, utility priority | 5 min 45 s for the 4-minute song (Kim 122 s, karaoke 83 s, SW 118 s, DrumSep 22 s; about 120 s of it is loading the models). About 10 min the very first time on a Mac, while Core ML compiles each model once (estimate from the measured pieces; the compiled cache is 8.2 GB) | Pass |
| 4 GB or less at the peak | **12.6 GB** (11.5 GB at normal priority) | **Fail** |
| Null test | -138.4 dBFS, 13 files of equal length | Pass |
| Alignment | The host code is exact against a known filter (worst -134 dBFS, and a part deliberately one sample early is caught); clicks through the real models land on their own sample in every part that holds them | Pass |

- **Runtime:** ONNX Runtime 1.32 with Core ML (MLProgram, CPU and GPU) runs all four models whole once exported with plain operators; the downloaded SW file had to be rewritten (as downloaded, 490 nodes fell to the CPU and it needed 44 GB). Accuracy against the CPU: 117 to 125 dB.
- **Memory is the runtime's, not the models':** the same Kim model on the GPU through PyTorch needs 3.8 GB at 4-second chunks; through ONNX Runtime's Core ML provider, 12.6 GB. At 8-second chunks Core ML needs 25 to 45 GB and swaps.
- **CPU only:** about 11 minutes and under 4 GB (a sum of measured pieces, not one whole run).
- **Chunks are 4 seconds**, not the 8 the plan assumed; the karaoke model was trained at 20. 4 against 8 seconds changes the vocal split by about -11 dB; which is better needs real songs and ears.
- **The karaoke step:** fed Kim's vocals (the plan's order) it found no lead in the made-up voice; fed the whole song it did. Real songs decide the order (`run_chain.py --karaoke-input song`).
- **Thirteen parts**, with Drum room. The made-up guitar went to Bass and Other: expected for a computed sound, says nothing about real guitars.
- **A song cut off abruptly** leaks its last half second into vocals and keys; reflect padding is there to try.
- **Beat This!:** 448 beats found of 446 programmed, F 0.998, mean offset 1.2 ms, every bar start found; 2.2 s for 4 minutes on the CPU; exports to ONNX (85 MB) cleanly.
- **Not tried yet:** any real song; MLX; the CPU chain as one run; what 12 GB and a busy GPU do to a band session.

**Next, recommended:** the same chain on MLX (Apple's GPU library, MIT; `mlx` 0.33.0 with `mlx-metal`, about 83 MB from pypi.org), which the PyTorch-on-GPU figures suggest would fit in 4 to 8 GB at similar speed; the RoFormer models would be written for it (no port exists). Then the owner listens to songs of their own choosing. If MLX fails: run only when the room is idle with a 13 GB ceiling, or CPU only at about 11 minutes.

### The trial on MLX (same day): passed

The owner chose to bring the memory down without losing quality ("do it"). The three model designs were written for MLX (Apple's GPU library, 0.33.0, MIT) by audio-engine, the same weights converted, the host code unchanged. On mains, Low Power Mode off.

| Pass mark | Result | |
|---|---|---|
| Whole chain in 8 min or less, utility priority | **5 min 21 s** for the 4-minute song (Kim 77 s, karaoke 101 s, SW 100 s, DrumSep 42 s). No first-run compile: weights load in a tenth of a second | Pass |
| 4 GB or less at the peak | **3.0 GB** at most per model; **3.85 GB** for the whole process (the trial's Python host keeps the whole song's parts in memory; a helper that writes them out as it goes would sit lower: a reading, not measured) | Pass, thin margin |
| Null test | -139.0 dBFS, 13 files of equal length | Pass |
| Alignment | As before: the host code exact, clicks on their own sample | Pass |

- **Same results as before:** every model matches ONNX Runtime on the CPU to -113 dB or better (the SW weights included, taken from its ONNX file).
- **Longer slices fit now:** Kim and karaoke ran at 8 seconds (3.0 and 2.2 GB); SW at 8 s fits too (3.0 GB) but has no reference file to check it against; karaoke at its trained 20 s needs 4.2 GB. On made-up audio, 8-second slices were nearer the true sources on six of seven parts (by 0.2 to 1.1 dB).
- **MLX's reduced precision is on by default on this Mac** ("TF32"): 25 % faster, but the vocals differ by -36 dB instead of -113. The helper must switch it off (`MLX_ENABLE_TF32=0`, before the first product) and check that it took.
- **Consequence for the plan:** on the Mac the helper runs the models with MLX (its core is C++), not ONNX Runtime; Windows keeps ONNX Runtime. The `Separator` interface of appendix A 4.3 already allows two runtimes. The 13 GB problem and the 8.2 GB compiled cache are gone.
- **Still open:** real songs and the owner's ears; whether the karaoke step takes the vocals or the whole song (made-up voice: only the whole song worked); MLX from C++ (the trial is Python); a separation while Live Room holds a loaded kit.

## 11. Not checked

- No real song has been separated yet; section 10b holds what the trial measured on made-up audio.
- What a paused helper does to the band's sound on the UMC1820 with Superior Drummer and Neural DSP loaded (the benchmark, Q1).
- Several sizes in the research (Beat This!, the Python tools) are estimates; the model sizes in section 8 were read from the hosts.
- Apple's and Ableton's exact wording and progress screens (the product research could not load their manuals).
- Drumeo's drum key and chart layout (behind a login).
- The licence texts of r8brain, Signalsmith, Verovio and Bravura were not re-read today; Rubber Band's terms are from memory.

---

# Appendices

These are the working papers, kept here as written (pronouns made neutral). Where they differ from sections 1 to 10 above, the sections above win.

- A. The architect's plan
- B. The ux-designer's design (written before A existed; where it assumes engine behaviour, A wins; section 7's changes apply)
- C. The owner's answers as first noted
- D. Research: separation models, runtimes, licences
- E. Research: tempo, stretching, key, chords, notes
- F. Research: drum transcription, Drumeo's charting, notation
- How other programs do it: `docs/competitive-research.md` section C


---

# Appendix A: the architect's plan

## Stem split and backing songs: the architect's plan

Plan only, written 2026-12-21 by the architect from the code at `aab2b92` (branch `devel`), the three shared docs, `docs/track-inputs-plan.md`, `docs/stage4-plan.md`, and the three research notes beside this file (`research-separation.md`, `research-music-analysis.md`, `research-drum-charts.md`). Nothing is built. Nothing was run, built, downloaded or measured for this plan: every time, size and memory figure below is the research's estimate or mine and is marked. Meant to be folded into `docs/stem-split-plan.md`.

Owner, 2026-12-21: "In the studio, I want to be able to import a song and have it split into the individual stems so that they can be used as backing tracks", with the answers in `stem-split-owner-answers.md` (all four uses; every stem the technology honestly gives; best quality, a few minutes is fine; personal-use weights allowed as an optional download kept out of releases; backing kept apart from band takes; each player's own part muted in their own mix, changeable on the phone; asked at import: new song or the open song; then tempo and bars, then slow down / key for rehearsing only, then drum charts and chords; all of it under an "Experimental" label in the Studio).

### 0. In short

Seven choices carry the design.

1. **Everything heavy runs in a second program**, `liveroom-media`, a command-line helper inside the app bundle: decoding the file, rate conversion, the models, beat detection, stretched copies. The app never decodes a stranger's file and never runs a model. A crash, a memory blow-up or a hung codec there cannot take the band's sound down. This is the first second process Live Room has (`docs/architecture.md` section 1 changes).
2. **The helper only works when the room is quiet.** It is stopped at once for Record take and the count-in, paused while the band is heard or the song plays, and runs at "utility" priority otherwise. Stability is put ahead of speed. Loosening it comes only after a measurement on the band's interface shows no late block.
3. **The parts always add up to the original, to the sample.** At every split the last part is "what is left" (parent minus the others), and the very last subtraction is done at the song's own rate. Nothing is lost or invented in the sum; what the models get wrong shows as bleed between parts, never as a hole in the song.
4. **A backing track's "part" decides who hears it.** Six fixed parts (Drums, Bass, Guitar, Keys, Vocals, Other) become six more channels of the existing mixer, beside the Song channel (slot 23). Each player's mix has a level and a mute per part, on the player like every other send. Absent means automatic: muted when the player plays that kind of instrument. No per-listener arithmetic is added to the audio thread: the existing send matrix does it.
5. **The price of 4 is paid in the headphones, not in the mix** (changed by the owner, 2026-12-21: "I don't just want to play along with my part muted, I also want to be able to mix it like I would a song I recorded"; built so in step E1, `docs/architecture.md` section 3). A track with a part plays through its bus and the Song master like any track in the Main mix and in exports. While a song has parts, the players' mixes take every track before its bus and the Song master, so that one part can be left out of one player's headphones: bus and Song-master effects are not heard there. One click (Mix them like other tracks) stops leaving parts out and gives the headphones the whole song after the Song master again. (As first planned and decided: a part played beside the Song master, not through it.)
6. **Tempo is a ruler, not a warp.** The detected beats become a beat map in the song. All times stay in samples, so no audio, clip or MIDI note moves; only the grid, the bar numbers and the click follow the song. A song without a map behaves exactly as today.
7. **Slow down and key change are other files, never audio-thread work.** The helper renders stretched copies of the backing parts; "rehearsing at 80 %" is a different snapshot playing those files, with editing and Record take locked. The live path is untouched.

The mix model (4) does not depend on the models at all: it can be built and tested with a hand-made song of six sine waves while the model trial runs.

### 1. Facts checked in the code (the coordinator's list, confirmed)

- The Studio cannot import from outside a song. `Arrange::songFiles` (`Arrange.cpp:1344`) lists `*.wav;*.aif;*.aiff` in `Project::mediaFolder()`; `Arrange::placeFile` (`:1400`) refuses a file whose parent is not that folder. `Design/05-studio.md` lists import as left out in four places (lines 127, 403, 439, 851).
- `studio::Source` (`Timeline.cpp:33`) opens any format registered with the Studio's `AudioFormatManager` and resamples as chunks load when `reader->sampleRate != projectRate`. Only the first two channels are played. So a converted file at the song's rate plays with no resampling at all.
- `rateMatches`: tracks are left out of the snapshot when the project's rate is not the device's (`docs/architecture.md` section 7).
- One `bpm` and `beatsPerBar` per project, mirrored both ways with `Engine::transport` (`Studio.cpp:433-448, 594-599`). The click is made in `MasterProcessor::processBlock` by adding `bpm / 60 / rate` to `transport.beats` every sample (`Engine.cpp:602-650`); the timeline writes `beats` only when it starts, jumps, loops or ends a count-in (`Timeline.cpp:625-649, 783-821, 947`), not every block. `bpm` appears in about twenty files.
- Studio audio reaches players only through slot 23: `studioMix` out 0-1 goes to `master` in 0-1 and to send slot `Engine::studioSlot` (`Engine.cpp:910`). One level and mute per listener (`studioChannelId = -2`), no pan. The Mac's mixer shows it as a "Song" strip in a player's mix (`MixerPanel.cpp:1016`); the phone protocol leaves it out (`docs/protocol.md` section 5).
- **Band takes record players only: confirmed.** `Impl::recordBand` records each player's wet and dry/MIDI taps (`GainProcessor::wetSink`, `MemberFeed::drySink`, `midiSink`, `OutputTap`), all before any mix. Nothing of `StudioMix` is in them. `Timeline::bandPass` silences only tracks in "Full Band Live Takes", so a backing folder keeps playing during a take, which is what "record over it" needs. Two exceptions to say out loud: the old direct recorder's `Mix.wav` taps the Main mix after the limiter (`Engine::startRecording`, still on a menu, `MainComponent.cpp:3449`) and would contain the backing; and a microphone picks up the backing if the room hears it on speakers.
- Width budget: a graph node may be at most 63 channels wide (`widestGraphNode`, `docs/realtime-rules.md` 3.13). `MasterProcessor` is `2 + maxSlots * 2` = 50 in. `StudioMix` is 40 in, 2 out. There is room for exactly six more stereo send slots (62).
- The app starts no other program today (no `ChildProcess`, `posix_spawn` or `fork` in `Source/`).
- There is no `LICENSE` file in the repository. `docs/windows-port-plan.md` section 4 recommends AGPLv3 (way A); I found no record that it was decided. It matters below for Rubber Band.

### 2. Words and data

**Words** (to go to ux-designer and `docs/glossary.md`; proposals, not final): "Import a song", "Split into parts", "backing song", "part" (not "stem" in visible text), "Original", "Parts of <name>" for the folder. The whole feature sits under "Experimental" in the Studio (owner).

**Project file** (additions; all optional, so an older song opens unchanged and no version mark is written; an older build opening a newer song ignores them: the tracks then play as ordinary tracks, heard by everyone in the Song channel):

- `IMPORT` under `PROJECT`: id, name, file (the Original in `media/`), sourceName (the file's own name, never its path), sourceRate, sourceChannels, lufs, peak, when.
- `TRACK` gains `backing` (the IMPORT's id: this track came from that song), `part` (`drums` | `bass` | `guitar` | `keys` | `vocals` | `other`; absent: none) and `stem` (the leaf's own name, `kick`, `leadVocals`, ... for the chart and for display).
- `TEMPOMAP` under `PROJECT` (section 8): on, from (an IMPORT id, or `hand`), children `B` t (samples), bar (1 on a downbeat).
- Later: `CHORDS` with `C` t, name.

`Project::set` rules for `part` (message thread, the model refuses by itself): only on an audio track with no player, no input of its own, not a bus, not a folder. A track with a part has its `output` bus and `SEND`s like any audio track and they are used (since the owner's change of 2026-12-21; as first planned they were kept and not used).

**Files in the song's `media/`:**

| File | What |
|---|---|
| `<Name>.wav` | The Original at the song's rate, 32-bit float. The reference everything else is made from |
| `<Name> - Lead vocals.wav`, `- Kick.wav`, ... | The parts (leaves only), same rate, same length to the sample, 32-bit float |
| `<Name>.split.json` | The manifest: the Original's SHA-256, the model pack's id and version, the helper's version, each part's file, peak and loudness, the detected beats, and `complete` |
| `.jobs/<import id>/` | The job folder while a job runs: `job.json`, the journal, the 44.1 kHz in-between files. Removed on success and on cancel; found again after a crash |
| `.rehearse/<import id>/<speed>_<key>/` | Stretched copies (section 9). A cache: safe to delete, made again when asked for |

`Project::saveAs` copies files directly in `media/` only (`Project.cpp:876`), so the two dot-folders are not carried into a copy: right for both.

### 3. Import

**Formats.**

| | Mac | Windows |
|---|---|---|
| wav, aiff, flac, ogg | JUCE's own readers (`registerBasicFormats`) | the same |
| mp3 | `CoreAudioFormat` (in JUCE, already registered on a Mac) | JUCE's `MP3AudioFormat` (`JUCE_USE_MP3AUDIOFORMAT=1`, for the helper target only; the patents ran out in 2017) |
| m4a / aac / alac | `CoreAudioFormat` | a small Media Foundation reader under `Source/win/` in the helper (JUCE's `WindowsMediaAudioFormat` is the old WM SDK: wma and mp3; m4a through it is not verified) |

All decoding is in the helper. Reasons: a damaged or hostile file can crash a decoder, and the band's app must not be the one that crashes; the message thread never waits on a file; and one code path serves "import only" and "import and split". Protected (DRM) files cannot be read; say so plainly.

**Rate conversion: once, at import, to the song's rate, in the helper.** Recommended: r8brain-free-src (MIT, C++, linear phase, a known high-quality converter). Alternatives: libsamplerate (BSD-2, fine, slower at its best setting), soxr (LGPL-2.1: linking terms to carry), JUCE's `WindowedSincInterpolator` (already here, but it is the curve `Source` uses today, not mastering grade for 44.1 to 48). A new third-party pin, fetched like JUCE and Core by a README command: needs the owner's yes. When the file is already at the song's rate nothing is converted. The models work at 44.1 kHz: they are fed from the file's own 44.1 kHz when it has it (no round trip), else from a converted copy; their output is converted to the song's rate.

**Where the copy lives.** In the song's `media/`, as above. The user's own file is never touched and its path is never stored.

**Loudness.** The audio is never changed. The helper measures integrated loudness (BS.1770) and true peak and writes them on the `IMPORT`. A mastered song is far louder than players at unity and would sit on every mix's limiter, so the Original and every part are made with the same starting `gainDb` = target minus measured, never above 0 dB, never below -12 dB. The same number on every part keeps "the parts add up to the original" true at the faders' starting place. Target proposed: -16 LUFS; audio-engine sets it against what the band's mixes sit at. It is an ordinary track level: visible, undoable.

**Length.** A song has no fixed length; the clip simply extends it. Into the open song the clip goes at the song's start (bar 1), not the playhead: a backing song belongs at the top, where Record take starts. Limits (proposed): import up to 60 minutes; split up to 20 minutes (memory, disk, time), with "Import without splitting" offered beyond. Mono in gives mono files. More than two channels: the first two, said in words.

**New song or the open song** (asked at import). New: a song named after the file at the device's rate, the Original on a track, the detected tempo applied when it arrives. Open song: one undo step ("Import <name>") adding the `IMPORT`, the track and the clip; the song's tempo is left alone and the detected one is offered.

**Undo.** Import into the open song is one step. Undo removes the track and the `IMPORT`; the files stay in `media/` (edits never alter media), so redo works. Undoing while a split of it is running cancels the split.

**The backing clips move as one.** Clips carrying the same IMPORT are an edit group: move, trim and split apply to all of them, or the parts stop adding up. Until studio-features builds that, they are locked in place with the reason shown. "Use as ordinary tracks" (section 6) lifts it.

### 4. Running the split

#### 4.1 A helper program, not a thread

| | Helper process (recommended) | Thread in the app |
|---|---|---|
| A model or decoder crashes or runs out of memory | The job fails with a sentence | The band's sound stops |
| Priority | The whole process can be stopped, backgrounded, kept on efficiency cores, I/O-throttled, by the system | Thread priorities only; a runtime's own worker pool ignores them |
| Stop it now (Record take) | `SIGSTOP`: no more CPU from the next scheduler tick | Cooperative only; a long inference call cannot be interrupted |
| Memory | Its own; visible from outside; all given back when it exits | Fragments the app's heap; a leak is the app's |
| Testing | A command-line program: tests run it on made-up WAVs with no app, no device, no sound | Needs a test copy for everything |
| Cost | A second executable to build, sign (`deploy.sh`) and ship; a small job protocol | None |

**Decision: the helper.** It lives in the bundle (`Contents/Helpers/liveroom-media`, the runtime's library in `Contents/Frameworks`, both signed by `deploy.sh`; on Windows beside `Live Room.exe`). One job at a time for the whole app; more are queued.

**The job protocol** (small on purpose):
- Start: `liveroom-media run <job folder>`; `job.json` says what (import, split, beats, stretch), the source, the song's rate, the pack folder, where results go.
- Helper to app, JSON lines on stdout: `{"stage","done","overall","eta"}`, `{"event":"stageDone"}`, and one last line, `{"result":"ok"}` or `{"error":"<code>","detail":"..."}`. The codes are a fixed list (`unreadable`, `protected`, `tooLong`, `noSpace`, `modelMissing`, `modelDamaged`, `outOfMemory`, `cancelled`, `internal`); the app owns every visible sentence.
- App to helper, lines on stdin: `pause`, `resume`, `cancel`. **End of stdin means the app has gone: the helper exits at once.** So an app that crashes or is killed leaves no helper behind, on either platform, with no process-watching code.
- In the app: `studio::MediaJobs` (message thread) and one "Live Room media watcher" thread that blocks on the pipe and posts to the message thread. Nothing of it is reachable from the audio thread.

#### 4.2 Never disturbing the sound: the governor

What could hurt the audio thread, and the answer to each:

| Risk | Answer |
|---|---|
| CPU: the audio thread and the plugins' own threads losing cores | Stopped for a take; paused while the band is heard; otherwise utility QoS, below everything the app does |
| Memory bandwidth and heat (a fanless Mac slows every core when hot) | The same: it does not run while anyone plays. Not measurable from a desk; qa-tester measures |
| GPU / Neural Engine | Audio does not use them, but the UI and the plugins' windows do. Paused while the band is heard, so meters and plugin windows stay smooth while playing |
| Memory: 16 GB shared with Superior Drummer's kits | A ceiling of 4 GB for the helper by design (one model in memory at a time, 8-second chunks, batch of 1; estimate from the research: 2-4 GB per RoFormer, to be measured). Refuse to start when the system's memory pressure is not normal or free memory is under about 6 GB; pause on a pressure warning; cancel the stage on a critical one. The 53-part "Mega" model (8-14 GB) is not used on this Mac |
| Page cache: reading 1-2 GB of weights pushes other files out | Background I/O policy for the helper; weights read once per stage; Superior Drummer's samples are its own memory, not cache (to be confirmed by the benchmark) |
| Disk: the recorder writing a take | The helper is stopped during a take. Its own writes are a few MB a second |

**The rule, in order** (`MediaJobs::Governor`, on the Studio's 50 ms message-thread timer, plus one direct call):

1. **Recording or counting in: stopped.** `Impl::record` and `recordBand` call `MediaJobs::holdNow()` before `Timeline::go`, so the helper is stopped before the count-in's first click, not up to 50 ms after. Mac: `SIGSTOP`, later `SIGCONT`. Windows: suspend the process (section 11). A split cannot be started during a take: it is queued, "Starts when the take ends".
2. **The song is playing, an export is running, or any instrument was heard in the last 20 seconds** (the send meters the engine already has): **paused** by a `pause` line; the helper finishes the chunk it is on (a second or two) and waits.
3. **Otherwise: running**, utility QoS, all cores, the GPU.

The screen says which: "Splitting: 40 %", "Paused while you play", "Paused for the take". Trade-off, stated: a split started during a rehearsal only moves in the breaks. That is the safe default; the expected habit is to import songs before the band arrives. "Keep going while we play" (background QoS, efficiency cores) is a later switch, offered only if qa-tester's benchmark on the UMC1820 at the band's buffer size shows no added late block.

**Progress and cancel.** Progress is per stage and overall, with a time left once a stage has run long enough to know. Cancel sends `cancel`, waits two seconds, kills by process id, and removes the job folder. Cancel keeps the Original.

#### 4.3 The runtime and the models

**Runtime: ONNX Runtime** (MIT), as the research recommends: the Core ML provider on the Mac, DirectML or CPU on Windows. The helper wraps it behind one interface (`Separator`: a stage's spectrogram in, masks out), so MLX (fastest on a Mac, Mac only, we would write the model) stays possible if the trial says ONNX Runtime is too slow. The STFT and inverse are our own code around the model (the exported RoFormers take and return spectra). Use fp32 files unless a part is checked against fp32 (the research found fp16 exports that lose 15-50 dB of accuracy).

**Model packs live in the data folder, never the bundle or the repository:** `<data>/Models/<pack id>/` with `pack.json` (name, version, where each file came from, its licence as stated by its author, SHA-256 and size of every file, and the chain: which model runs on what, with its sample rate, FFT, hop, chunk and overlap) and the `.onnx` files. A deploy does not touch them; a release does not contain them; a test copy has its own (`$LIVEROOM_DATA_DIR/Models`).

- **Checked how:** the helper hashes each file before loading it (a few seconds, inside a job of minutes). A mismatch is `modelDamaged`: "The model file is damaged. Get it again.", not a crash.
- **Versions:** the manifest records pack id and version and the helper's version, so "Split again with the newer models" is possible and a result can be traced.
- **Getting them:** the weights are PyTorch checkpoints on their authors' pages; turning them into `.onnx` is a developer-time Python script (not in the app, not on `main`), run once on the owner's Mac with the owner's yes for each download. Live Room cannot host or pass on weights whose licence is unclear or non-commercial, so there is no "Download" button pointing at a copy of ours. For people who download a release, see the owner's decisions.

**The chain** (the research's proposal A, with one rule added: every split keeps "what is left"):

```
Original ── vocals model ──> Vocals, Instrumental = Original - Vocals
Vocals ── lead/backing model ──> Lead vocals, Backing vocals = Vocals - Lead
Instrumental ── 6-part model ──> Drums, Bass, Guitar, Keys, Other = Instrumental - the four
Drums ── drum-part model ──> Kick, Snare, Toms, Hi-hat, Ride, Crash, Drum room = Drums - the six
(optional) Guitar ── electric/acoustic
```

Only the leaves are kept as files: a parent is the exact sum of its children, so keeping it would only double the disk. What a beginner should be told once, in words: the parts are estimates; kick, snare, bass and vocals come out well, guitar and keys bleed into each other, hi-hat and cymbals are the weakest.

**Time and size, from the research (estimates, nothing measured):** 3-7 minutes for a 4-minute song on the M5's GPU, 15-45 minutes on the CPU alone; weights 1.6-2.6 GB. The owner's "a few minutes" is met only if the GPU path works. **This is the largest unknown in the plan and the reason for a trial first (step T0).**

#### 4.4 The trial (before anything is built in Live Room)

As for the parametric captures: a program of its own, no Live Room, no device, no sound. It answers: do the four models export and run in ONNX Runtime with the Core ML provider on this Mac, in how long, with what peak memory; does the chain's output add up and line up (the tests of section 5); how does it sound to the owner on songs of the owner's choosing. Pass marks proposed: the whole chain in 8 minutes or less at utility priority, 4 GB or less at the peak, the null and alignment tests passed. If the GPU path fails: try MLX on the Mac, or accept a shorter chain. It needs downloads (ONNX Runtime, the weights, a Python environment for the export): each the owner's yes.

### 5. Results

**Lined up to the sample.** Each model wrapper must return exactly as many samples as it was given, at the same place: the STFT's centre padding undone, overlapped chunks cross-faded with a window that sums to one, the converter's delay removed. Then two conversions (to 44.1 kHz and back) and the final subtraction at the song's rate.

**Why the sum is exact, and why that is not enough.** The last part is the Original minus the sum of the others, computed at the song's rate in float, so the parts add up to the Original by construction (float rounding only). But that same subtraction hides a misplaced part: a drum part 30 samples late still "adds up", with the error poured into Other. So two tests, both with made-up audio:

1. **Null test** (`Tests/split_sum.py`): sum of the part files minus the Original; peak below -120 dBFS over the whole length; every file the same length as the Original to the sample.
2. **Alignment test** (`Tests/split_align.py`): the helper has a built-in test engine (`"engine": "test-fir"` in a pack: a fixed, known band-split filter with a deliberate delay and a need for padding, no model file, no ONNX). Its exact output for a made-up input (impulses at known samples, a sweep, noise) is computable in the test, so each part is compared sample for sample with what it must be. This proves the chunking, padding, delay removal and both conversions. With real models installed (skipped otherwise, exit 77 like real plugins): for each part with energy, the peak of its cross-correlation with the Original is at lag 0, and steady noise through the chain shows no rise at the chunk boundaries.

Edge inputs for the same tests: shorter than one chunk, one sample, a prime length, mono, six channels, 22.05 / 44.1 / 48 / 96 kHz, 16-bit / 24-bit / float, silence, DC, a full-scale square.

**Laid in the song as one undo step** ("Split <name> into parts"), when the helper says `ok` and the manifest is `complete`:
- a folder "Parts of <name>" with one track per leaf, each with `backing`, `part`, `stem`, the import's starting `gainDb`, centre pan, and a clip at the Original's place;
- kit pieces in a sub-folder "Drums" (so the drummer's parts fold away);
- the Original's track kept and **muted**, beside the folder.
Undo gives back the song with the Original sounding. The files stay.

**When the result cannot be laid at once.** During a take (`Arrange::locked()`): laid when the take stops. Another song is open: laid when that song is next opened (the manifest is found complete and the song has no tracks for it). The import was undone meanwhile: nothing is laid; redo of the import followed by "Add its parts" lays them from the manifest with no second run.

**Disk.** 32-bit float at 48 kHz stereo is 23 MB a minute per part: a 4-minute song with twelve parts and the Original is about **1.2 GB**, plus about 0.4 GB of in-between files while it runs. Checked before starting against free space less the recorder's headroom (`headroomBytes`, 200 MB): "Splitting this song needs about 1.6 GB free. There is 0.9 GB." Alternatives, with their cost: 24-bit files (0.9 GB; a part that overshoots full scale would clip, so the sum breaks unless such a song falls back to float); FLAC (about half; `Source` would decode thirteen FLAC streams on the loader thread, not measured, and seeking is slower). Recommended: float WAV now, the number said plainly, FLAC as a later saving if disks fill.

**Failures.** Each is one sentence and a next step, never a code: file unreadable or protected; too long; not enough disk; models missing ("Splitting needs the model files. Import the song without splitting, or ..."); a model file damaged; out of memory ("Close other programs, or try when Superior Drummer has a smaller kit loaded"); the helper died (the journal is kept: "Carry on" or "Start again").

**Quit or crash midway.** The helper exits with the app (end of stdin). The job folder's journal lists the stages that finished; their files are whole (written to a temp name and renamed). At the song's next opening the Original's row offers "Splitting stopped at 60 %. Carry on · Start again · Remove". It never resumes by itself: it would be a surprise load at the start of a rehearsal. Carry on starts at the first unfinished stage. Remove deletes the job folder. A job folder with no song for it (the song was deleted) is removed at start-up.

### 6. The mix model

#### 6.1 The options

| | A. Part slots (recommended) | B. Per-track sends per listener inside `StudioMix` | C. Mute by role on the one Song channel |
|---|---|---|---|
| How | Six fixed parts are six more mixer slots; the send matrix that mixes players does the rest | `StudioMix` makes eight stereo mixes itself, one per player's mix, each track with a gain per listener | Not possible: slot 23 is one finished signal; a part cannot be taken out of it after the Song master |
| Per player | Level and mute per part | Level and mute per track (kick alone, lead vocal alone) | - |
| Where settings live | On the player, like every send: band file, scenes, saved players | In each song, per track, per player | - |
| Audio-thread change | `StudioMix`: sum tagged tracks into six extra pairs. `MasterProcessor`: none (six more slots through the same loop) | A new per-listener mixing loop in `StudioMix`; sixteen more channels into `master` | - |
| Width (limit 63) | `master` 62 in, `StudioMix` 16 out. Fits, and uses the last of the room | `master` 66 in: does not fit unless two instrument slots are given up or JUCE's preallocated space is widened again |
| Phone | Six more rows, the existing `send` and `sendMute` commands | New commands and per-song state |
| Limit | Kit pieces, or lead against backing vocals, cannot differ per player | None |

**Decision: A.** It reuses the mixer that is already tested, adds no per-listener code to the audio thread, keeps settings where a player expects them (theirs, the same in every song), and answers the owner's sentence exactly: "matched by instrument". B is the way to go later if per-piece hearing per player is wanted; it is not blocked by A.

#### 6.2 The engine (for audio-engine; architect's review required)

- **Constants.** `maxSlots` 24 to 30. Instrument slots stay 0..22 and `studioSlot` stays 23, so no saved band moves; `Engine::firstPartSlot = 24`, `parts = 6`. Channel ids in a mix: `Engine::partChannelId (p) = -10 - p` beside `studioChannelId = -2`. One predicate, `Engine::isSongChannel (id)`, wherever the code today asks `== studioChannelId` (`setSendPan` refuses, `readMember` forces pan 0, the clean-up of sends for players who left keeps them: `Engine.cpp:1559, 3315, 3333, 3368, 4244`).
- **`StudioMix` outputs: 16.** 0-1 everything, to the Main mix (as today, parts included). 2-3 the Song without parts, to send slot 23 (today that slot is fed from 0-1). 4-15 the six parts, to send slots 24-29. Each `master` input keeps exactly one source, so the graph adds no summing op and no delay op. The interface inputs move up to channels 16-55 (`Engine::studioChannelOf` adds the offset; 56 wide, under 63), so no output shares a channel with a wired input: the node goes on reading the graph's shared buffers without writing them, and the copy-aside of inputs 1 and 2 can go. audio-engine may propose another layout; what is binding is: one source per `master` input, no node over 63, `graph.getLatencySamples()` unchanged, no new copy on a player's feed.
- **`TrackPlan::part`** (-1 or 0..5), set by `Impl::rebuild`. **As built (the owner's change of 2026-12-21):** the Main pair is today's code for every track, a part included (its bus, its sends, the Song master). While the song has a part, each audio track is also added, after its own effects, level and pan and before its bus and the Song master, to its part's pair or, if it is no part, to the Song pair (`StudioMix::tap`). A song with no part: the Song pair is a copy of the Main pair (two channels a block) and nothing else; shown with the node's `Stopwatch` (`docs/realtime-rules.md` 3.14). (As first planned: a part was added to its part pair and to the Main pair and not to its bus or the Song master.)
- **Latency.** As built: every track reads its clips ahead as today (its own effects' delay, its bus's and the Song master's), and on its way to the players' mixes it is held back by the bus's and the master's share (`TapDelay`), so parts, ordinary tracks and the click land on the same sample in the Main mix and in every player's mix: `Tests/backing_latency.py`, with a delaying effect on the Song master, on a bus and on the part. (As first planned: a part read ahead by its own effects' delay only.)
- **Sends and the automatic mute** (`Engine::updateMixer`, message thread). For each active mix and part: if the song has no track of that part, 0 and 0 (the master's loop then skips the slot). Else the listener's `Send` for the part's id if they have one; else **automatic: muted when any instrument of theirs that is in use (not on standby) is of the part's kind** (`InstrumentType` drums, guitar, bass, keys, vocals map one to one; Other is never muted automatically), at 0 dB otherwise. Absent means automatic, so nothing is stored that can fall out of step: a player who switches from guitar to keys hears the guitar part come back and the keys part go, ramped like every send. Once they set it by hand it is a stored `Send` (level, mute; no pan: a part is a finished stereo signal) and stays. The Studio tells the engine which parts the open song has through the same door as `bandSignature`.
- **Meters.** One peak per part pair on the node (the pattern of `inputPeaks`), one reader on the message thread.
- **The Main mix level of the backing** is the tracks' own faders. A folder level ("Parts of <name>" as one fader) can be had with no audio-thread change, as an offset added in `rebuild`; studio-features decides.
- **Solo and mute in the Studio** stay for everyone, as today.

#### 6.3 The cost, said plainly

**As built (the owner's change of 2026-12-21):** a track with a part passes its bus and the Song master like any audio track, in the Main mix and in exports: a limiter or EQ on the Song master does touch the backing. The cost is in the headphones: while a song has parts, a player's mix is given every track after its own effects, level and pan and before its bus and the Song master, so what buses and the Song master do (effects, levels, pans, and what tracks send to a reverb bus) is heard in the room and in exports and not in a player's headphones; a bus or Song master that is muted does silence its tracks there. The way out is one undo step on the folder, **Mix them like other tracks**: the `part`s are cleared, every player hears the whole song after the Song master in the Song channel, and the per-player mutes no longer apply. **Leave each player's part out again** puts them back. (As first planned, and as question 6 of section 8 asked: a part did not pass a bus or the Song master until that step.)

#### 6.4 Phones (companion-sync, mobile-app)

- **`/state`, each player's `mix`:** `song: {db, mutedHere, level}` (slot 23, which a phone cannot reach today; with backing songs it must), and `backing: [{id, part, label, db, mutedHere, auto, inSong, level}]`: six rows, `id` -10 to -15, `auto` true while the player has not set it, `inSong` false when the open song has no such part (the page hides the row). A separate list, not more rows in `sends`: an older page reads `sends` and must not meet ids it does not know.
- **`/state.band`:** `backing: {name, parts:[...]}` and `job: {kind, name, percent, state: "running"|"paused"|"held"|"queued"|"failed", message}`, read only.
- **Commands:** `send` and `sendMute` accept `id` -2 and -10..-15 (today the id must be a member); `sendPan` does nothing for them. Same rules as every send: whole values, last write stays, no undo, saved with the band, allowed during a take (a player's mix is not part of the take).
- **Who may change what.** A player, by the page's convention: the Song level and the six part levels and mutes in their own mix. The Mac only: import, split, cancel, which part a track belongs to, the tracks' levels, "Use as ordinary tracks", the tempo map. Rehearsal speed and key (section 9): proposed for any phone, as `bandPlay` and `countIn` are today, since a drummer learning a part should not need the computer; the owner decides.
- **The page:** under My mix, a "Backing song" group: the parts in the song, the player's own shown muted with "Muted because you play it" until they touch it.
- The Mac's mixer shows the same rows in a player's mix (ux-designer; `MixerPanel` already draws the Song strip from the channel list).

### 7. Band takes and exports

- **Band takes: nothing to build for "kept apart"**; it is how takes are recorded (section 1). To add: a test that proves it (a band take recorded over a backing song of known tones holds none of them), and one sentence where the room is on speakers.
- **The old recorder** (`Mix.wav`) would include the backing. Recommended: leave it and say so in its menu line, or retire it; the owner decides.
- **The room hears the backing**: `StudioMix` out 0-1 is in the Main mix, parts included.
- **Export** (`Impl::exportMix`): the mix is tapped after the Main mix's limiter, so the backing is in it. A tick box "Include the backing song", on by default. Off: the export's own snapshot is built with every track that has `backing` inaudible, and no file is written for them when "each track as its own file" is chosen. Keyed on `backing`, not `part`, so it also works after "Use as ordinary tracks". `Tests/export_same.py` must stay sample-identical for a song with no backing.

### 8. Tempo and bars

**Two ways.**

| | A beat map in the song (recommended) | Warp the song to a steady tempo |
|---|---|---|
| The audio | Untouched | Stretched by a varying amount: artefacts; the parts no longer add up; "as close to the master" is given up |
| What changes | The ruler, the grid, bar numbers, snapping, the click, the count-in, what plugins are told | Nothing in the app; a heavy render in the helper |
| The band playing along | The click drifts with the record, as the record's drummer did | A steady click, a song that no longer feels like the record |

**Decision: a beat map**, as Logic's "Adapt". It is cheap here for one reason: every time in a song is already in samples (clips, notes, markers, the loop), so a map moves nothing. It is only a ruler.

- **Data.** `TEMPOMAP` with one `B` per detected beat (sample position; `bar=1` on downbeats). Between two beats the tempo is constant; before the first and after the last the nearest tempo continues, so the grid reaches back through a count-in. `bpm` on the project stays as the song's usual tempo (the median), for old code paths, old builds and the display. One time signature per song in the first version (the count between downbeats, majority; 3/4, 4/4, 6/8 to choose from); changes of metre later.
- **One class, `studio::BeatMap`** (immutable; `beatAt (sample)`, `sampleAt (beat)`, `barAt`, `bpmAt`; no map: exactly the constant-tempo arithmetic of today). Every place that turns samples into bars asks it: `Ruler`, the Auto grid and snapping in `Arrange`, `PianoRoll`, `TransportBar`, the count-in length in `Studio.cpp:3166-3186`, `Engine.cpp:3212`.
- **The click** (audio thread). The snapshot carries the map (immutable, retired like every snapshot object). The timeline already cuts the device block at exact sample events (`makeBlocks`); each mapped beat becomes such an event, and at it the timeline writes `transport.beats` (a whole number) and `transport.bpm` (the tempo to the next beat). `MasterProcessor` is unchanged and the click lands on the mapped beat to the sample. Plugins go on reading atomics through `Transport::getPosition`; no pointer to the map is put in `Transport`.
- **Count-in.** As long as the first bar's tempo says, and in phase with the song: `beats` already runs up through zero continuously (`Timeline.cpp:637`), and beat 0 is the first downbeat, which is rarely sample 0 of a record. So the count leads into the song's own "one"; a pickup before it shows as the end of bar 0.
- **Loop, MIDI, takes:** in samples, unchanged. Snapping a loop to bars uses the map.
- **The band's tempo.** Today the song and the Stage's tempo follow each other. A song with a map that is on owns the tempo while it is open: the Stage's tempo shows the song's and cannot be typed into ("From the song"), with "Use a steady tempo" to switch the map off (kept, not deleted).
- **Fixing it** (first version): "The one is here" (move which beat is the downbeat), halve / double (the classic mistake), the time signature, off. Each an undo step. Beat-by-beat editing later.
- **Detection.** In the helper, a stage of its own after the split. Recommended by the research: Beat This! (MIT code and weights, about 80 MB, ONNX Runtime; follows drift; no fixed-tempo assumption). It can sit in the release, licence permitting. Fed the Original, or drums plus bass when the split is there. Our own onset-and-dynamic-programming tracker on the drum part is the fallback if a model cannot be shipped.
- **Old songs:** no `TEMPOMAP`, nothing changes; `export_same.py` guards it. An older build opening a newer song shows a steady grid and plays the same audio.
- **Windows:** `BeatMap` and everything above is shared code. The cost is merge traffic: it touches `Ruler`, `Arrange`, `PianoRoll`, `TransportBar`, `Timeline`, files the Windows branch also builds. Land it in one step and merge `devel` into `windows` straight after.

### 9. Slow down and key change (rehearsing only)

| | Stretched copies made by the helper (recommended) | Stretch on the loader thread as chunks load | Stretch on the audio thread |
|---|---|---|---|
| Audio-thread code | None | None | New DSP on the path players hear while they play; FFT work comes in bursts, the worst shape for a 128-sample block |
| Changing speed | Wait about a minute (estimate), then instant for speeds already made | Instant | Instant |
| Quality | The best setting of the engine, offline | Good | Good |
| Disk | A copy per speed and key (kept small: 16-bit, the two most recent per song) | None | None |
| Risk | Low: they are files | Medium: steady extra CPU inside the app while playing | High |

**Decision: copies made by the helper now; the loader-thread way later if the wait annoys. Never the audio thread.** Both use the same design in the app, so nothing is thrown away:

- **Rehearsing at another speed or key is a different snapshot, not an edit.** `Impl::rebuild` builds it: only tracks with `backing` play, from the stretched files, with every position, the loop and the beat map scaled; everything else in the song is left out. The song's file is not changed, nothing is undoable, nothing is saved in it (the precedent is `auditionTake`). The click follows the scaled map.
- **Locked while it is on:** editing (`Arrange::locked()` answers with the reason) and every Record take (the Studio's, the Stage's, the phones' `bandRecord`): "Playing at 80 %. Go back to full speed to record." The band's own recorded tracks are silent and greyed in this state; they were not stretched.
- **Key change** shifts the pitched parts only; drums and kit pieces are stretched in time but never shifted (they sound wrong shifted, and with parts it is free to leave them).
- **Steps offered:** speeds 50 to 100 % in fixed steps, key -6 to +6. Fixed steps keep the cache sane.
- **Monitoring latency:** unchanged; no node, no delay.
- **Engine.** Signalsmith Stretch (MIT) first. The research rates Rubber Band's R3 higher, especially at 50 %, but it is GPL: usable only if Live Room's own licence is settled as (A)GPL (section 1: not decided), or with a bought licence. The owner judges by ear on the trial's output.
- **Honest limit:** each part is stretched alone, so the stretched parts no longer add up exactly; summed they can sound slightly phasey. For rehearsing that is acceptable; it is one more reason nothing recorded ever passes through it.

### 10. Drum charts and chords (last; kept short)

- **A chart is made from a MIDI drum track, never straight from audio.** So the band's own takes, which are already MIDI from the kit, get charts for nothing, and an imported song gets one after transcription. The editable MIDI track comes first, as the owner asked.
- **Transcription** (helper stage): onsets on the separated kit pieces (the split has already done the hard part), strength as velocity, simple rules for open/closed hi-hat, tom height, ghost notes. Laid as a MIDI track "Drums (chart)", muted, the drummer's if there is one (so it can be heard through their kit and edited with drum names). Correcting it by hand is part of the feature, not a failure of it.
- **Notation is a view, not stored:** notes are set against the beat map into bars. Every staff position and notehead is a table in data (the research could not read Drumeo's key from its page; someone with an account should check one chart before the table is fixed).
- **One renderer for three places.** The chart is drawn by a page (SVG, a music font such as Bravura, SIL OFL): the drummer's phone shows it; the Studio shows the same page in an embedded web view; PDF is that page printed. One renderer, not a C++ one and a JavaScript one to keep in step.
- **Protocol:** `GET /chart?kind=drums` returns the chart as JSON (bars with their start and end in samples, events by position in the bar and piece); `band.chartStamp` in `/state` changes when it does, so a phone fetches it once. The page scrolls from `band.position` and `band.playing`, which it already polls, moving between polls by its own clock; a bar cursor needs about 50 ms of accuracy, which this gives. Shown by default on the phone of a player whose instrument is drums.
- **Chords:** `CHORDS` markers under the project (time, name), a lane on the ruler, a line above the bars of the same chart page, transposed with the rehearsal key. Notes of bass, guitar, keys and vocals: Basic Pitch (Apache-2.0) per part into muted MIDI tracks. Models and licences as in the research note.

### 11. Windows

**Shared, unchanged:** the helper's whole pipeline (chain, residuals, STFT, chunking, r8brain, the manifest, the journal, the beat tracker, the stretcher), the job protocol (a job folder, stdout lines, stdin with end-of-file), the project format, the mix model, the beat map, the phone protocol and page.

**Different:**

| | Mac | Windows |
|---|---|---|
| mp3 / m4a decoding | CoreAudio through JUCE | JUCE's MP3 reader; a Media Foundation reader for m4a under `Source/win/` |
| Model runtime | ONNX Runtime with Core ML | ONNX Runtime with DirectML, else CPU (much slower: "a few minutes" may be tens on a PC without a suitable GPU) |
| Low priority | spawn with utility QoS; background by `setpriority (PRIO_DARWIN_PROCESS, pid, PRIO_DARWIN_BG)` | `BELOW_NORMAL_PRIORITY_CLASS`, background mode set by the helper itself, EcoQoS |
| Stop for a take | `SIGSTOP` / `SIGCONT` | suspend the process's threads (or a job object's CPU cap) plus the `pause` line |
| The app has gone | end of stdin | end of stdin, plus a job object that kills on close |
| Memory pressure | the system's pressure notification | `CreateMemoryResourceNotification` |
| Where it sits, signing | in the bundle, signed by `deploy.sh` | beside the `.exe`, in the installer |
| PDF | the web view's own PDF | WebView2's print to PDF |

The helper is a new CMake target in the shared `CMakeLists.txt`: it must configure on both from its first commit (the CPU provider on Windows to begin with), with the platform lines under `Source/win/` and `Source/mac/`. Tell the Windows session before the target lands.

### 12. Steps and owners

Order by the house rule (architect plans, ux-designer designs, beginner-advocate reviews, owners build, qa-tester tests, beginner-advocate's final pass). Engine before any control is drawn.

| Step | Who | What | Depends on |
|---|---|---|---|
| T0 | audio-engine, qa-tester | The trial (4.4): the chain outside Live Room; time, memory, null and alignment; files for the owner to hear | the owner's yes to the downloads |
| D1 | ux-designer | The design: Import a song (menu, a file dropped on the Studio), "New song or this song", the Experimental label, the job row (running, paused, held, failed, carry on), the parts folder, the Part chooser, the backing rows in a player's mix (Mac and phone), the export tick box, the words. Updates `Design/05-studio.md`, `Design/04-mixer-and-phone.md` | - |
| D2 | beginner-advocate | Review of D1 | D1 |
| M1 | studio-features | The model: `IMPORT`, `backing`, `part`, `stem` with the rules of section 2; the edit group; "Use as ordinary tracks"; export's tick box in the model | - |
| H1 | audio-engine | The helper, part 1: the target, decode, convert, loudness, the job protocol, cancel, the test engine | the owner's yes to r8brain |
| J1 | studio-features | `MediaJobs` in the app: start, watch, cancel, lay the import as one step, new song or open song, failures as sentences | M1, H1 |
| E1 | audio-engine | The mix model (6.2): `StudioMix`'s outputs, the part slots, sends, the automatic mute, meters | M1 |
| R1 | architect | Real-time review of E1; `docs/architecture.md` sections 1-3 and 7, `docs/realtime-rules.md` (a new 3.14), `docs/protocol.md` brought up to date | E1 |
| C1 | companion-sync | `/state` (`song`, `backing`, `job`), `send` and `sendMute` for the new ids | E1 |
| P1 | mobile-app | The "Backing song" group in My mix; the job line | C1, D1 |
| U1 | ux-designer (desktop UI) | The Studio's and the mixer's parts of D1 | J1, E1 |
| H2 | audio-engine | The helper, part 2: ONNX Runtime, packs, hashes, the chain, the journal and resume, the memory ceiling | T0 passed |
| G1 | audio-engine | The governor (4.2) and `holdNow` in `record` / `recordBand` | J1 |
| J2 | studio-features | Split: start, lay the result as one step (and later, when it cannot be laid at once), disk check, carry on / start again | H2, J1 |
| Q1 | qa-tester | The tests below; the benchmark on the interface | each step |
| B1 | beginner-advocate | Final pass on import, split and the mixes | all above |
| T1-T3 | audio-engine, studio-features, ux-designer | Tempo: `BeatMap` and the click (audio-engine, with R2 review); ruler, grid, piano roll, transport (studio-features); the beats stage in the helper; the fixes | H2 |
| S1-S2 | audio-engine, studio-features, companion-sync, mobile-app | Rehearsal speed and key: the stretch stage; the rehearsal snapshot and its locks; the control on the Mac and the phone | T1 |
| K1-K3 | studio-features, companion-sync, mobile-app, ux-designer | Charts and chords | T1 |

plugin-host has no step: no plugin is hosted in the helper. It is asked one question in G1: whether Superior Drummer or Neural DSP react badly to a stopped process sharing the GPU (not expected).

**M1, H1, E1 and D1 can start at once and in parallel**; E1 needs no model.

**Who may touch which files** (other sessions are in this checkout): `Source/Media/` (new: the helper and `MediaJobs`) audio-engine and studio-features by file; `Timeline.*`, `Engine.*` audio-engine only; `Project.*`, `Arrange.*`, `Studio.cpp` studio-features, with audio-engine's part of `Studio.cpp` (`rebuild`, `record`) agreed line by line as in stage 4; `Remote.*` companion-sync; `Assets/remote.html` mobile-app.

#### Tests (all in `Tests/`, made-up audio only, never the band's takes or its data folder; one test copy at a time)

The helper is a command-line program, so most of these need no test copy, no device and make no sound.

| Test | Proves |
|---|---|
| `import_formats.py` | wav / aiff / flac at four rates and three depths, mono and stereo; mp3 and m4a made at test time from made-up audio with the Mac's own `afconvert`; length right to the sample; an impulse stays at its sample for lossless files; a sweep through the converter shows no alias above the pass mark |
| `split_sum.py`, `split_align.py`, `split_edges.py` | Section 5 |
| `split_cancel.py`, `split_resume.py` | Cancel leaves the Original and no job folder; the helper killed by its process id mid-stage, and the test copy killed mid-split, both come back with "Carry on" and finish with the same files as an uninterrupted run |
| `split_fail.py` | Each error code and its sentence: no space (through `LIVEROOM_STUDIO_HEADROOM_MB`), a model file with one byte changed, a missing pack, an unreadable file |
| `split_undo.py` | One step for the import, one for the split; undo and redo; a result arriving during a take is laid after it; arriving while another song is open is laid when the song is opened |
| `split_governor.py` | With a made-up band and a test engine stage that burns CPU: Record take stops the helper before the count-in (process state), Stop lets it go; a made-up signal on a player pauses it; quiet for 20 s resumes it; the helper is gone within a second of the test copy being stopped by its process id |
| `backing_parts.py` | A hand-made song of six tracks, each a different tone, each a different part; a made-up band of the five kinds. By the tones found in each mix: every player's own part is absent from their mix only; `sendMute` from a phone overrides it; switching the live instrument moves the automatic mute; the Main mix has all six; **a band take recorded over it contains none of the tones**; export with and without the tick box; "Use as ordinary tracks" puts all six in every Song channel |
| `backing_latency.py` | Impulses on a part track and on an ordinary track, with a delaying effect on the Song master, land on the same sample in the Main mix and in a player's mix |
| existing, rerun by the builder of E1 | `track_input_record.py`, `track_input_monitor.py`, `track_input_shared.py` (the node's channels move), `track_input_heap.py` (no heap call), `export_same.py` (a song with no backing is sample-identical), `mixer_tab.py`, `--test-mix` |
| `phone_backing.py` | The new `/state` fields; `send` and `sendMute` on the new ids; `sendPan` does nothing; an old page's requests still work |
| Tempo | `--test-beatmap` (no device: there and back, in order, beyond both ends); `--test-click` extended: every click within a sample of its mapped beat, across a loop and a jump, the count-in in phase; `tempo_detect.py`: made-up drum tracks with a programmed drift, in 3/4 and 4/4, beats within 10 ms |
| Rehearsal | lengths, pitch within a few cents on a tone, drums not shifted, Record take refused with its sentence from all three places, the graph's latency unchanged, back to full speed restores the place |
| At a milestone, by qa-tester, with the owner's OK for the interface | The benchmark: late blocks and the callback's longest time with `LIVEROOM_PROBE`, a band-sized session at the band's buffer size, with the helper idle, paused, stopped, and (for the later switch) running in the background. Thread sanitizer and heap count after E1 and T1, as after every audio-thread change |

#### What I will review for real-time safety

1. **E1.** The node widths (62 and 56 of 63) with their `static_assert`s; one source per `master` input, `graph.getLatencySamples()` unchanged, no new copy on a player's feed; the new branch in `renderTrack` (no allocation, no lock, no read of anything but the snapshot and the track's own state); a song with no part costing what it costs today; gains reaching the audio thread only as a snapshot or as the send atomics; the part meters' single reader; parts and ordinary tracks on the same sample.
2. **G1.** Nothing of `MediaJobs` reachable from the audio thread or the recorder thread; `holdNow` never waits (a signal, not a handshake); the watcher thread's shutdown; no path where a take starts with the helper running.
3. **T1.** The map in the snapshot is immutable and retired like the rest; nothing in `Transport` but atomics; beats as block cuts do not multiply the graph's calls beyond a few a second; the click at a loop's wrap and after a jump.
4. **S1.** Only a snapshot changes; thirteen more `Source`s on the loader thread keep up after a jump (the existing "loaded before go" rule covers the start).
5. **H1/H2** are not audio-thread code, but I will read the app's side for one thing: no decode, hash or file copy on the message thread.

### 13. For the owner to decide

1. **Start the trial (T0)?** It needs downloads, each to be named with its source and size when asked for: ONNX Runtime, the model weights, a Python environment used once to turn the weights into `.onnx`.
2. **Which weights.** The research's "best quality" chain rests on files whose licences are unclear or non-commercial (the 6-part model has no licence grant at all). You said personal use is fine; confirm for these four by name when the trial lists them. They stay in your data folder, never in the repository or a release.
3. **What friends who download a release get:** no splitting (import only), or the smaller chain whose weights say MIT (vocals, lead/backing, a 4-part model: no guitar, keys or kit pieces), with the same caveat about what those were trained on.
4. **Live Room's own licence** (still open from the Windows plan). It decides whether Rubber Band (GPL) can be the stretch engine.
5. **Six parts per player: Drums, Bass, Guitar, Keys, Vocals, Other.** Lead and backing vocals are separate tracks in the Studio but one "Vocals" in a player's mix. Two singers who each want the other's line need more (option B, or a seventh part by widening JUCE's fixed space again). Enough for now?
6. **Backing parts play beside the Song master** until "Use as ordinary tracks" (6.3). Acceptable? **Answered by the owner, 2026-12-21: no.** Parts are mixed like any recorded track; only the players' headphones take the tracks before buses and the Song master while a song has parts (6.3 as built).
7. **A player's backing levels and mutes are theirs in every song** (not per song). Right?
8. **The helper pauses whenever the band is heard**, so a split started mid-rehearsal moves only in the breaks. Or should it try to run while you play, once measured safe?
9. **About 1.2 GB of disk for each split 4-minute song.** Fine, or is the FLAC saving worth building early?
10. **An imported song starts turned down** to sit with the players (same amount on every part). Or as loud as mastered?
11. **A song with a detected tempo takes over the Stage's tempo and click while it is open.** Right?
12. **Rehearsal speed and key from any phone,** or the computer only?
13. **The old recorder's `Mix.wav` would include the backing.** Leave it and say so, or retire the old recorder?
14. **Limits:** split up to 20 minutes, import up to 60. Fine?
15. **Drumeo's key:** can you photograph or describe one Drumeo chart and its key, so the table is set from the real thing?

### 14. Not checked

- No model was run. The times, memory and sizes are the research's estimates.
- Whether ONNX Runtime's Core ML provider takes the RoFormer graphs whole or falls back to the CPU in pieces (the trial).
- What a stopped or backgrounded helper does to the audio callback on the UMC1820 with Superior Drummer and Neural DSP loaded (the benchmark).
- Which Mac this is beyond "M5, 16 GB": a fanless one changes the heat argument.
- JUCE 9.0.5's `WindowsMediaAudioFormat` and m4a; JUCE's MP3 reader's handling of encoder delay; CoreAudio's for mp3 (it does not matter for lining up the parts, which are all made from the one decoded Original, only for two machines decoding the same file a few hundred samples apart).
- How `StudioMix`'s new channel layout looks in the graph's render sequence (audio-engine, in E1, with the heap test).
- Whether the phone page tolerates the new fields (it should: it reads what it knows) and what `Arrange`'s views need for an edit group.
- r8brain's, Signalsmith's and Bravura's licence texts were not re-read today.
- The exact predicate for "an instrument in use" in the automatic mute (audio-engine names it in E1).

---

# Appendix B: the ux-designer's design

## Stem split: the screens and words (ux-designer, 2026-12-21)

Design only, in words and ASCII. Nothing in the repo was changed, nothing built or run, no mock-up drawn. To be folded into `docs/stem-split-plan.md`, and later to become a revision of `Design/05-studio.md` (Revision U, say), with a mock-up made from `Design/mockups/studio-track-inputs.html` (S1 style plus Revision T).

Read for this: `.claude/CLAUDE.md`, `docs/product-direction.md`, `docs/glossary.md`, `Design/02-direction.md` (menu bar 1.2, shell 1.3, colours 3.1, components 6.2, states 7), `Design/05-studio.md` (sections 8, 11, 12, 14, Revisions 2 to 2d, S1, T), `Design/06-studio-lower.md` (sections 6 and 7), `Design/04-mixer-and-phone.md` (Song strip 1.4.4, phone tabs 2.1), `docs/architecture.md` section 3 (Studio audio reaches each mix as one channel, slot 23), `docs/competitive-research.md` section C, and in the notes folder: the owner's answers (binding), the three research notes. `architect-stem-split.md` was not there when this was written: where the engine is assumed below, it is marked, and the architect's plan wins.

Facts from the code that shape this (read, not run): the menu bar is File, Edit, View, Track, Transport, Window, Help (`MainComponent::getMenuBarNames`); a song has one `bpm` and one `beatsPerBar` (`Project.h`), no tempo map and no bar-1 offset; there is no file import or file drop in the Studio; each player's mix gets all Studio audio as one channel with one level (slot 23), so no player can mute one track of the song in their own headphones today.

Status marks as in `05-studio.md` Revision 2: **Built**, **Backed**, **Needs building: who**. Almost everything here is Needs building. Nothing marked so may be drawn in the app until its engine part exists (CLAUDE.md).

---

### U0. Words first: why "Separate", not "Split"

The Studio already uses **Split** for cutting a clip: the **Split tool** (key 4), **Split at playhead** (Cmd T), "Split at (position)" in the clip's right-click menu. "Split into stems" next to "Split at 1:04" in the same menu would be two meanings of one word, which the glossary rule forbids. Ableton ("Separate Stems"), Pro Tools ("Stem Separator"), Cubase and Studio One ("Separate Stems") use **Separate**. The plain musician's object is "the instruments".

- The command: **Separate instruments...**
- What it makes: **backing tracks**, in a folder whose kind is **BACKING**. The help line says "(stems)" once, for those who know the word; "stems" is otherwise only in Export, where it already is.
- One part of the original, matched to a player: **part** ("Hear the original drums", "Mason's part").

Owner may prefer "Split into stems" (their own words): open question 1.

---

### U1. Where "Experimental" lives, and how it is marked

Three places, one list of commands, no nagging.

1. **A menu bar menu, Experimental**, between Transport and Window. Every experimental command is in it with its shortcut (direction 1.2: the menu bar is the reference list). Its items are disabled outside the Studio, as other tab-bound items are.
2. **A flask button in the Studio toolbar**, icon only (S1 toolbar style), just left of Export. A click drops the same menu under it. Tip: "**Experimental**. Separate a song's instruments, find its tempo. Results may not be perfect." This is the visible "section" in the Studio the owner asked for, without a new panel.
3. **Settings > Experimental**, a page of the one Settings window: the downloaded separation files (name, size, licence, Remove), and the space they take. Nothing to switch on: the commands are always there.

```
 Experimental
 ─────────────────────────────────────────────
  Separate instruments...                         (selected audio clip)
  Find tempo and bars                             (selected audio clip)
  Make the playhead bar 1
  Half tempo
  Double tempo
 ─────────────────────────────────────────────
  Practice speed  >           (phase 2: not drawn until built)
  Key  >                      (phase 2)
  Drum chart          C       (phase 3, lower zone)
  Chords              Shift C (phase 3, a lane under the ruler)
 ─────────────────────────────────────────────
  Separation files...         (Settings > Experimental)
```

**How results are marked.** A small flask glyph (14 px, `--lr-text-3`, no colour: orange means "fix this" and nothing is wrong) on:
- the BACKING folder's header, after its name;
- the inspector of any backing track, with one sentence: "Separated by the computer: traces of other instruments can remain.";
- the drum chart and chords lane headings (later phases);
- the title row of each experimental sheet, as an outlined tag **EXPERIMENTAL** in the status-word style (like **ALSO LEE'S**).

Its tip everywhere: "**Experimental**. Made by the computer from the song. It may be wrong in places: check by ear." No banner, no dialog, no "Don't show again". It is said where the result is, and only there.

| Control | Status |
|---|---|
| Experimental menu, toolbar flask, Settings page | Needs building: studio-features (menu rows on `commandRows`), ux-designer (flask icon) |

---

### U2. Import

#### U2.1 Two doors

- **File > Import audio...** (Shift Cmd I; the direction lists "Import audio or MIDI...": keep "Import audio..." until MIDI import exists). Opens the macOS file chooser (WAV, AIFF, MP3, M4A/AAC, FLAC). Then the import sheet (U2.2). Import is not experimental: only what follows it is.
- **Drag a file in** from the Finder:
  - onto a lane or an empty part of the timeline of a song that has something in it: it goes into **this song**, on a new audio track (FILES) at the drop point (snapped to the grid if snap is on). No question: the drop answered it. While dragging, the lane under the pointer gets the selection outline and a tag follows the pointer: "Everlong.mp3 · new track at bar 9" (direction's drag state).
  - onto the empty song, or onto the song tabs: the import sheet, as from the menu.
- Glossary: "Import" is banned only for amp sounds ("Add amp sounds..."). Here it is the word every DAW user expects; the glossary row says so.

The file is copied into the song's folder and converted to the song's sample rate without asking ("Reading Everlong.mp3..." with a bar in the help line's message area; long files take a few seconds). A file the band's own device rate already matches is copied as it is.

#### U2.2 The import sheet (drops from under the toolbar, as Export does)

```
 ┌ Import Everlong.mp3 ─────────────────────── 4:10 · 44.1 kHz ┐
 │  Put it in   ( ) This song  Quiet 8856                      │
 │              (•) New song   Everlong                        │
 │                                                             │
 │  [x] Separate instruments            ⚗                      │
 │  [x] Find tempo and bars             ⚗                      │
 │                                          Cancel   [Import]  │
 └─────────────────────────────────────────────────────────────┘
```

- **Put it in**: the owner's "asked at import". Default **New song** when the open song has a take or a clip; **This song** when it is empty. When the open song is empty and still has its automatic name, the question is not asked: it goes there and the song takes the file's name (open question 4).
- **New song** is named after the file (without the extension), editable in the field.
- **Separate instruments** ticked by default: separating is what this is for (the owner's four uses all need it). Ticked, Import is followed by the Separate sheet (U3.2) for the new clip, where Return starts it.
- **Find tempo and bars** ticked for a new or empty song. For a song that already has a take, it is unticked and greyed, with the tip "This song keeps its tempo, 120: its takes were played to it." (U5.4).
- Return imports, Escape cancels. Cancel leaves nothing behind.

#### U2.3 The empty Studio (a beginner's first sight)

S1's empty song stays as it is (the big **Record take**, one card per player, click, count-in, tempo, **+ Track** at the lower right) and gains one quiet line under the player cards:

```
          ( ● RECORD TAKE )
       The whole band, in one press.
   [Mason  drums]  [Yash  electric]  [John  bass]
    Click on · 1 bar count-in · 120 bpm

    Play along to a song:  [Import audio...]   or drop it here
                                                      + Track
```

- **Import audio...** is a plain (not lit) button: Record take stays the one big thing.
- While a file is dragged over the empty song, the whole area gets the selection outline and the line reads "Drop to play along to Everlong.mp3".
- Revision T's "nobody in the band yet" screen gets the same line under its two cards. With nobody in the band there is no one to mute a part for; everything else works.
- Help line on the button: "**Import audio**. A song to play along to. It can be separated into its instruments, so each player can leave their own part out. Shift Cmd I".

#### U2.4 After import (this song, dropped on a lane)

The help line's message area offers it once, with a button: "Everlong.mp3 imported. **Separate instruments...**" It goes away with the next message. It is never a dialog.

| Control | Status |
|---|---|
| File > Import audio..., the chooser, the sheet | Needs building: studio-features (copy into the song folder, rate conversion, new FILES track, one undo step "Undo Import") |
| Dropping a file on a lane, on the empty song, on the song tabs | Needs building: studio-features (`FileDragAndDropTarget` on the arrange and `StudioEmpty`) |
| "Play along to a song" line on the empty song | Needs building: studio-features |
| Help text "A track for files: drag a song file onto it" (T10, already written) | Becomes true with the drop above; until then it must not ship |

---

### U3. Separate

#### U3.1 Where the command is

- **Clip right-click**: **Separate instruments...** after Split at, with the flask glyph at the right of the row. Shown on any audio clip (an imported song, a band take, a bounced mix). On a MIDI clip it is not in the menu.
- **Experimental menu** and the **toolbar flask**: acts on the selected audio clip; disabled with none selected (tip: "Select an audio clip first: the song you imported").
- **Offered after import**: the sheet's tick (U2.2) or the one-time help line button (U2.4).
- No shortcut by default (Settings > Shortcuts can give one).

#### U3.2 The sheet

One sheet. All ticked. One question (which parts); quality is not asked: the owner chose best quality, and a choice there only raises "which is better?".

```
 ┌ Separate instruments   EXPERIMENTAL ────────── Everlong · 4:10 ┐
 │  [x] Vocals                      Mason, Yash                   │
 │  [x] Backing vocals                                            │
 │  [x] Drums                       Mason                         │
 │      [x] Kick, snare, toms, hi-hat, ride, crash as own tracks  │
 │  [x] Bass                        John                          │
 │  [x] Guitar                      Yash          (one track for  │
 │  [x] Keys                                       all guitars)   │
 │  [x] Other                                                     │
 │                                                                │
 │  About 5 minutes · needs 1.3 GB · you can keep playing         │
 │                                       Cancel   [Separate]      │
 └────────────────────────────────────────────────────────────────┘
```

- The grey names at the right are the players whose own part it is: their headphones will leave it out (U4). Only shown with a band.
- **Unticked parts are not thrown away**: they go into **Other**, so the tracks always add up to the original (research section 3: every step keeps a residual). Help line on a tick: "**Keys**. Unticked: the keys stay in Other."
- **Kit pieces**: ticked by default (the owner: "all of them"). Ticked, Drums becomes a folder of Kick, Snare, Toms, Hi-hat, Ride, Crash and **Rest of kit** (what is left: room, percussion). Its M and S act on the whole kit, so muting the drums in a mix is still one thing. Unticked: one Drums track.
- **Guitar** says once, in grey, "(one track for all guitars)": no model found separates two guitar players (U4.4). Electric and acoustic apart is left out of phase 1 (the model needs a memory test on 16 GB: research section 2).
- **Time** comes from the speed measured on this Mac the last time ("About 5 minutes"); the first time "A few minutes". **Space** is worked out from the length and the parts ticked.
- Return separates, Escape cancels.

#### U3.3 The first time: the separation files

When the files are not on this Mac, the sheet grows one block above the buttons and the button becomes **Download and separate**:

```
 │  Separating needs these files, downloaded once (2.6 GB):        │
 │    Vocals          Mel-Band RoFormer (Kim)        450 MB  MIT     │
 │    Backing vocals  BS-RoFormer karaoke (becruily) 600 MB  For personal use │
 │    Instruments     BS-RoFormer SW, 6 parts        670 MB  For personal use │
 │    Kit pieces      MDX23C DrumSep                 400 MB  For personal use │
 │  From huggingface.co · kept in Settings > Experimental          │
 │                            Cancel   [Download and separate]     │
```

- Name, what it does, size, licence, said plainly, one row each. The exact list, sizes and host are the architect's (these are the research's recommendation A; sizes marked [E] there are estimates and must be replaced by real ones).
- **For personal use** (grey tag, not orange) where the makers allow only non-commercial use or state no licence. Its tip: "**For personal use**. Its makers allow practice and your own recordings, or did not say. Do not release music made with it." MIT rows show **MIT** with "Free to use, credited in Credits".
- Pressing the button is the user's consent to the download, said on the button itself. Download and separation then run as one job (U3.4): "Downloading separation files · 1.1 of 2.6 GB", then "Separating".
- If the internet is down: U7.
- The files never ship inside the app (the owner: kept out of releases).

#### U3.4 Progress, Cancel, keep working

The shell strip may not take anything new (direction 1.3), so progress has two homes, both in the Studio:

1. **On the clip being separated**: a thin bar along the clip's foot in `--lr-text-2`, and in the clip's name row "Separating 42%". The clip can still be played, moved and muted; it cannot be deleted or split while it runs (tip says why: "Wait until it is separated, or cancel it").
2. **In the help line's message area** (right end, direction 1.3, where messages live), from any tab: "⚗ Separating Everlong · 42% · 3 min left  [Cancel]". A click on the text goes to the clip.

```
 footer:  Pointer: click a clip to select it ...        ⚗ Separating Everlong · 42% · 3 min left  [Cancel]
```

- Everything else keeps working: playing, the band's headphones, editing, other songs. The job runs at low priority off the audio thread (architect, D4 of the research).
- **One job at a time.** A second request waits: "⚗ Everlong, then Song 2 (waiting)".
- **Cancel** stops it at once, deletes what it made, and changes nothing in the song: "Separation cancelled. Nothing was changed."

#### U3.5 While a take is recorded

The job pauses when Record take starts, and goes on at Stop, by itself. No question; recording is never blocked or delayed by a separation.
- Message area while paused: "⚗ Paused while recording · Everlong 42%".
- If the architect's dropout measurement shows the job hurts the sound while the band only plays (not recording), the same pause applies whenever the song plays; the words become "Paused while playing".

#### U3.6 Finished

Placed directly under the source track, as Cubase does, and as the brief asks:

```
  ▸ EVERLONG        FILES · ORIGINAL                 [M lit] S       (muted)
  ▾ EVERLONG ⚗      BACKING                              M  S
      VOCALS        BACKING  NOT IN MASON'S, YASH'S       M  S
      BACKING VOC.  BACKING                               M  S
    ▾ DRUMS         BACKING  NOT IN MASON'S               M  S
        KICK        BACKING                               M  S
        SNARE / TOMS / HI-HAT / RIDE / CRASH / REST OF KIT
      BASS          BACKING  NOT IN JOHN'S                M  S
      GUITAR        BACKING  NOT IN YASH'S                M  S
      KEYS          BACKING                               M  S
      OTHER         BACKING                               M  S
```

- **The folder** is named after the source (the file's name, or the track's), its kind word **BACKING**, the flask after the name. Open by default; the Drums sub-folder closed by default (a beginner sees eight rows, not fourteen).
- **Tracks** named Vocals, Backing vocals, Drums (Kick, Snare, Toms, Hi-hat, Ride, Crash, Rest of kit), Bass, Guitar, Keys, Other, each in its instrument's identity colour (Settings > Appearance: Drums, Bass, Guitar, Keys, Vocals, Other) and with its instrument icon. Unticked parts make no track.
- Each is a track of no player with no input: R greyed, as a FILES track (Revision T). Its mini chain begins **BACKING** where a player's says WET and an audio track says INPUT 1 or FILES.
- **The original** is kept, muted (M lit blue), its kind **ORIGINAL**; tip: "**Everlong**. The original, muted: its separated instruments play instead. Unmute it to compare (mute the folder then)."
- **Clips line up with the source clip** sample for sample, with its trims, fades and gain copied.
- **One undo step**: "Undo Separate instruments" removes the folder and unmutes the original. The files stay in the song folder until the song is cleaned up, so Redo works.
- **Message**: "Everlong separated: 13 tracks. Each player's own part is left out of their headphones." (without a band: "Everlong separated: 13 tracks.")
- The first time ever, the inspector opens on the folder (closed afterwards as usual) with the experimental sentence (U1) and the two lines of U4.3.

| Control | Status |
|---|---|
| Separate instruments in the clip menu, Experimental menu, flask | Needs building: studio-features |
| The sheet, parts, kit pieces tick, time and space lines | Needs building: studio-features; time from a measured speed: architect |
| Separation files block, download, Settings > Experimental | Needs building: architect (which files, host, checks), studio-features |
| The job: low priority, one at a time, Cancel, pause while recording | Needs building: architect, audio-engine (dropout measurement: qa-tester) |
| Progress on the clip and in the message area | Needs building: studio-features |
| BACKING folder, tracks, colours, ORIGINAL muted, one undo | Needs building: studio-features (folders, muting and undo exist: Built) |

---

### U4. Each player leaves their own part out

The owner: each player's own part is muted in their own mix, automatically, and changeable on their phone. This is per mix, not for everyone: muting the drums for Mason does not take them out of Yash's headphones.

**Engine: Needs building (architect, audio-engine).** Today all Studio audio is one channel per player's mix (slot 23). This needs each backing track to reach each player's mix with its own on/off, while the Song strip keeps its one level. The screens below must wait for it.

#### U4.1 The rule (automatic)

- Each backing track has a **part**: drums, bass, guitar, keys, vocals, or none (Backing vocals, Other, Rest of kit... are none; the kit pieces follow their Drums folder).
- A player's mix leaves out the parts their **live** instruments play: a kit (electronic or not) leaves out Drums; a bass, Bass; an electric or acoustic guitar, Guitar; keys, Keys; a vocal microphone, Vocals. Mason (drums and vocals) loses Drums and Vocals; Yash (electric, vocals) loses Guitar and Vocals; John (bass) loses Bass.
- It follows the live instrument: when John makes their guitar live instead of the bass, their mix brings Bass back and leaves Guitar out. A player's own switch (U4.3) overrides the rule for that part until the song is closed (open question 6).
- Backing vocals are never left out automatically (nobody can tell who sings the harmony).
- The Main mix and takes never contain backing (takes are tapped before any mix: Built). Speakers: backing plays in headphones only, the existing "The song plays only in headphones" state.

#### U4.2 The track header and inspector (Studio)

- Status word after the mini chain, grey, the pattern of **ALSO LEE'S**: **NOT IN MASON'S** (two: **NOT IN MASON'S, YASH'S**; three or more: **NOT IN 3 MIXES**). Tip: "**Not in Mason's headphones**: Mason plays the drums. Mason brings it back on their phone, or on the Mixes tab."
- Inspector, a row **Left out of**: "Mason's mix (drums), Yash's mix (vocals)" with the Mixes link, as other readings link to their home.
- Muting the track (M) still mutes it for everyone: M is the Studio's.

#### U4.3 The Mixes tab (the desktop home of the switch)

In a player's mix the **Song** group (1.4.4 of `04-mixer-and-phone.md`) keeps its one Song strip and its fader, and gains, above the fader, one row per backing part, each with a letter **M** in the existing meaning **Muted in this mix**:

```
   SONG
  ┌────────────┐
  │ Vocals   M │  <- lit blue: Yash sings
  │ Backing  M │
  │ Drums    M │
  │ Bass     M │
  │ Guitar   M │  <- lit blue: Yash plays it
  │ Keys     M │
  │ Other    M │
  │   ┃ fader  │
  │  -6.0 dB   │
  │   Song     │
  └────────────┘
```

- Only when the song has backing; otherwise the Song strip is as now.
- Tip on a lit M set by the rule: "**Guitar**. Muted in Yash's mix: Yash plays guitar. Click to hear the original guitar."
- One level per part per player (the drummer wanting more bass stem) is later (research D3: the 24-slot mixer and the 8-mix limit). Not drawn.

#### U4.4 Two guitarists, one guitar track

Each guitarist's own mix leaves Guitar out, and each hears the other live. What is lost: the original's second guitar part in each guitarist's ears. Said once, in the tip of the Guitar M and the sheet's "(one track for all guitars)": "The original's guitars are on one track: leaving it out leaves out every guitar." A player who wants the other part back turns their M off and hears their own part twice. A quieter level instead of off is the better answer and comes with per-part levels (later). Backing vocals and a lead singer who also sings harmony work the same way.

#### U4.5 The phone

On **My mix**, under the player's channels, a **Song** block when the song has backing:

```
  SONG
  Hear the original drums          ( off )
  Hear the original vocals         ( off )
  ▸ Every part                      (7)
```

- One switch per part the rule left out for this player, worded positively ("Hear the original drums"), off by default, 44 px rows. Turning it on puts the part back in this player's headphones only.
- **Every part** opens the full list with the M of each (the same "mute in my mix" M the phone's channel rows have), for a player who also wants, say, the keys out.
- A player can change only their own mix, as now (`docs/protocol.md`).
- Learning a part: "Hear the original bass" on; for the part alone, S on the desktop (solo is everyone's, so it stays on the Mac).

| Control | Status |
|---|---|
| Part of a backing track; the per-mix rule; following the live instrument | Needs building: architect (data, mix model), audio-engine |
| NOT IN NAME'S, Left out of row | Needs building: studio-features, after the engine |
| Song strip part rows with M | Needs building: audio-engine, then the Mixes tab (ux-designer, studio-features) |
| Phone Song block, switches, Every part | Needs building: companion-sync (protocol: per-part mute per mix in `/state`), mobile-app |

---

### U5. Tempo and bars from the song

**Engine: Needs building (architect, audio-engine, studio-features).** A song has one tempo today. A played song drifts, so the bars need a tempo map (one tempo per beat, from the beat tracker, lightly smoothed: research A), a bar-1 position, the ruler, grid, snap, click and count-in following it, and MIDI placed by bars staying correct.

#### U5.1 What happens

With **Find tempo and bars** ticked (U2.2), or from the Experimental menu on a selected clip, after the import (seconds, not minutes), the song's bars follow the imported song:
- The ruler's bar lines follow the found beats; the click and count-in follow them.
- The toolbar's tempo reads the song's average with a tilde, **~126**, when it varies; its tip: "**Follows Everlong**: 124 to 128 bpm. Type a tempo for a steady one." Typing a tempo makes it steady again (one undo step), as today. A steady song shows **126** as now.
- The time signature is found from beats between downbeats; shown in the signature field as now and changed there.
- Message: "Tempo ~126, bar 1 at 0:02.4. Not on the first beat? Drag the 1 in the ruler."
- The imported audio is never stretched to fit (MainStage's warning: following a tempo costs quality). The bars move to the music, not the music to the bars.

#### U5.2 Correcting bar 1

```
  bars │ -1      │ [1]      2        3        4
       │         │  ▲ drag the 1 to the first beat of the song
```

- A **1** flag in the bars ruler at bar 1, drawn as a small lit tab. Drag it: it snaps to the found beats (Cmd-drag: free, to the sample). The bar lines shift with it. The audio before bar 1 (a pickup, a count-in on the record) sits in bars 0 and -1, drawn dimmer.
- Right-click in the bars ruler: **Make this beat bar 1**; Experimental menu: **Make the playhead bar 1**.
- **Half tempo** / **Double tempo** (Experimental menu, and the tempo field's right-click): for the commonest mistake, counting in half-time or double-time.
- Every one is one undo step.

#### U5.3 Beats that are wrong in the middle

Left out of phase 1: no beat-marker editor (Logic's Smart Tempo Editor). The help says: "Bars wrong in one place? Type a steady tempo instead." Open question 7.

#### U5.4 Into a song that has takes

Its tempo is kept: the band's takes and MIDI were played to it. Find tempo and bars is greyed in the sheet with the tip "This song keeps its tempo, 120: its takes were played to it." From the Experimental menu on such a song it is refused with the same words.

| Control | Status |
|---|---|
| Beats and downbeats found, tempo map, bar-1 position | Needs building: architect (format), audio-engine (Beat This! via ONNX Runtime) |
| Ruler, grid, snap, click, count-in following the map; ~126 in the tempo field | Needs building: studio-features, audio-engine |
| The 1 flag, Make this beat bar 1, Make the playhead bar 1, Half / Double tempo | Needs building: studio-features |

---

### U6. Later phases, briefly

#### U6.1 Practice speed and key (phase 2; rehearsing only)

- **Practice speed** (50% to 100%, steps of 5) and **Key** (Down 6 to Up 6, "Up 2", "Down 1"): in the Experimental menu, and, while either is not at 100% / 0, as one lit pill in the Studio toolbar after the counter, "**75% · Up 1**"; a click opens both, a click on its x puts both back. On the phone's **Song** tab: the same two, for whoever runs the song from there (open question 8: may any player change them?).
- Not "Transpose": that is the amp's word (glossary). Not "time stretch", "pitch shift".
- Changing either prepares the song in the background first ("Preparing 75%..." in the message area); it plays when ready. What plays slower: every audio track of the song, so takes stay in line with the backing (architect: or only the backing, with takes muted).
- **Record take is refused while either is on**: the button stays drawn but grey, the help line: "**Record take**. Not at practice speed: back to 100% and the song's key to record (click 75% · Up 1)." Same on the phone and the Stage. Takes are never recorded slowed or shifted (the owner).
- Click and count-in follow the slower tempo.

#### U6.2 Drum chart (phase 3)

- Made from the Drums backing track by **Make drum chart** (Experimental menu; drums folder right-click). It makes first a **Drums (notes)** MIDI track in the BACKING folder: editable in the Editor's drum grid (E), played through nothing, silent ("editable first", the owner). The chart is a view of that track: fixing a note fixes the chart.
- **Studio**: a lower-zone tab **Chart** (key C), beside Song mixer, Editor, Effects: the chart in Drumeo's style (key printed at the start, bar numbers, section letters from the markers, repeats), the current bar highlighted and following the playhead.
- **Drummer's phone**: the **Kit** tab (or the Song tab for an acoustic kit) gets **Chart**: the same drawing, the current bar following the song, sized for a phone on a stand.
- **Print / PDF**: File > Export > **Drum chart (PDF)...**; also MusicXML for MuseScore or Guitar Pro.
- A band take's drums need no transcription: the take's MIDI makes the chart directly, the same command.

#### U6.3 Chords (phase 3)

- **Chords**, a lane under the markers lane in the ruler block (16 px, toggled by Shift C), showing chord names at their bar and beat, and the song's **key** at the start ("Key D"). Click a chord to change it (typed). Flask on the lane's label.
- Phone: on the **Song** tab, the current and next chord, large, for guitar and bass.
- Notes (audio to MIDI for bass, guitar, vocal lines): as for drums, a **Bass (notes)** MIDI track per part, from that part's right-click, **Make notes**.

All of U6 is Needs building (architect, audio-engine, studio-features, mobile-app, companion-sync) and is not drawn before then.

---

### U7. Failures

Each is said where the action was, in the help line's message area, and keeps the song as it was.

| When | Words | Then |
|---|---|---|
| A file that cannot be read | "**Can't open Song.xyz**: not a sound file Live Room can read. WAV, AIFF, MP3, M4A or FLAC work." | Nothing added |
| A protected file (bought from Apple Music) | "**Can't open Song.m4p**: it is copy-protected." | Nothing added |
| Not enough space, before starting | In the sheet, over the button, red dot: "Not enough space: needs 1.3 GB, this Mac has 0.8 GB free." Separate greyed | Fewer parts ticked lowers the figure |
| Space runs out during the job | "**Separation stopped**: the disk is full. Nothing was changed." | What was made is deleted |
| Separation files missing (removed in Settings, or a download that did not finish) | The sheet shows its download block again (U3.3) | |
| No internet for the download | "**Download stopped**: no internet connection. 1.1 of 2.6 GB kept." button **Try again** (it carries on from there) | |
| A file damaged on download | "**A separation file is damaged.** Download it again?" **Download again** | |
| Ran out of memory | "**Separation stopped**: not enough memory. Close other programs, then **Try again**." | Nothing changed |
| Cancelled | "Separation cancelled. Nothing was changed." | |
| Its clip deleted (only possible by Undo of the import) | "Separation stopped: its clip was removed." | |
| The song put away while it runs | Confirm dialog: "**Stop separating Everlong?** Putting the song away stops it. The song is not changed." Cancel · **Stop and put away** | Open question 5 |
| Quit while it runs | Confirm dialog: "**Quit while separating Everlong?** It is 42% done. Next time it starts again from the last finished part." Cancel · **Quit** | Next open: message "Separating Everlong did not finish. **Carry on**" |
| A silent or very short clip | Sheet: "Nothing to separate: the clip is silent." Separate greyed | |
| Tempo not found (no steady beat: a free-time piece) | "**No steady beat found** in Everlong. The song keeps 120 bpm; type the tempo if you know it." | |
| Record take pressed at practice speed | U6.1 | |

---

### U8. Every visible word, and glossary proposals

New rows for `docs/glossary.md` (Use / Means / Do not use):

| Use | Means | Do not use |
|---|---|---|
| **Experimental** (menu, toolbar flask, tag) | Works, but made by the computer and may be wrong in places | Beta, Labs, Preview, AI |
| **Import audio...** (File, Shift Cmd I) | Bring a sound file into a song. Allowed here; still not for amp sounds | Open file, Add file, Load |
| **Put it in**: **This song** / **New song** | The import sheet's question | Destination, Target |
| **Separate instruments...** | Make a track for each instrument of a recorded song | Split (that is the Split tool), Stem splitter, Demix, Unmix, Extract |
| **Backing track**; **BACKING** (kind word) | A track separated from a song, played along to; never in a take | Stem (on screen; once in help as "(stems)"), separated track |
| **ORIGINAL** (kind word) | The song a backing folder was separated from, kept muted | Source, Reference |
| **Vocals**, **Backing vocals**, **Drums**, **Kick**, **Snare**, **Toms**, **Hi-hat**, **Ride**, **Crash**, **Rest of kit**, **Bass**, **Guitar**, **Keys**, **Other** | The separated parts | Lead vox, BV, Piano (say Keys), Drums other, Residual |
| **Kit pieces** | Drums separated into kick, snare and so on | Drum stems, DrumSep |
| **Part** | What one player plays, matched to a backing track ("Hear the original drums") | Stem, role |
| **Separation files** | The downloaded files that do the separating | Models, weights, AI |
| **Download and separate** | The first-time button | Install |
| **For personal use** | A file whose makers allow only personal, non-commercial use or did not say | Non-commercial, NC, Unlicensed |
| **Separating Everlong · 42%**, **Paused while recording**, **Separation cancelled. Nothing was changed.** | The job's states | Processing, Rendering, Analysing |
| **NOT IN MASON'S**; **Left out of** (inspector) | The part is muted in that player's mix | Muted for Mason, Excluded |
| **Hear the original drums** (phone) | Put the player's own part back in their headphones | Unmute stem, Guide |
| **Every part** (phone) | The full list of backing parts in my mix | All stems |
| **Find tempo and bars** | Set the song's bars from the imported song's beats | Detect BPM, Beat map, Smart tempo |
| **Follows Everlong**, **~126** | The tempo follows the song and varies around 126 | Tempo map, Adapt |
| **Make this beat bar 1**, **Make the playhead bar 1**, the **1** flag | Correct where bar 1 is | Downbeat, Anchor, Offset |
| **Half tempo**, **Double tempo** | Fix a tempo found at half or twice the speed | x2, /2 |
| **Practice speed**, **Key** (Up 2, Down 1) (phase 2) | Slower without lower; higher or lower without faster. Rehearsing only | Time stretch, Pitch shift, Transpose (the amp's) |
| **Drum chart**, **Chart** (tab), **Drums (notes)** (phase 3) | Drum notation, and the MIDI track it is drawn from | Transcription, Score, Notation |
| **Chords**, **Key D** (phase 3) | The chord lane and the song's key | Harmony track, Chord track |
| **Make notes** (phase 3) | Make a MIDI track from a backing track | Audio to MIDI, Transcribe |

Export sheet (`06-studio-lower.md` 6.1), a new row when the song has backing: "[x] **Backing tracks** · 13 from Everlong", grey under it "Parts of someone else's recording: for personal use." Ticked by default (the owner). Muted ones are never exported. Needs building: studio-features.

---

### U9. What needs building (summary)

| # | Work | Owner |
|---|---|---|
| 1 | File import: chooser, copy into the song folder, rate conversion, FILES track, undo; file drops on lanes, the empty song and the song tabs; the import sheet | studio-features |
| 2 | Experimental menu, toolbar flask, Settings > Experimental page | studio-features; flask icon ux-designer |
| 3 | The separation job: files list, download with resume and checks, running the chain, low priority, one at a time, cancel, pause while recording, resume after quit, time estimate, space check | architect (plan), audio-engine; qa-tester measures dropouts at the band's buffer size |
| 4 | The Separate sheet; the BACKING folder, tracks, colours, ORIGINAL muted; progress on the clip and in the message area; one undo | studio-features |
| 5 | Backing tracks reaching each player's mix with their own on/off; the part of a track; the live-instrument rule | architect (mix model), audio-engine |
| 6 | NOT IN NAME'S, Left out of; the Song strip's part rows | studio-features, ux-designer |
| 7 | Phone: per-part mute in my mix in the protocol; Song block on My mix | companion-sync, mobile-app |
| 8 | Tempo map and bar 1 in the song file; beat finding; ruler, grid, click, count-in following it; the 1 flag and its commands | architect (format), audio-engine, studio-features |
| 9 | Export: Backing tracks row | studio-features |
| 10 | Later: practice speed and key (pre-rendered, Record take refused), drum chart (MIDI, Chart tab, phone, PDF, MusicXML), chords lane, notes | all, phases 2 and 3 |
| 11 | Glossary rows (U8), and a mock-up of U2 to U5 in the S1 style | ux-designer, after the owner answers |

---

### U10. For the beginner-advocate

1. Is "Separate instruments" understood by someone who has heard of Moises "stems" but nothing else? Is "backing track" right for what comes out?
2. The import sheet's two ticks, both experimental: too much on a first import? (The alternative: no ticks, and the help line offers Separate afterwards.)
3. Does a drummer understand **NOT IN MASON'S** on a track header without its tip?
4. The phone: is "Hear the original drums" (off) the right way round, positive, with off meaning "not heard"?
5. The 1 flag: will anyone find it without the message telling them?
6. The flask: read as "experimental", or as nothing? Is the word needed beside it anywhere but the sheets?
7. Two guitarists: is the one sentence enough, or does the sheet need to say more?

---

### U11. Open questions for the owner

1. **The command's word.** "Separate instruments..." (recommended: "Split" is already the Split tool and Split at playhead) or "Split into stems..." (your word, and Logic's "Stem Splitter")?
2. **Where Experimental lives.** Recommended: its own menu in the menu bar plus a flask button in the Studio toolbar that opens the same menu, and a Settings page for the downloaded files. Alternative: a tab in the Browser panel (B).
3. **Kit pieces by default.** Recommended: yes (you asked for everything); the Drums folder closed so a beginner sees one Drums row. It adds about 1 minute and 400 MB of download.
4. **An empty song with an automatic name** takes the imported file's name, with no question. Recommended: yes.
5. **Putting a song away during a separation.** Recommended: ask, then stop it (simple, nothing half-done). Alternative: it carries on and the tracks appear next time the song is opened (harder: no undo for it).
6. **A player's own switch** ("Hear the original drums" on): kept until the song is closed (recommended), or kept with the song for next time?
7. **Wrong beats in the middle of a song**: a beat editor (Logic's Smart Tempo Editor) later, or only "type a steady tempo"? Recommended: steady tempo for phase 1, an editor only if the band finds the bars wrong in practice.
8. **Practice speed from a phone**: may any player change it (it changes what everyone hears), or only from the Mac? Recommended: any player, as any player can press Record take; it shows on everyone's Song tab.
9. **Separate on a band take** (for remix or learning from your own recording): allowed (recommended, it costs nothing extra), and then the parts are not left out of anyone's headphones automatically, since the band is the source?

---

# Appendix C: the owner's answers as noted

## Stem split: the owner's answers (2026-12-21, in the stem-split planning session)
- Uses: rehearse along, record over, learn a part, remix/sample (all four).
- Stems: "all of them ... as close to the master as we think we can get" (beyond 6: chain models).
- Quality: best; a few minutes per 4-min song is fine.
- Licences: best quality, personal use allowed (non-commercial/unclear weights OK as an optional download kept out of releases).
- Backing kept apart from band takes (not in the Main Mix recording); in exports by default with a tick box.
- Muting: each player's own part muted in their own mix automatically, changeable on their phone.
- Placement: asked at import (new song or into open song).
- Extras, all wanted: tempo and bars; slow down without pitch change; key change; chords and notes; drum charts in Drumeo's charting style.
- Order: split + tempo first, then slow/key, then charts/chords.
- Charts read: drummer's phone, Studio, print/PDF, editable first (MIDI drum track, then notation).
- Slow/key: rehearsing only, not recording.
- Owner (later in the same talk): put all of this in an "Experimental" section in the Studio, since results may not be perfect.

---

# Appendix D: separation research

## Song splitting (source separation): models, licences, running from C++ (research, 2026-12-21)

Web research only. Nothing downloaded, installed or run. How each figure is marked:
- **[M: link]** means the source measured or stated it.
- **[E]** means it is my estimate.

"SDR" is signal-to-distortion ratio in dB; higher is better. Multisong is MVSep's 100-track set. MUSDB is MUSDB18-HQ test. Figures from the two sets cannot be compared with each other.

### 0. The short answer

- **The best public "split into everything" model in 2026 is BS-RoFormer SW.** It is a single 6-stem BS-RoFormer (vocals, drums, bass, guitar, piano, other). On Multisong it scores bass 14.62, drums 14.11, other 8.72, vocals 11.30 [M: https://mvsep.com/quality_checker/multisong_leaderboard]. MVSep calls the same model "BS Roformer Multi" and gives guitar 9.05 and piano 7.83 [M: https://mvsep.com/algorithms].
  - Better results exist, but most are MVSep's own (SC-Former 2026.12, BS Roformer 124 bands, the ensembles). Their weights are not public or are paid-only [M: https://mvsep.com/news].
- **Sub-stems all exist as public community checkpoints:**
  - lead/backing vocals (karaoke models)
  - kick/snare/toms/hh/ride/crash (DrumSep)
  - guitar
  - electric vs acoustic guitar
  - piano/keys and the like: the 53-stem "MVSep Mega" model, released openly in April 2026
- **Almost no strong weights have a clear permissive licence.** Demucs weights are research-only by the author's own word. Most RoFormer community weights state no licence, or state a non-commercial one. Exceptions with permissive terms:
  - Kim's Mel-Band RoFormer vocals: MIT, declared on the model card
  - ZFTurbo's SC-Former Small: MIT, stated on the release page
  - The UVR team's own MDX-Net/VR models: MIT with credit, per the UVR README
- **RoFormers export to ONNX cleanly once the STFT/iSTFT is moved out of the graph.** The model then takes and returns real/imaginary spectrograms. Several public exports do this, opset 17, standard ops only (elicwhite, silverdaw, unblend).
  - Recommended runtime: ONNX Runtime (MIT), with the CoreML EP on Mac and the DirectML EP or WinML on Windows, falling back to CPU.
  - An MLX C++ path is the fastest on a Mac, but it is Mac-only.
- **Fair warning on speed:** I found no published end-to-end time for BS-RoFormer on Apple Silicon. My estimate for the full chain on the M5 is 3-8 minutes on the GPU and 15-40 minutes on the CPU only [E]. It must be measured.

### 1. Main models

| Model | Stems | Quality | Size | Code licence (source) | Weights licence (source) |
|---|---|---|---|---|---|
| **htdemucs** (Demucs v4) | 4 | Multisong avg 9.16 (bass 11.76, drums 10.88, vocals 8.24, other 5.74) [M: ZFTurbo pretrained_models.md]; MUSDB ~9.0 [M: facebookresearch/demucs README] | 81 MB f16 ggml [M: sevagh/demucs.cpp]; 160 MB download [M: pypi demucs-mlx] | MIT (LICENSE, facebookresearch/demucs) | **Research only:** "The model weights are not covered by the MIT license, and are provided only for scientific purposes" (adefossez, 2022-05-23, https://github.com/facebookresearch/demucs/issues/327) |
| **htdemucs_ft** | 4 (bag of 4 specialists) | Multisong bass 12.05, drums 11.24, other 5.74, vocals 8.33 [M: mvsep.com/algorithms]; about 4x slower than htdemucs [M: demucs README] | 4 x 81 MB [M: demucs.cpp] | MIT | Research only (same issue #327) |
| **htdemucs_6s** | 6 (+guitar, piano) | Bass 11.22, drums 10.22, vocals 8.05 [M: ZFTurbo]; piano "not working great" [M: demucs README]; piano 2.23 on the MVSep piano set [M: mvsep.com/algorithms] | 53 MB f16 [M: demucs.cpp] | MIT | Research only |
| Demucs repo status | - | facebookresearch/demucs was archived 2025-01-01, unmaintained. adefossez/demucs gets important bug fixes only [M: repo README] | - | - | - |
| **BS-RoFormer SW** (author unknown; rehosted by jarredou, whose HF account was deleted; mirror enerjazzer/BS-ROFO-SW-Fixed) | 6: vocals, drums, bass, guitar, piano, other | Multisong bass 14.62, drums 14.11, other 8.72, vocals 11.30, instrum 17.51 [M: mvsep multisong_leaderboard]; guitar 9.05, piano 7.83 [M: mvsep.com/algorithms] | ONNX fp32 669 MB, fp16 336 MB [M: huggingface.co/elicwhite/bs-roformer-sw-6stem-onnx]; GGUF F16 350 MB [M: studio409] | MIT (lucidrains/BS-RoFormer, ZFTurbo MSST) | **Unclear.** "License: unknown" [M: huggingface.co/enerjazzer/BS-ROFO-SW-Fixed]. "No license grant exists anywhere in the chain" [M: huggingface.co/Ryan5453/unblend]. Another listing says CC-BY-NC-SA-4.0. Conversions tagged MIT do not settle it. |
| **BS-RoFormer viperx** (ep_317 sdr_12.9755) | vocals / instrumental | Multisong vocals 10.87 [M: ZFTurbo]; audio-separator lists vocals 12.9 on its own set [M: python-audio-separator README] | ~610 MB ckpt [E] | MIT (lucidrains) | **Unclear:** never published with a licence; first released via UVR Boosty [M: galenoferreira model-licenses.md] |
| **Mel-Band RoFormer Kim** (KimberleyJensen) | vocals / other | Multisong vocals 10.98 [M: ZFTurbo] | ~900 MB ckpt fp32 [E]; fp16 ONNX exists [M: unblend] | Training repo has no LICENSE [M: github KimberleyJensen/Mel-Band-Roformer-Vocal-Model] | **MIT**, declared in the HF card metadata [M: https://huggingface.co/KimberleyJSN/melbandroformer]; training data not stated |
| Kim fine-tunes (unwa, Gabox, becruily "vocals/instrumental/deux") | vocals / instrumental | audio-separator: kim_ft_unwa vocals 12.4, big_beta4 12.5 (its own set) [M]; becruily deux Multisong vocals 11.35 [M: mvsep algorithms] | ~900 MB each [E] | - | unwa: no card (unclear) [M: HF pcunwa]. Gabox: no card (unclear) [M: HF GaboxR67]. becruily: **non-commercial**, the author said "free to use as long as it's non commercial" [M: HF becruily/mel-band-roformer-guitar discussion #9, quoted in galenoferreira] |
| **anvuew BS-RoFormer** (vocals) | vocals / other | not stated on card | - | - | **GPL-3.0** in card metadata [M: https://huggingface.co/anvuew/BS-RoFormer] |
| **SCNet XL / XL IHF** (ZFTurbo; MUSDB-only training) | 4 | XL IHF Multisong avg 9.92 (bass 11.94, drums 11.58, vocals 9.68, other 6.48) [M: ZFTurbo pretrained_models.md]. MVSep's own SCNet XL vocals 10.96 (not public) [M: mvsep algorithms] | - | MIT (starrytong/SCNet, ZFTurbo) | Not stated, so unclear. Trained on MUSDB18, which is a non-commercial research dataset [M: unblend] |
| **SC-Former Small** (ZFTurbo, 2026-11-30) | 4 | MUSDB+MoisesDB version: Multisong avg 9.72 (vocals 9.23, bass 11.98, drums 11.33, other 6.36); 20.0M params [M: ZFTurbo release v1.0.24] | 40 MB fp16 [M: same] | MIT | **MIT** stated on the release [M: https://github.com/ZFTurbo/Music-Source-Separation-Training/releases/tag/v1.0.24]. Training data MUSDB18HQ + MoisesDB are both non-commercial datasets: a caveat |
| MVSep SC-Former 4 stems (2026.12.14) | 4 | Multisong bass 15.50, drums 14.74, other 9.12, vocals 11.54 [M: leaderboard] | - | - | **MVSep-only**, not public |
| **ZFTurbo BS-RoFormer 4-stem** (ep_17 sdr 9.6568) | 4 | Multisong avg 9.38 (bass 11.08, drums 11.29, vocals 9.19, other 5.96) [M: ZFTurbo] | ONNX fp16 257 MB [M: huggingface.co/silverdaw/bs-roformer-rhythm-onnx] | MIT | Not stated on the release, so unclear. silverdaw and moonbox call it MIT. Trained on MUSDB18-HQ |
| **MDX23C** (4-stem MUSDB; vocals 8K FFT) | 4 / 2 | 4-stem Multisong avg 7.02; vocals model 10.17 [M: ZFTurbo] | - | MIT (kuielab) | Unclear |
| **MVSep Mega 53 stems** (BS-RoFormer, released openly 2026-04-20) | 53 overlapping stems, including lead-vocal, back-vocal, kick, snare, hh, toms, acoustic-guitar, electric-guitar, piano, digital-piano, keys, organ, synth, strings, brass | No SDR given. "may be lower than specialised models"; stems don't sum to the mix [M: ZFTurbo release v1.0.21] | Not shown. MLX quantised bundle with 4-stem: 1.9 GB total [M: huggingface.co/moonbox-dev/separation] | MIT | **Not stated** on the release, so unclear (moonbox calls it MIT). Needs at least 16 GB VRAM [M: release v1.0.21]: **risky on a 16 GB Mac** |
| **Open-Unmix** umxl / umxhq | 4 | umxl vocals 7.21, bass 6.02, drums 7.15, other 4.89 (MUSDB median) [M: sigsep/open-unmix-pytorch] | - | MIT | umxl **CC BY-NC-SA 4.0**; umxhq not stated [M: same README] |
| **Spleeter** | 2 / 4 / 5 (+piano) | Old baseline, far below the rest (no current figure taken) | - | MIT | **Not stated** on the README [M: github deezer/spleeter] |
| **BandIt** | dialogue / music / effects (film) | DnR avg 11.50 [M: ZFTurbo] | - | Apache-2.0 | Not stated (Zenodo) [M: github kwatcharasupat/bandit]. **Not useful for music** |
| **Apollo** | Restores lossy MP3s; not a separator | - | - | - | Not checked. Could be an optional pre-step for MP3 imports |
| 2026 single-model entries (Tiramisu, disband.io, MLSLABS WCJ, BS²) | 4 | Vocals 11.4-11.9, bass up to 15.2 [M: leaderboard] | - | - | Not public, as far as found |

The MVSep vocal state of the art for reference (not public): BS Roformer 124 bands (2026.07) at vocals 12.33 and instrumental 18.64 [M: mvsep algorithms]. The 2026.11.20 ensemble reaches vocals 12.48 [M: same].

### 2. Sub-stem models

#### Drums into parts

Two data sets are used, so read each column on its own. "MVSep set" is the main table on mvsep.com/algorithms/29. "jarredou 150" is a 150-track validation set.

| Model | Stems | SDR | Size | Code licence | Weights licence |
|---|---|---|---|---|---|
| **MDX23C DrumSep** (aufr33 + jarredou) | 6: kick, snare, toms, hh, ride, crash (a 5-stem version also exists) | MVSep set: kick 18.32, snare 13.60, toms 13.25, hh 6.71, ride 5.38, crash 7.56 [M: mvsep.com/algorithms/29, mapping partly inferred]. DrumSep test set: kick 14.54 / 16.66, snare 9.79 / 11.53, toms 10.63 / 12.33, hh 3.19 / 4.04 [M: ZFTurbo] | ~400 MB [E] | MIT (MSST) | **Unclear.** Primary host returns 404; mirrors exist (noblebarkrr/mvsepless_resources) |
| **DrumSep inagoy** (HDemucs) | 4: kick, snare, toms, cymbals | jarredou 150: kick 10.52, snare 6.05, toms 4.68, cymbals 5.03 [M: mvsep 29] | ~80-160 MB [E] | MIT [M: github inagoy/drumsep] | Unclear: not stated, and it is a fine-tune of Demucs, whose weights are research-only |
| **LarsNet** (polimi) | 5: kick, snare, toms, hh, cymbals | Weaker than the above [M: paper] | - | Not stated | **CC BY-NC 4.0** [M: polimi-ispl/larsnet via galenoferreira; LARS plug-in README] |
| **Sucial HT-Roformer drumsep** | kick, snare, hihat, tom, cymbal, other | - | - | - | Host repo is CC-BY-NC-SA-4.0 [M: HF Sucial/MSST-WebUI] |
| **jarredou BS-RoFormer DrumSep 5-stem** (2026-10) | kick, snare, toms, hh, cymbals | jarredou 150: kick 18.16, snare 12.80, toms 13.51 [M: mvsep 29] | - | - | Not found publicly |
| MVSep MelBand 4/6-stem, SCNet XL 4/5/6-stem, BS 10-stem | up to 10 | Best: MelBand 4-stem kick 22.22, snare 17.09, cymbals 11.87 [M: mvsep 29] | - | - | **MVSep-only** as far as found |
| Timbrica (ONNX, 2026) | kick, snare, toms; remainder = hh + cymbals | SI-SDR snare 7.71 on a real kit [M] | 3 x 19.7 MB [M: huggingface.co/Faridzar/timbrica-drum-separator] | - | **CC BY-NC-SA 4.0**; commercial licence by asking the authors |

#### Lead vs backing vocals

| Model | SDR (MVSep karaoke set) | Code licence | Weights licence |
|---|---|---|---|
| becruily + frazer BS-RoFormer karaoke | lead 10.11 [M: mvsep news] | - | **Non-commercial** per the author (becruily) |
| becruily Mel-Band karaoke | 10.47 on one karaoke metric [M: mvsep algorithms/76 via search] | - | Non-commercial (becruily); the card has no licence field |
| aufr33 + viperx Mel-Band karaoke | lead 9.85 (fused gabox), 10.36 [M] | - | Unclear (Boosty release) |
| Gabox karaoke v1/v2, Gonzaluigi BVE ("Back, Lead"), GiantAILAB BS karaoke 3-stem (backing_vocal, instrumental, vocals) | - | - | Unclear [M: noblebarkrr models.json lists them] |
| UVR MDX-Net KARA / KARA_2, VR 5_HP / 6_HP-Karaoke | lead 8.28, back 4.46 [M: mvsep algorithms] | MIT | **MIT with credit to UVR** [M: UVR README via galenoferreira] |
| MVSep Team BS 124-band | lead 10.77, back 7.03 [M] | - | Paid MVSep only |

#### Guitar, electric/acoustic, keys

| Model | Stems | Quality | Code licence | Weights licence |
|---|---|---|---|---|
| becruily Mel-Band guitar | guitar / other | Not published | - | **Non-commercial** (author, HF discussion #9). File ~45 MB per a search snippet (unverified) |
| chenCFD Mel-Band guitar; listra92 lead/rhythm guitar | guitar / others; lead / rhythm | - | - | Unclear |
| anvuew MDX-NET acoustic_guitar, electric_guitar, piano | x / other | - | - | Unclear (anvuew's other work is GPL-3.0) |
| Xlance BS-RoFormer Keys / Synth / Guitar | keys / other etc. | - | - | Unclear |
| Mega 53 stems | acoustic-guitar, electric-guitar, piano, digital-piano, keys, organ, synth, ... | No SDR | MIT | Not stated |
| MVSep piano leaderboard | - | BS-RoFormer SW 7.83 best public; SCNet Large 5.89; htdemucs_6s 2.23 [M] | - | - |

One name to avoid: a checkpoint called "BS Roformer Logic 6 stems" (Chantrail) is in community lists. Its origin is unknown; the name suggests it was taken from Apple's Logic Pro. Do not use it.

### 3. Proposed chain for "as close to the master as we can get"

The community practice in 2025-2026 is ensembles of the best vocal models (BS + Mel RoFormer + SCNet, as in MVSep's ensemble), then cascades of specialist models on the residuals. MVSep's "Ensemble All-In" does exactly this, adding guitar, piano, wind, strings, lead/back and 7-stem drumsep [M: mvsep algorithms].

Proposed cascade:
1. **Vocals.** Run the best public vocals model on the mix, giving vocals V. Set instrumental I = mix - V, so the two always sum back to the mix. An optional ensemble of two models (Kim Mel + BS viperx, averaged) gains about 0.3-0.5 dB [E].
2. **Lead/backing.** Run a karaoke model on V, giving lead L. Set backing = V - L.
3. **Instruments.** Run BS-RoFormer SW on I to get drums D, bass B, guitar G and piano P. Set other O = I - D - B - G - P; any vocal residue in SW's vocal output is folded into O.
4. **Drum parts.** Run MDX23C DrumSep 6-stem on D to get kick, snare, toms, hh, ride and crash. Set the leftover (D minus their sum) as "drums other" (room, percussion).
5. **Guitar type.** Optionally run electric/acoustic on G with Mega-53 (pulling the electric-guitar and acoustic-guitar stems only) or anvuew's MDX-NET models. Set remainder = G - electric - acoustic.
6. **Keys.** Optionally split organ/synth/keys out of P + O with Mega-53.

Every step keeps a residual, so all stems always sum to the original song.

Expected bleed [E, from the SDR figures]:
- Vocals and bass: about 11-15 dB SDR. Good; slight cymbal or reverb tails.
- Drums: about 14. Good.
- Guitar: about 9; piano about 8. Clear bleed between guitar, keys and other.
- Drum parts: kick and snare 13-18, good. Hi-hat and cymbals only 4-9: hats bleed into snare and cymbals.
- Lead/backing: 10 / 7. Harmonies on the same pitch range smear.
- "Other": about 9. The weakest stem.
- Cascade errors stack, so a stem two levels down is about 1-2 dB worse than its model's own figure [E].

### 4. Running from C++ with no Python

**ONNX Runtime (recommended, both platforms)**
- Licence MIT. One C/C++ library; prebuilt dylib or dll around 25-35 MB [E]. sevagh shows how to make a minimal build with only the ops needed [M: github sevagh/demucs.onnx].
- Mac: CoreML EP, using MLProgram, compute units ALL / CPUAndGPU, with static shapes [M: onnxruntime.ai CoreML EP docs].
  - The docs list LayerNorm, Gelu, Erf, Softmax and MatMul (restricted) among supported ops. STFT and Einsum are not supported, and an unsupported op splits the graph back to CPU [M].
  - Fixed chunks (4 s or 8 s) suit it, because RoFormer's rotary cache is tied to the sequence length [M: elicwhite card].
- Windows: DirectML EP (now in "sustained engineering"; Microsoft points new work to Windows ML on Win11 24H2 or later) [M: learn.microsoft.com/windows/ai/directml], or CPU.

**Export status**
- RoFormers export to ONNX fine once torch.stft/istft are removed. The host does the STFT (n_fft 2048, hop 441, Hann), passes spec_real/spec_imag, and gets masked spectra back; opset 17, standard ops [M: silverdaw and elicwhite cards]. The STFT can be done with JUCE's FFT or our own code.
- Existing exports:
  - BS-RoFormer SW 6-stem: fp16 336 MB / fp32 669 MB (elicwhite)
  - ZFTurbo BS 4-stem: 257 MB fp16 (silverdaw)
  - Kim Mel-Band, anvuew BS, SCNet small and XL, htdemucs and htdemucs_6s: fp32 and fp16 (unblend)
  - htdemucs_ft: StemSplitio/*-onnx and StemSplit/demucs-onnx
  - Timbrica drums
- MDX23C and DrumSep: no ONNX export found. MDX23C is a conv TFC-TDF network, easy to export [E].
- Note from unblend: some fp16 ONNX files keep fp32 compute; true fp16 BS-RoFormer SW shows 15-50 dB SNR against fp32 per stem [M]. **Use fp32, or check fp16 per stem.**

**Core ML directly**
- Works by converting PyTorch with coremltools (the ONNX importer was removed in coremltools 9) [M: Apple forum via search].
- Mac only. A Mel-Band RoFormer has been lowered to Apple's newer "Core AI" format with the STFT as DFT matmuls: 470 MB fp16; 8 s chunk in 1.23 s on an iPhone 17 Pro GPU [M: huggingface.co/mlboydaisuke/MelBandRoformer-Vocal-CoreAI].
- This route ties us to one platform; not recommended while a Windows port is planned.

**MLX**
- Has a C++ API (mlx::core: matmul, conv, and others) [M: ml-explore docs]. MIT licence. Metal on Mac; CUDA/CPU on Linux; Windows not supported [E].
- Fastest on Apple Silicon: htdemucs 120 s of audio in 1.05 s with MLX, against 2.82 s with PyTorch MPS and 19.4 s with PyTorch CPU, on an M4 Max 40-core GPU [M: pypi demucs-mlx].
- mlx-audio-separator runs RoFormers 2.2-2.5x faster than PyTorch MPS on an M4 mini [M: pypi mlx-audio-separator].
- MVSep leaderboard entries run BS-RoFormer SW under MLX with identical quality (Quatra, Satolep) [M: leaderboard].
- No C++ RoFormer port was found; we would write the model ourselves (about 1-2k lines [E]).

**ggml**
- sevagh/demucs.cpp (MIT; Demucs v3/v4 including 6s and ft; CPU only; built for low memory, not speed) [M: github sevagh/demucs.cpp].
- A BS-RoFormer SW GGUF file exists (350 MB) but names no runtime [M: studio409]. No public ggml RoFormer runtime was found.

**LibTorch**
- Possible: TorchScript/torch.export and the MPS backend. But the library is several hundred MB and Mac MPS from C++ is rough going [E]. Not recommended.

### 5. Speed and memory, 4-minute stereo 44.1 kHz song

Measured by sources (none on an M5):
- htdemucs, M4 Max 40-core GPU, 120 s of audio [M: pypi demucs-mlx]: MLX 1.05 s, MPS 2.82 s, CPU 19.4 s.
- Swift MLX port, hardware and song length not stated: htdemucs_ft 95.8 s, htdemucs_6s 17.7 s [M: demucs-mlx-swift via search].
- Mel-Band RoFormer, iPhone 17 Pro GPU: 6.5x real time [M: Core AI card above]. The M5 Mac GPU should be at least as fast [E].
- Mega 53: needs at least 16 GB VRAM [M].

Estimates for the M5 (10-core GPU, 16 GB) [E, all], RoFormers at 8 s chunks with overlap 2-4:

| Step | GPU (CoreML EP or MLX) | CPU-only ONNX Runtime | Peak RAM |
|---|---|---|---|
| BS-RoFormer SW on 4 min | 40-120 s | 5-15 min | 2-4 GB |
| Vocals RoFormer | 40-120 s | 5-15 min | 2-4 GB |
| Karaoke on vocals | 30-90 s | 3-10 min | 2-3 GB |
| MDX23C DrumSep | 15-45 s | 1-4 min | 1-2 GB |
| Mega-53 (optional) | 2-5 min | 15-40 min | 8-14 GB; **may not fit beside the app** |

Notes on the estimates:
- htdemucs on the M5 should take about 5-15 s with MLX and about 1 min on the CPU [E].
- Running the models one after another keeps the peak RAM to about one model at a time [E].

### 6. Download sizes

| Model | Size |
|---|---|
| BS-RoFormer SW | 669 MB fp32, 336 MB fp16 [M] |
| Kim Mel-Band vocals | about 900 MB fp32 [E], about 450 MB fp16 [E] |
| BS-RoFormer karaoke | about 600 MB [E] |
| MDX23C DrumSep | about 400 MB [E] |
| becruily guitar | about 45 MB (search snippet, unverified) |
| Mega-53 | about 0.7-1.5 GB [E] |
| SC-Former Small | 40 MB [M] |
| ZFTurbo BS 4-stem | 257 MB fp16 [M] |
| htdemucs | 81-160 MB [M] |
| Timbrica drums | 59 MB [M] |
| UVR MDX-Net karaoke | about 50-65 MB [E] |

### 7. Recommendations

#### A. "Best quality, personal use" (optional download, kept out of releases)

| Step | Model | Code licence | Weights licence |
|---|---|---|---|
| 1 | Kim Mel-Band vocals (or a becruily/unwa fine-tune; or BS viperx + Kim averaged) | MIT | MIT (Kim) / non-commercial (becruily) / unclear (unwa, viperx) |
| 2 | becruily+frazer BS-RoFormer karaoke on the vocals | MIT | Non-commercial (author) |
| 3 | BS-RoFormer SW on the instrumental: drums, bass, guitar, piano, other | MIT | **Unclear** (no grant anywhere) |
| 4 | MDX23C DrumSep 6-stem on the drums | MIT | Unclear |
| 5 (optional) | Mega-53 for electric/acoustic guitar and organ/synth/keys; becruily guitar as a check | MIT | Not stated / non-commercial |

- Stems: lead, backing, kick, snare, toms, hh, ride, crash, drums-other, bass, guitar (electric/acoustic optional), piano/keys, other.
- Download: about 2.6 GB fp32 / 1.6 GB fp16 without Mega-53; about 3.5-4 GB with it [E].
- M5 time: about 3-7 min on the GPU, about 15-45 min on the CPU only [E]. Mega-53 needs a memory test first.

#### B. "Commercial-safe" fallback (could ship)

| Step | Model | Weights licence |
|---|---|---|
| 1 | Kim Mel-Band vocals | MIT, declared |
| 2 | UVR MDX-Net KARA_2 karaoke for lead/backing | MIT with credit to UVR |
| 3 | SC-Former Small (MUSDB+MoisesDB) 4-stem on the instrumental: Multisong drums 11.33, bass 11.98, other 6.36 | MIT, stated on the release |
| 4 | **No commercial-safe guitar, piano or drum-part model was found.** Leave those out, or have a DrumSep trained by us; any found otherwise would need its own licence. Timbrica offers a commercial licence by request. | - |

- Download: about 0.5-1 GB [E]. M5 time: about 1.5-3 min on the GPU [E].
- **Caveat:** SC-Former and most others were trained on MUSDB18/MoisesDB, which are non-commercial research datasets. Whether that reaches the weights is unsettled [M: silverdaw and unblend cards].
- Demucs is not commercial-safe (weights research-only).

### Not checked
- Exact file sizes of the Kim, viperx, karaoke, DrumSep and Mega-53 checkpoints.
- Any timing of a RoFormer on an M-series Mac.
- The CoreML EP partition count for the exported RoFormer graphs: they may fall back to CPU partly. Needs a trial.
- The Spleeter weights licence.
- Apollo's licence.
- Whether jarredou's 2026 BS DrumSep is downloadable.
- The Zenodo licence for BandIt.

---

# Appendix E: music-analysis research

## Music analysis after the split: tempo/bars, stretch/pitch, chords/key, audio-to-MIDI

Researched 2026-12-21, web only (no downloads, no installs, nothing run). "Checked" = read on the project's own page or paper this session. "From memory" = not re-verified today. Every figure has its source next to it.

### Summary of recommendations

| Need | Recommended | Code licence | Weights licence | Commercial-safe alternative |
|---|---|---|---|---|
| A. Beats, downbeats, bars, tempo map | **Beat This!** (CPJKU, ISMIR 2024), `final` model, via ONNX Runtime | MIT | MIT (same sentence in README) | It already is commercial-safe. `small` model (8 MB) as a fast fallback |
| B. Slow down / change key (rehearsal) | **Rubber Band R3** if Live Room's licence can be GPL; otherwise **Signalsmith Stretch** | GPL-2+ or paid commercial / MIT | no weights (DSP) | Signalsmith Stretch (MIT); Bungee (MPL-2.0) |
| C. Chords | **BTC** (improved "CL full" checkpoint from ChordMini, 3 M params), via ONNX Runtime | MIT | **not stated** (trained on copyrighted audio): label as personal use | None of equal quality found. Own chroma + HMM template decoder (weaker) |
| C. Key | Own code: key from the chord sequence + Krumhansl/Temperley profiles on chroma | ours | none | that is the safe one. Better: Deezer S-KEY (weights non-commercial research only) |
| D. Audio to MIDI (bass, guitar, keys, vocal melody) | **Basic Pitch** (Spotify) per stem, ONNX Runtime | Apache-2.0 | shipped in the Apache-2.0 repo (no separate licence stated) | it is the safe one. Best quality: **MuScriptor** via muscriptor.cpp (weights CC BY-NC 4.0, optional labelled download) |

### A. Tempo, beats, downbeats, time signature

**Beat This!** (Foscarin, Schlüter, Widmer, ISMIR 2024). github.com/CPJKU/beat_this; paper arXiv 2407.21658.
- Licence (checked, README): "code and published model weights are released under the MIT license". README notes some training data was copyrighted / limited CC; it is on the user to judge. Treat as commercial-safe with that caveat noted.
- Quality (paper Table 2, GTZAN held out): final (~20 M params) beat F1 89.1, downbeat F1 78.3; small (~2 M) 88.8 / 77.2; previous SOTA Hung et al. 88.7 / 75.6. 8-fold CV (Table 1): Ballroom 97.5 / 95.3, Beatles 94.5 / 88.8, Harmonix 95.8 / 90.7, RWC Pop 96.1 / 93.7, Hainsworth 91.9 / 80.0.
- Drift: no DBN post-processing, so no fixed-tempo or fixed-meter assumption; it follows tempo drift and meter changes (trained on pieces with time-signature changes). Downside stated by the authors: it can produce non-periodic beats on odd material. So the DAW should build its tempo map from the beat times (one tempo per beat interval, lightly smoothed) and let the user fix markers, as Logic's Smart Tempo Editor does.
- Time signature: not output directly. Count beats between consecutive downbeats; take the majority per section; show it as editable.
- C++: no official port. Community ONNX conversions exist (huggingface.co/ashudesai/songbird-models: final0 and small0-2, "output matches PyTorch closely"; huggingface.co/musetric/beat-this-onnx). A Rust crate `beat-this` (docs.rs) runs it with ONNX Runtime: 22050 Hz mono, 128-band log-mel (as a separate ONNX model), main model ~83 MB, small ~10 MB, then sigmoid + peak picking. That is the recipe for C++: ONNX Runtime + our own mel front-end (or the mel ONNX), peak picking in C++. Better to export ONNX ourselves from the MIT checkpoint than to ship a third party's file.
- Size: final ~78 MB checkpoint, small ~8.1 MB (README). Speed: not published for CPU; a 20 M-param transformer on a 4-minute song should be seconds on an M5 (estimate, not measured).
- New in 2026: "Beat This! Live" (arXiv 2611.34277, ISMIR 2026, causal/real-time: GTZAN beat F1 86.7, downbeat 74.1 vs BeatNet+ 80.6 / 56.5); release of code/weights not stated. "Masked diffusion enables coherent beat tracking" (Foscarin, Korzeniowski, Vogl, arXiv 2608.04624, ISMIR 2026) aims at exactly the erratic-tempo / double-downbeat errors; numbers and release not on the abstract page. Worth watching; not usable today.

Others checked:
- **All-In-One** (mir-aidj): MIT code; weights licence not stated; adds song sections (verse/chorus...), trained on Harmonix; needs PyTorch, NATTEN, madmom, Demucs: heavy, Python-bound. Sections are attractive later (markers), but not for v1.
- **madmom**: code BSD, **models CC BY-NC-SA 4.0** (README; commercial use: contact G. Widmer). Superseded by Beat This for accuracy.
- **BeatNet**: repo CC BY 4.0; online/offline; depends on madmom (Python <=3.9 issues). Superseded.
- **Essentia**: library AGPL (from memory), MTG models CC BY-NC-SA 4.0 (models page, proprietary licence on request). Not worth the AGPL.
- **aubio** (GPL-3, from memory), **librosa** (Python): older onset/tempo methods, clearly below the neural trackers.

How others do it:
- **Logic Pro Smart Tempo** (Apple guide; Sound On Sound): Keep / Adapt / Automatic modes; Adapt builds the project tempo map from the recording's detected beats; beat markers are editable in the Smart Tempo Editor; can be forced to constant tempo when it misreads.
- **Ableton Live**: warp markers from transient analysis; a clip set to "Leader" makes the Set follow its warp markers (Ableton manual ch. 9).
- **Moises**: "Smart Metronome" click synced to studio or live recordings, BPM finder, chords synced to bars (moises.ai). Whether it follows tempo changes within a song is not stated on its pages.
- Lesson for Live Room: Logic's "Adapt" model (song's beats become the bar grid; tempo map editable) is what the owner asked for.

### B. Time-stretch and pitch shift

| Engine | Licence | Notes |
|---|---|---|
| Rubber Band Library v4.0.0 (Oct 2024) | GPL-2-or-later, or commercial licence (no expiry, no royalties; price not listed) | R3 "finer" engine (since v3.0, from memory) is the best-regarded open engine; real-time and offline modes, formant preservation (from memory). GPL also bars Mac App Store. |
| Signalsmith Stretch | MIT | Streaming `process()` with reported latency, formant shift/compensation, multi-octave pitch shift; author says stretching "sounds best" between 0.75x and 1.5x. Needs Signalsmith Linear for FFT. |
| Bungee | MPL-2.0 (Bungee Pro is commercial) | Phase vocoder, real-time or offline, JUCE-friendly streaming mode, prebuilt for mac/Win. Vendor claims only. |
| SoundTouch | LGPL-2.1 (from memory) | WSOLA, audibly weaker on music. |
| élastique (zplane) | commercial, quote | Industry standard (used by many DAWs). |

- No blinded multi-engine test found. The only side-by-side is Bungee's author's page (bungee.parabolaresearch.com/compare, Mar 2024: Rubber Band 3.3.0 R3, Signalsmith, élastique 3.4.5, Bungee) with audio players only: someone has to listen. Forum reports (HISE, Renoise) put Rubber Band close to élastique and Signalsmith "very good".
- 50% speed is outside Signalsmith's stated sweet spot (0.75-1.5x); Rubber Band R3 is the safer bet at 50%.
- The decisive question is Live Room's own licence: if it is (or can be) GPL, use Rubber Band R3; if not, Signalsmith (MIT) with Bungee as second opinion, or buy a Rubber Band / élastique licence.
- For rehearsal only (owner's answer), pre-render each stem at the chosen speed/key in the background (best quality, no audio-thread cost), and apply identical settings to all stems so they stay aligned when summed. A real-time path can come later.

### C. Chords and key

- **BTC** (Park et al., ISMIR 2019; github.com/jayg996/BTC-ISMIR19): code MIT; weights licence not stated; maj/min and large vocabulary; trained on Isophonics, Robbie Williams, UsPop2002 with audio from online services.
- **ChordMini** (arXiv 2602.19778, 2026; github.com/ptnghia-j/ChordMini, MIT code, weights licence not stated): BTC student by pseudo-labelling + continual learning. mir_eval: Root 83.03, MajMin 80.24, MIREX 80.16, Thirds 80.17, Sevenths 69.38 vs original BTC 81.95 / 78.98 / 78.41 / 78.46 / 66.51. 3.03 M params: tiny, trivially fast in ONNX Runtime. Best usable option found; label weights "licence not stated, personal use".
- A 2026 seq2seq model (KimLeekyung/ACR_seq2seq, arXiv 2604.24386) claims SOTA; weights/licence unconfirmed.
- **Chordino / NNLS Chroma**: GPL-2 (from memory). Classic, decent, not neural.
- **madmom chords**: models CC BY-NC-SA. **autochord**: uses NNLS chroma (GPL). **Essentia**: AGPL.
- Run chords on the separated mix without drums (and without vocals) for cleaner input.
- **Key**: S-KEY (Deezer, arXiv 2501.12907) code MIT but README: weights "only for non-commercial research purposes". libKeyFinder (Mixxx) GPL-3. Recommendation: derive key from the chord sequence + Krumhansl/Temperley profiles on the bass/harmony chroma (own code, safe); key changes per section.

### D. Audio to MIDI notes

- **Basic Pitch** (Spotify, ICASSP 2022, arXiv 2203.09893): Apache-2.0; ships TF, CoreML, TFLite and ONNX models; polyphonic, instrument-agnostic, pitch bends; "works best on one instrument at a time", which suits stems. 16,782 parameters; a 7 min 45 s file in 24 s, 951 MB peak on a 2017 MacBook Pro (Python incl. overhead). Paper: beats MI-AMT on all test sets (GuitarSet, MAESTRO, Molina vocals, Slakh, Phenicx) except frame accuracy on MAESTRO/Slakh; on piano, Onsets&Frames 95.2 vs Basic Pitch 70.9 note F1 (no offsets). So: good for bass/guitar/vocal lines, weak for piano.
- **NeuralNote v1** (JUCE plugin, Apache-2.0) shows how to run it from C++: ONNX Runtime (MIT) for the CQT + harmonic stacking feature front-end (`features_model.onnx`), RTNeural (BSD-3) for the CNN split into 4 models. Simpler for us: run the shipped ONNX model whole in ONNX Runtime offline.
- **NeuralNote v2** replaced Basic Pitch with **MuScriptor** (Kyutai/IRCAM, arXiv 2607.08168, July 2026) via **muscriptor.cpp** (MIT, ggml, Metal on macOS, Vulkan on Windows). Weights **CC BY-NC 4.0**. Sizes 100 M / 300 M / 1.3 B. On M1 Pro: small ~3.5x real time GPU, medium ~1.5x GPU, large ~0.5x GPU (NeuralNote README). On its held-out multi-instrument test (model card): 1.3 B Onset F1 60.4, Frame 72.4, Multi F1 47.8, Drums 49.6 vs YourMT3+ 32.5 / 45.5 / 21.9 / 41.4. Instrument conditioning suits stems. No velocity; drums onset-only. Best-quality optional download, labelled non-commercial.
- **YourMT3+**: GPL-3 code, checkpoint licence not stated, Python; superseded by MuScriptor. **MT3**: Apache-2.0 (from memory), T5X/JAX, heavy. **Omnizart**: MIT (from memory), dated.
- **Vocal melody**: Basic Pitch is acceptable; for a cleaner lead line, f0 tracking + note segmentation: **PESTO** (Sony CSL, LGPL-3.0, tiny, ONNX export, ~0.7 ms per ONNX call, 12x real time on a laptop CPU, close to CREPE) or **CREPE** (MIT, from memory; ~800x more params than PESTO, far slower).

### Runtime notes for C++ / Windows

- ONNX Runtime (MIT) covers Beat This, BTC/ChordMini, Basic Pitch, PESTO on macOS (CoreML EP) and Windows (CPU/DirectML). muscriptor.cpp is ggml with Metal/Vulkan. No Python at run time for any recommended item.
- All analysis runs once at import, in the background, on the split stems.

### Not checked

- No listening test of any stretch engine; no model was run; no CPU timings on the M5. Rubber Band real-time/R3/formant details and several licences marked "from memory" were not re-read today. Weights licences "not stated" mean only that the pages read today do not state one.

---

# Appendix F: drum-chart research

## Drum charts "following Drumeo's charting": research (2026-12-21)

Web only. Nothing downloaded, installed or run. "Verified" = read on the cited page today; "from knowledge" = not confirmed on a page today.

### 1. Drumeo's charting conventions

**What Drumeo itself publishes (verified).** Drumeo's beginner guide, [How To Read Drum Music](https://www.drumeo.com/beat/how-to-read-drum-music/), says:
- Drums use round noteheads. Kick and floor tom sit low on the staff, snare and toms in the middle, cymbals at the top with x noteheads.
- Hi-hat played with a stick goes at the top with an x. Hi-hat played with the foot goes at the bottom, stem down.
- Hi-hat marks: "o" above the note means open, "+" means closed, and a circled x means half-open.
- Cross-stick is an x on the snare position. A rimshot is a round notehead with a slash through it.
- Cowbell and other auxiliary sounds use triangle or diamond noteheads.

Layout items in the same guide:
- Tempo in BPM at the top left, then the time signature.
- Repeat barlines, 1st and 2nd endings, D.S. and D.C. al Coda / al Fine.
- One-bar repeat sign, and a multi-bar repeat with a number over it.
- Slash notation meaning "keep time / groove".
- Bar numbers and rehearsal letters for sections.

Other Drumeo and Musora pages:
- A Drumeo beginner lesson uses "b" for ride bell.
- Musora's guide puts the kick in the bottom space, the snare in the middle and the hi-hat above the staff ([musora.com](https://www.musora.com/blog/how-to-learn-drums)).
- Drumeo recommends writing in Musink with two voices: cymbals and hands stems up, feet stems down ([drumeo.com](https://www.drumeo.com/beat/how-to-notate-drum-ideas-quickly-and-creatively/)).

**Not verified.** Drumeo's actual drum key is an image on that page, and the fetch tool cannot read images. These were not confirmed on any Drumeo page:
- the exact line or space for each tom, the ride, the crash, the china, the splash and stacks
- the ride bell notehead (diamond or other)
- the ghost-note style (parentheses are common)
- how many bars Drumeo puts on a line, and its count-in or section-label style

Drumeo's paid sheet music and the app's "Song Notation" sit behind a login. **Action:** someone with a Drumeo account should photograph or describe one Drumeo key and one song chart. Treat this research as a best guess until then.

**Common standard (PAS / Weinberg, *Guide to Standardized Drumset Notation*), from knowledge, book not read.** This is what most modern publishers use, and almost certainly what Drumeo's key follows:

| Instrument | Position | Notehead |
|---|---|---|
| Kick | space 1 (F4) | round |
| Floor tom | space 2 (A4) | round |
| Snare | space 3 (C5) | round |
| Mid tom | line 4 (D5) | round |
| High tom | space 4 (E5) | round |
| Ride | top line (F5) | x |
| Ride bell | top line (F5) | diamond, or x with "b" |
| Hi-hat (stick) | space above the staff (G5) | x |
| Hi-hat (foot) | space below the staff (D4) | x, stem down |
| Crash | ledger line above (A5) | x |
| China / splash / stacks | near the crash | x variants or circled x; publishers differ |

Other marks: ghost notes in parentheses; accents with ">"; flams as grace notes.

Publishers disagree mainly on whether the hi-hat or the ride sits on the top line ([onlinedrummer key](https://onlinedrummer.com/drum-key)). The chart should print its own key at the start, as Drumeo does. Make every position and notehead a table in data, editable later, not hard-coded.

### 2. Automatic drum transcription

| System | Classes out | Reported F (source) | Code licence | Weights licence | C++ path |
|---|---|---|---|---|---|
| **ADTOF** (Zehren et al., ISMIR 2021, *Signals* 2023) | 5: kick, snare, toms (one class), hi-hat (open and closed together), cymbals (crash and ride together) | MDB 86.9, IDMT 94.7, E-GMD 45.0 ([N2N table](https://arxiv.org/html/2509.21739v2)); 0.89 MDB / 0.85 ENST (ISMIR 2024 LBD) | CC BY-NC-SA 4.0 ([repo](https://github.com/MZehren/ADTOF)) | not stated separately; assume NC | TF/Keras CRNN, small. A PyTorch port exists ([ADTOF-pytorch](https://github.com/xavriley/ADTOF-pytorch), about -0.2 % F, no licence file). ONNX export is plausible but untested |
| **Onsets and Frames Drums** (Magenta, E-GMD) | about 9 GM drum classes with velocity (from knowledge) | E-GMD 83.4, MDB 75.2, IDMT 85.7 (N2N table) | Apache-2.0 (Magenta repo) | checkpoint licence not stated on the page; E-GMD data is CC BY 4.0 ([e-gmd](https://magenta.tensorflow.org/datasets/e-gmd)) | TF1, repo archived; conversion needed. **The most commercial-safe**, but weaker on real music |
| **Noise-to-Notes** (2025, diffusion) | 7: kick, snare, tom, hi-hat, crash, ride, bell; velocity | E-GMD 89.7, MDB 87.9, IDMT 94.9 (state of the art) | release and licence not found | not found | about 50M parameters plus foundation-model features; heavy |
| **Melucci et al. 2026** (sequence-to-sequence, synthetic data) | not read | claims state of the art on ENST and MDB ([arXiv 2601.09520](https://arxiv.org/abs/2601.09520v1)) | code on GitHub (ADT_STR), licence not checked | not stated | unknown |
| **Omnizart drum** | unclear | none found | MIT | not stated | its notes say the drum model has "unknown bugs"; Apple Silicon problems. Skip |
| **YourMT3** | GM drums inside a multi-instrument model | not read | **GPL-3.0** | not stated | large transformer. Skip |
| **LarsNet** (separation, not transcription) | 5 stems: kick, snare, toms, hi-hat, cymbals | n/a | not stated | **CC BY-NC 4.0**, 562 MB | useful for splitting crash from ride and for sorting toms afterwards |

Known weak spots:
- Toms and cymbals are still "mediocre", and overlapping hits are the main limit ([ISMIR 2025](https://ismir2025program.ismir.net/poster_130.html)).
- Running on a separated drum stem helps a lot ([arXiv 2509.24853](https://arxiv.org/html/2509.24853v1)).

**Getting to a Drumeo-grade kit.** None of the commercial-safe or personal-use models gives open versus closed hi-hat, crash versus ride versus china, ride bell, or tom 1/2/3 with good accuracy. Plan a second stage:
- **Toms:** cluster tom hits by pitch (spectral centroid or f0) into floor, mid and high.
- **Cymbals:** split cymbal hits by spectral and decay features into crash, ride and bell, with LarsNet stems where personal use allows.
- **Hi-hat:** judge open or closed by decay length.
- **Ghost notes:** snare hits whose velocity is far below the median.

The user corrects the rest in the editable MIDI. That editing step is essential, not optional.

**The band's own takes need no transcription.** The drummer plays an e-kit into Superior Drummer 3, and Live Room keeps every take as MIDI, so those charts come straight from that MIDI with exact articulations. Only imported songs need transcription. Toontrack's own Tracker (in SD3) does audio to MIDI too, but it is aimed at close-mic multitracks; users report stereo mixes need cleanup ([Toontrack forum](https://www.toontrack.com/forums/topic/audio-to-midi)).

**Running from C++.** Export the CRNN to ONNX and run it with ONNX Runtime (MIT; CoreML on Mac, DirectML or CPU on Windows) or CoreML directly. A CRNN like ADTOF is a few MB and runs much faster than real time on CPU. Peak-picking is about 50 lines of C++. Not tested.

**Quantising to the beat grid** (uses the "tempo and bars" step that comes first):
1. Take the beat and downbeat times from the tempo step.
2. For each beat, try candidate grids: 1/16 straight, 1/8 triplet, 1/16 triplet (and 1/32 for fills). Pick the one with the lowest timing error plus a complexity penalty. Snap each onset to it, keeping the original time for playback.
3. Rests and beaming follow from the grid. Flag notes that landed more than 30 ms off the grid for review.

**Recognising repeats:**
1. Turn each bar into a symbol string (instrument + grid slot + ghost/accent).
2. Bars identical to the previous bar get the one-bar repeat sign; n identical bars become a numbered multi-bar repeat.
3. Compare bar blocks (2, 4 or 8 bars) for repeated sections and mark them with repeat barlines or "x3", allowing differences only in a last-bar fill (1st and 2nd endings).
4. Long stretches of a steady groove can be shown as slashes plus "groove", optional.
5. Section names come from the song's own markers (verse, chorus), or from a self-similarity matrix of the audio as rehearsal letters. Keep every simplification reversible: it is a display choice, and the full MIDI is kept.

### 3. Rendering notation

| Library | Licence | Where it runs | Drum staff and custom noteheads | Cursor synced to playback | PDF |
|---|---|---|---|---|---|
| **Verovio** | **LGPL-3.0** ([repo](https://github.com/rism-digital/verovio)) | C++20 library plus JS/WASM; MEI and MusicXML in, SVG out | MEI and MusicXML percussion with x, diamond and other noteheads (SMuFL) | yes: the toolkit gives element times (timemap / getElementsAtTime) and SVG ids for highlighting (from knowledge) | via SVG to PDF (JUCE or another library), or the browser's print |
| **alphaTab** | MPL-2.0 (file-level copyleft, commercial-safe) | TypeScript/JS (C# and Kotlin builds too) | percussion since 1.4; articulations named as in Guitar Pro ([docs](https://alphatab.net/docs/alphatex/percussion)) | yes: a beat-accurate cursor, looping, built-in player; the cursor can follow an external clock | browser print only |
| **VexFlow** | MIT | JS | low-level; any notehead, but layout is yours | yours to build | browser print |
| **OSMD** | BSD-3 | JS, on top of VexFlow; MusicXML in | percussion support not confirmed | cursor exists; playback is a sponsor-only early build ([README](https://unpkg.com/opensheetmusicdisplay@2.0.0/README.md)) | browser print |
| **MuseScore engraving** | GPL-3.0 | C++ | excellent | n/a | excellent. Not linkable into a closed app; calling a user-installed MuseScore CLI as a separate program is possible |
| **LilyPond** | GPL-3.0 | separate program | drummode is excellent | none | the best PDF. Same separate-program route, about 100 MB |

**Exchange format.** MusicXML 4.0 has `<unpitched>` with display-step and display-octave, `<notehead>` and `<instrument>` ([W3C percussion tutorial](https://www.w3.org/2021/06/musicxml40/tutorial/percussion)). Export it so users can open the chart in MuseScore, Dorico or Guitar Pro. MEI is Verovio's native format.

### 4. How existing products do it

- **Drumeo / Musora app:** has "Song Notation" with play-alongs and variable speed (App Store listing). Whether the notation scrolls in sync, and how it is laid out, was not verified (behind a login). Charts are human-made; no automatic tool was found.
- **Songsterr:** an AI tab tool from audio or YouTube on top of a human-made library. Guitar is called "fairly accurate" ([heise](https://heise.de/-10356152)). No independent drum test was found.
- **Moises:** stems, chords, BPM and a metronome. No drum notation found; people take Moises drum stems into other tools.
- **Klangio Drum2Notes:** outputs MIDI, PDF and MusicXML. MusicRadar lists "poor drum transcription" for Klangio's studio ([review](https://www.musicradar.com/music-tech/klang-io-promises-to-turn-audio-into-notated-transcriptions-lead-sheets-and-guitar-tabs-but-does-it-actually-work-klang-io-transcription-studio-review)).
- **Songscription:** MusicRadar says humans will do serious transcription "for the foreseeable future".
- **Melodics:** teaches with its own lessons, not transcription.
- **Logic Session Players:** generate drum parts, not transcriptions. Not checked further.
- **Common complaints:** toms and cymbals mislabelled, kick confused with bass, busy mixes, tempo-map misalignment.

### Recommendation

**Transcription**
- **Primary, labelled personal use (non-commercial weights):** ADTOF (or its PyTorch port), exported to ONNX and run on the drum stem from the split. Add the second-stage classifier above, beat-grid quantising from the tempo step, then editable MIDI using SD3/GM note numbers.
- **Commercial-safe fallback:** Magenta Onsets and Frames Drums (Apache-2.0 code, E-GMD CC BY 4.0). Confirm the checkpoint's licence first.
- **Watch:** Noise-to-Notes and Melucci 2026 if their weights are released under a permissive licence.
- **The band's own takes:** take the chart from the recorded SD3 MIDI directly.

**Rendering (commercial-safe)**
- Use **Verovio** (LGPL: link it dynamically, or ship the WASM build in a web view) for desktop SVG and PDF, and the same Verovio JS/WASM on the phone page. One engine and one drum key means the phone, desktop and PDF look identical. The scrolling cursor is driven by the app's transport position mapped through the timemap.
- **alphaTab** (MPL-2.0) is the strong alternative for the phone: a ready-made cursor and percussion. But it is web-only and uses Guitar Pro's percussion model.
- Also write MusicXML for exchange.
- Keep the drum key (positions and noteheads) as one data table, so it can be matched to Drumeo's real key once someone has seen it.
