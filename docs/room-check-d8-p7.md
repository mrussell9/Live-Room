# Room check: P7 (six amps) and D8 (a real guitar)

For `docs/nam-plan.md` 5d step P7 and 5e step D8. Two scripts, one command each, run from the repo folder in a Terminal.
About 30 minutes in all: **P7 about 15 minutes, no guitar needed; D8 about 15 minutes, with the guitarist.** With only 20
minutes, do D8 first, then P7 with `--minutes 5` (a five-minute pass does not set `bandRoom`; it only finds a failure).

## Decided 2026-12-13: these checks no longer hold up the deploy
The architect's decision, with its reasons, is `docs/nam-plan.md` 5e section 18. In short:
- **The new Live Room may be installed first, with the owner's yes.** Both checks are done the next time the band is at
  the interface. Until then nothing they guard is met by accident: the built-in amp is silent until a player adds an amp
  sound of their own, a board is empty until somebody adds a pedal file, and the Doubler is off for everybody.
- **Until P7 is done the band's limit for pedals (`bandRoom`) is 22, not 30.** That is what the measurement on this Mac's
  own output supports (ten minutes at 64 samples, boards at 28: no late block, the slowest block 62.7 % of its time). P7 on
  the interface may raise it, to 30 at most. Raising it takes nothing from anybody; lowering it later could take a pedal off
  a board, which is why it starts low.
- **Best done before the band adds pedals of its own.** Nothing is forbidden if it comes after.
- **Nothing about how the Doubler listens is changed in the room.** The counts and your notes go to the architect.

## Before: what to plug in and quit
- The UMC1820 on USB, powered, 48 kHz. A guitar in **input 1** (a cable straight into the interface's front input, or
  through the noisy pedal for the last D8 steps). Headphones or monitors on **outputs 1-2**. Turn the monitor volume down.
- **Quit the band's Live Room** (Live Room > Quit). The scripts refuse to start while it, or any other test copy, runs.
- On mains for the first run. Nothing in the Mac's settings is changed by any script.
- Build once if the source changed: `cmake --build build-drums`. Do not rebuild while a script runs.

## The commands, in order
1. **P7, muted, nobody plays:** `python3 Tests/umc_six_amps.py`
   Six made-up amp players at 64 samples, Superior Drummer 3 playing a kit, every Doubler on, Transpose on for all six,
   boards filled to the limit tried (30), a scene change every 4 s, a footswitch every 1.5 s, a file added every 30 s, ten
   minutes. Nothing is heard. Setup takes about 4 minutes before the ten.
   **If it passes and the slowest block is under 60 %, once more:** `python3 Tests/umc_six_amps.py --room 36`
2. **D8, unmuted, with the guitarist:** `python3 Tests/umc_guitar_doubler.py --block 128`
   (`--input 2` for another input, `--outputs 3-4` for another pair. **128 samples is the buffer the band plays at unless
   you changed it in Audio settings; if you play at 64, use `--block 64`.** The count is the same at either: the buffer is
   chosen so that the guitarist hears what he will hear at rehearsal.) It prints each step, you press Enter to start and
   Enter to finish, then `y` or `n` and any note.
3. **Optional, Low Power Mode** (see below): `python3 Tests/umc_six_amps.py --label "battery, Low Power Mode"`

## What pass looks like
**P7** (it prints its own verdict and `bandRoom`): 0 late blocks, 0 device overruns, slowest block under 70 % of the block
(933 us of the 1333 us a block of 64 lasts at 48 kHz), no bad block, every pedal playing at every check. It then says what `bandRoom` the
figures support (eight tenths of the highest passing count; in proportion lower if a point costs over 1.5 % of the block).
The app's limit then becomes that number, and no more than 30. If it is under 22 the limit comes down, and the owner is
told first which boards, if any, lose a pedal. If it is under 21 the owner chooses between fewer pedals and amp sounds at Lite.

**D8**: "y" to every "Did it sound right?", and each step's count where it should be:
- **Struck notes, strums, the muted riff:** about the notes struck (17 to 23 for twenty, 14 to 18 for sixteen). Play the
  muted riff at an easy pace, under about ten notes a second: the Doubler waits 80 ms after each note it finds, on purpose.
- **A held chord: exactly 1 for each hold. A bend with vibrato: exactly 1.** Each hold is counted by itself: strings
  still, Enter, strike once, ten seconds with no hand on the strings, Enter, and only then stop the strings. The chord five
  times, the bend three times. 0 means the strike was not found (check the guitar's level first). 2 or more means the
  Doubler took a new distance inside a held note, which is what these steps are there to catch. One such in the eight
  holds changes nothing; two or more, or a held note you hear move, and the architect looks again.
- **The noisy pedal with nobody playing: none.**
- **What the guitarist hears** is his plain guitar on the left and the second take on the right, with no amp sound and no
  cab in the way (a made-up amp sound would hide what is being judged), at a Spread of 6 ms, the value a player gets.

The table at the end says which way the detector would move (the ratio down towards 1.5 for lost hits; up towards 2.0 for
new distances in held notes; `apartMs` to 1/16 for hiss). **It is not moved in the room.** The ear decides whether anything
changes and the count says which way: a step that sounded right changes nothing by its count alone. A count that is right
with an ear that says no is not a detector question either. All of it goes to the architect.

## Low Power Mode, optional (5d 15b)
Unplug the Mac so it runs on battery and **turn Low Power Mode on yourself** (System Settings > Battery). Run command 3.
The script prints "battery, Low Power Mode on" in its first line. Nothing in the scripts or by Claude changes the setting;
turn it back off yourself afterwards. The question: are the audio thread's blocks late there with the same six amps?
If yes, that is not a matter of the count: tell the architect (the app should say the Mac is saving power).

## Stopping, and afterwards
- **Ctrl-C** in the Terminal: the script stops its own test copy, by process id, and prints what it had.
- If a copy is left (the script warns): `ps -axo pid,command | grep "MacOS/Live Room" | grep -v grep`, then
  `kill <pid>` of the one whose path contains `build-drums`. **Never** `pkill -f "MacOS/Live Room"`: it would stop the
  band's app too. Or `python3 -c "import sys; sys.path.insert(0,'Tests'); import lr; lr.stop()"`.
- Nothing is recorded: the logs hold counts and your notes (the path is printed; under `$TMPDIR/liveroom-tests-pedals`).
  No audio and no take is saved.
- When both are done, check only the band's app can be running, then the owner starts Live Room as usual (the band's app
  is never started or touched by these scripts).
- Dry runs (on the Mac's own output, muted, no input): `python3 Tests/umc_six_amps.py --dry-run` (20 s),
  `python3 Tests/umc_guitar_doubler.py --dry-run`.

## Before the room: what the two scripts still need (qa-tester; `docs/nam-plan.md` 5e section 18)
This page says what the checks will do. As committed in `f38d96b` the scripts differ from it in these places, and are
brought to it before the room, each with one `--dry-run` afterwards:
- **`Tests/umc_six_amps.py`:** Transpose on all six (it is on three); the drummer with a kit of Superior Drummer's own
  library loaded and played (it is in the state it starts in, with no kit, about 80 microseconds a block); the report
  names the device's inputs and outputs.
- **`Tests/umc_guitar_doubler.py`:** starts at 128 samples and prints which buffer it runs at (it starts at 64); a held
  chord and a bend read one hold at a time, each expected to count exactly 1, the chord five times and the bend three (it
  reads five strikes as one step and passes 4 to 6, and passes 1 to 2 for the bend); played through a made-up amp sound of
  one tap (`amp_models.one_tap`) with Cab off (it plays through a made-up amp sound of random numbers and a made-up cab
  of 43 ms of noise); Spread 6 ms (it is 8); the muted riff's line says the pace; the last table says that nothing is
  moved in the room; `--sound <file>` for an amp sound the owner has with him.
- **Until the guitar script is changed,** read its two steps like this: a held chord, five strikes: 5 is right, and
  anything over 5 is either an extra inside a hold or a hand landing on ringing strings; a bend: 1 is right and 2 is an
  extra, whatever the script prints beside it.

**The stand-in of 2026-12-13** (qa-tester, `f38d96b`; this Mac's own output, 64 samples, 48 kHz, muted, on mains, ten
minutes): six made-up amps, every Doubler on, Transpose on three, Superior Drummer with no kit, boards counted 26.58, 27.14
and 28.04 of 30. 0 late blocks, 0 device overruns, the slowest block 836 microseconds (62.7 %; an earlier run 53 %), the
average 33.4 %, 1.10 % of a block for each point of the count. Not measured by it: the interface's own driver, a drummer
with a kit, Transpose on six, the limit of 30 itself, Low Power Mode. Those are what P7 on the interface is still for.
