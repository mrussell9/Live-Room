# Room check: P7 (six amps) and D8 (a real guitar)

For `docs/nam-plan.md` 5d step P7 and 5e step D8. Two scripts, one command each, run from the repo folder in a Terminal.
About 30 minutes in all: **P7 about 15 minutes, no guitar needed; D8 about 12 minutes, with the guitarist.** With only 20
minutes, do D8 first, then P7 with `--minutes 5` (a five-minute pass does not set `bandRoom`; it only finds a failure).

## Before: what to plug in and quit
- The UMC1820 on USB, powered, 48 kHz. A guitar in **input 1** (a cable straight into the interface's front input, or
  through the noisy pedal for the last D8 steps). Headphones or monitors on **outputs 1-2**. Turn the monitor volume down.
- **Quit the band's Live Room** (Live Room > Quit). The scripts refuse to start while it, or any other test copy, runs.
- On mains for the first run. Nothing in the Mac's settings is changed by any script.
- Build once if the source changed: `cmake --build build-drums`. Do not rebuild while a script runs.

## The commands, in order
1. **P7, muted, nobody plays:** `python3 Tests/umc_six_amps.py`
   Six made-up amp players at 64 samples, Superior Drummer 3 playing, every Doubler on, Transpose on for three, boards
   filled to the band's limit (30), a scene change every 4 s, a footswitch every 1.5 s, a file added every 30 s, ten minutes.
   Nothing is heard. Setup takes about 4 minutes before the ten.
2. **D8, unmuted, with the guitarist:** `python3 Tests/umc_guitar_doubler.py`
   (`--input 2` for another input, `--outputs 3-4` for another pair, `--block 128` for another buffer.) It prints each
   step, you press Enter to start and Enter to finish, then `y` or `n` and any note. Nine steps, ten-second holds in two.
3. **Optional, Low Power Mode** (see below): `python3 Tests/umc_six_amps.py --label "battery, Low Power Mode"`

## What pass looks like
**P7** (it prints its own verdict and `bandRoom`): 0 late blocks, 0 device overruns, slowest block under 70 % of the block
(933 us of the 1333 us a block of 64 lasts at 48 kHz), no bad block, every pedal playing at every check. It then says what `bandRoom` the
figures support (eight tenths of the highest passing count; in proportion lower if a point costs over 1.5 % of the block).
If that is under 21 the owner chooses between fewer pedals and amp sounds at Lite. If the boards cannot reach the limit
it says so (`--room` sets the limit tried).
**D8**: each step's count within its expected range (about the notes struck; none in the held chord, the bend after
the strike, or the hiss), and "y" to every "Did it sound right?". The table at the end says which way to move the detector
(the ratio down towards 1.5 for lost hits; up towards 2.0 for new distances in held notes; `apartMs` to 1/16 for hiss).
A count that is right with an ear that says no is not a detector question: tell the architect.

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
