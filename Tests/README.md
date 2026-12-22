# Checks that drive a test copy of Live Room

Each script starts its own copy of the app (its own data folder under `$TMPDIR/liveroom-tests`, silent,
answering only on 127.0.0.1 from port 8751), drives it over HTTP and stops it by process id. The real app and
its data folder are never written to; its `session.xml`, `plugins.xml`, `audio.xml` and `levels.xml` are read
once to make the test band. Superior Drummer 3 and its core sound library must be installed.

    cmake --build build-drums                 # the copy that is tested (or set LIVEROOM_TEST_APP)
    python3 Tests/drum_settings.py            # Superior Drummer's own curves and hi-hat positions: written from Live Room, read back, put into a new kit
    python3 Tests/my_kit.py                   # the player's own kit: pads keep their place when the kit changes, moving, removing, kept with the member
    python3 Tests/my_kit_page.py              # the phone's My kit section: adding a pad by hitting it, choosing its place
    python3 Tests/pad_levels.py               # the level of each way of hitting a drum (the hi-hat's closed, open, pedal)
    swiftc -O Tests/wk.swift -o "$TMPDIR/liveroom-tests/wk"   # the phone page in WebKit, for those below
    python3 Tests/drum_page.py                # the Superior Drummer screen: one view around the piece chosen on the kit
    python3 Tests/velocity_page.py            # the velocity curve on that screen
    python3 Tests/pad_levels_page.py          # the hi-hat's levels (and each drum's) on that screen
    python3 Tests/plugin_failed.py            # a plugin that is not on this Mac told from one that will not load; Load it again keeps the settings through failing again, a save and the song read again, then loads with them; what a band take holds for players whose plugins failed (silent wet, the dry track, the notes); Load it again during a take. Needs Tone King and Superior Drummer 3; touches neither (a missing file and an empty folder of the test's own)
    python3 Tests/mixer_pan.py                # the mix engine: pan in the Main mix and in each player's mix, mute in a mix, each mix's limiter, the meter before the Main mix volume (no kit needed)
    python3 Tests/phone_pedals.py             # the phones and the built-in amp's pedals (docs/nam-plan.md 5d P5): `shape`, `board`, `states`, `param` with `shape`; two phones, a phone across a restart, a stale turn refused; a band of its own (no kit needed)
    python3 Tests/phone_page.py               # the phone page itself (remote.html) drawn in WebKit at 390 x 844: My mix (pan read-outs, a channel opened, one output, doubled), the Doubler's lines on Levels, pedal cards by board entry and their states, a `shape` change while open; fails on any page or console error; pictures to LIVEROOM_PHONE_SHOTS; a band of its own
    python3 Tests/mix_doubler.py              # the mix engine's rules for a doubled amp (docs/nam-plan.md 5e section 5): a mix on one output and the Main mix on one output hear the played take alone, the pan is not used and comes back; a band of its own, nothing of the real band read (no kit needed)
    python3 Tests/umc_six_amps.py --dry-run   # P7, the room check (docs/room-check-d8-p7.md): six amps, Superior Drummer, boards at the band's limit, every Doubler on, scenes and footswitches, ten minutes on the band's interface at 64 samples (no --dry-run), muted; --dry-run is 20 s on the Mac's own output at 512. Refuses while the installed app or another copy runs. Low Power Mode (optional): run it on battery with the mode turned on by the owner (never by a script) and `--label`
    python3 Tests/umc_guitar_doubler.py --dry-run   # D8, guided by the keyboard, unmuted on the interface: counts of the Doubler's attacks for each way of playing, which way to move the detector; only counts and notes are kept, no audio
    python3 Tests/amp_wide_path.py            # the built-in amp reads its sounds from a folder named with letters beyond ASCII (on Windows a narrow path lost them: docs/windows-port-plan.md 2.2)
    python Tests/start_check.py               # Windows only (docs/windows-port-plan.md 2.5.1): the program's entry point is the start check (Source/win/StartCheck.c), the one file built without AVX2; its object holds no instruction beyond plain x86-64 and asks nothing of the runtime but its entry; with LIVEROOM_OLD_PROCESSOR a test copy ends in two seconds with 64 and an empty data folder; without, it starts as before
    python3 Tests/no_amp_stays.py             # "No amp" on a player's second guitar or bass stays through a save, a restart and a scene recall in a band with stageRoom; an old band and an old scene (no stageRoom) read as they always did (no kit needed)
    python3 Tests/denormal_blocks.py          # denormals on the audio thread (docs/windows-port-plan.md 2.5): a song of its own whose clips are numbers below a float's ordinary form; what a device block costs with them against ordinary clips, and on Windows the Main mix holds nothing but 0 (the whole block runs with them off there); a band of its own, muted (no kit needed)

    python3 Tests/track_input_target.py       # what Record take says and does with tracks of no one (the refusal's words, "1 track", `recordBand` leaves them out and puts arming back), and a take put back after the copy is killed mid-take (journal, the track once, the track gone from the saved song, a count-in that wrote nothing); one copy, nobody in the band at first
    python3 Tests/track_input_heap.py         # heap calls on the device's own thread of a whole test copy while a track's input is heard and recorded (Tests/heap_audio_thread.c put into the copy by LIVEROOM_TEST_INSERT, which lr.start passes on as DYLD_INSERT_LIBRARIES to the copy alone); runs the track_input_* checks; exit 1 on any call from a place of ours or from JUCE's graph (docs/realtime-rules.md 3.13: the graph made about 4 a block until cmake/juce_changes.cmake changed three lines of JUCE, 2026-12-21)
    python3 Tests/backing_song_model.py       # backing songs, the model (docs/stem-split-plan.md M1): an old song saved again byte for byte; IMPORT, track and clip as one undo step, into the open song or a new one; the rules of part; a separation laid from a made-up manifest (Parts of <name>, a closed Drums folder, the Original muted), its parts refusing to move alone; Mix them like other tracks and back; save and open again; laid after a take, and when another song is opened (once); export without the backing; a band of its own (nobody in it)
    python3 Tests/export_same.py run <folder>  # a fixture song of ordinary tracks exported (mix and stems) by the copy LIVEROOM_TEST_APP names; `compare <a> <b>` compares two folders sample for sample (the track-inputs step: ordinary playback unchanged against the build before it)

The helper program that imports a song and separates it into parts (`liveroom-media`, docs/stem-split-plan.md appendix A;
built only when CMake was given `-DLIVEROOM_MLX_DIR=<folder of MLX>`, else these are skipped with exit 77). They start
no test copy, open no device and make no sound: the helper is run as a command-line program on made-up sound, through
`Tests/media.py`; the arithmetic and the made-up sound are `Tests/split_ref.cpp`, which the checks build with clang++.

    python3 Tests/import_formats.py           # wav, aiff, flac, Apple Lossless at four rates and three depths, mono and stereo; AAC made with afconvert; an mp3 fixture (made-up); the right length to the sample; the file's own samples at its own rate; against a converter of the check's own at another; a sweep brought down leaves no alias; loudness and true peak on tones of known value
    python3 Tests/split_sum.py                # the null test: thirteen parts add up to the Original within -120 dBFS, every length equal (test engine, no model file)
    python3 Tests/split_align.py              # every part at the right sample: compared, sample for sample, with what the test engine must give (chunking, padding, delay removal, residuals, both rate conversions)
    python3 Tests/split_edges.py              # the edge inputs: shorter than a chunk, one sample, a prime length, mono, six channels, 22.05 to 96 kHz, 16-bit to float, silence, DC, a full-scale square
    python3 Tests/split_cancel.py             # cancel (the Original stays, no job folder); pause and resume; killed by its process id in each stage, then carried on: the same files byte for byte; stdin ended; Start again; another pack
    python3 Tests/split_fail.py               # every refusal: unreadable, protected, tooLong, noSpace, modelMissing, modelDamaged (one byte changed), outOfMemory, internal; what each leaves behind
    LIVEROOM_TEST_MODELS=<pack folder> python3 Tests/split_models.py   # the real models on made-up sound: the null test, lag 0, no rise at the joins between chunks, the helper's memory ceiling (two minutes of the graphics processor)
    LIVEROOM_TEST_MODELS=<pack folder> LIVEROOM_TEST_TRIAL=<trial folder> python3 Tests/split_bench.py   # time and peak memory for the trial's made-up four-minute song, and every part against the trial's own (seven minutes)

A pack is made from the trial's converted weights by `python3 tools/stem-models/make_pack.py --from <trial>/out/mlx --to <folder outside the repository>`
(the weights are never in the repository).

Don't rebuild while a copy is running: relinking the app stops the copy.

On Windows (docs/windows-port-plan.md section 6; `python Tests\<name>.py`, the work folder is `%TEMP%\liveroom-tests`): the
built-in amp's own checks have a Windows form since step W3: `platform_seam.py`, `amp_wide_path.py`, `amp_bench.py`
(`--plain` builds it without /arch:AVX2 beside the usual one, for the comparison), `amp_cost.py`, `amp_doubler.py`,
`amp_transpose.py`, `amp_hold.py`, `amp_engine.py`. Those that build a small program find the compiler through
`Tests/win_tools.py` (Clang from Visual Studio's Build Tools; no prepared command prompt) and build it for a processor
with AVX2, as the whole app is built there (the plan's 2.5.1): the Windows prints and pass marks are of that build and
are never held against a plain one's. `start_check.py` holds the one file that is not built so. Heap calls are not counted on Windows yet (step W5):
each of these says so where a Mac counts them, and a check that speaks of the heap proves only its other parts there.

Two sessions running checks at once (2026-12-18): each run has a work folder of its own, `$TMPDIR/liveroom-tests/run-<process id>`
(its data folder, pid, port and driver folders; folders older than a day are removed at the next run; the plugin scan stays
in `$TMPDIR/liveroom-tests/plugin-cache`), and the one place for a test copy is a lock, `$TMPDIR/liveroom-tests/slot.lock`
(`lr._take_slot`, taken by the first `lr.start`, `lr.once` or `lr.scan_plugins` and held until the run ends, so a check's own
stop and restart cannot lose its place to another run; a second run says "waiting for the test copy slot" and waits).
`LIVEROOM_TEST_DIR` still sets the work folder by hand. A run of an older `lr.py` does not take the lock.

`amp_cost.py` and `amp_engine.py` skip (exit 77, `lr.need_full_speed`) while the Mac is in Low Power Mode: their timing windows
are for full speed. Studio checks that need an Apple effect (AUDelay...) use `lr.fixture_band(..., apple_effects=True)`:
NO_PLUGINS plus the Apple Audio Units from the tests' own scan (skipped without it). `amp_board_proof.py` is run by `amp_page.py`
in Blender's Python; by hand with another Python it skips if numpy is missing.
