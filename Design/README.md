# Live Room redesign: walkthrough

Design only. Nothing in the app has been changed. Every mockup is a static page you can open in a browser; every spec lists where each of today's functions goes, so nothing is lost.

## How to read this

1. [01-findings.md](01-findings.md): what the professional programs share, what Live Room is missing, why it looks generic today.
2. [02-direction.md](02-direction.md): the rules every screen follows (structure, colours, components, wording, keys).
3. The designs, one part at a time (below). Open the mockup page for the full set of screens; the spec beside it explains every control.

| Part | Mockups | Spec |
|---|---|---|
| App frame and shared parts | [mockups/shell.html](mockups/shell.html) | [02-direction.md](02-direction.md) |
| Stage | [mockups/stage.html](mockups/stage.html) | [03-stage.md](03-stage.md) |
| Mixer | [mockups/mixer.html](mockups/mixer.html) | [04-mixer-and-phone.md](04-mixer-and-phone.md) |
| Phone remote | [mockups/phone.html](mockups/phone.html) | [04-mixer-and-phone.md](04-mixer-and-phone.md) |
| Phone: Neural Amp Modeler's screen | [mockups/phone-amp.html](mockups/phone-amp.html) | [08-phone-amp.md](08-phone-amp.md) |
| Studio, main window | [mockups/studio.html](mockups/studio.html) | [05-studio.md](05-studio.md) |
| Studio, lower zone and sheets | [mockups/studio-lower.html](mockups/studio-lower.html) | [06-studio-lower.md](06-studio-lower.md) |

The screens as they are today are in [current/](current/), for comparison. The research behind all of it is in [research/](research/).

## What changes everywhere

- **A real menu bar** (File, Edit, View, Track, Transport, Window, Help) listing every shortcut.
- **A slim shared strip** with only global things: the three tabs, recording state with Stop, the audio engine's health (green, orange or red, clickable), phones connected, one output level with a proper meter, settings. Everything else moves to the tab it belongs to.
- **One of each idea.** One way to record a take, one tempo, one output master, one channel strip used on all three tabs.
- **A console look.** Neutral greys, panels divided by thin lines, small square lit buttons, tight spacing, numbers on every level.
- **Colour means something.** Red is record, armed or clipping. Yellow is solo. Blue is mute. Green is signal. Player and instrument colours appear only as stripes on names, clips and strips.
- **A help line** along the bottom says what the thing under the pointer is, its shortcut, and what the modifier keys do. It can be hidden.

## Stage

![Stage, Perform mode while recording](previews/stage.png)

- The room stays, toned down so the controls read against it.
- Each player has a marker on the floor with a small strip per instrument: live light, mute, level, meter, clip light, and what it plays through.
- One Stage (revised 2026-12-07, one home per setting): markers in a lane along the front of the room show status only (live light, M, meter, orange warnings, the Mix link); **Player settings** at the right is the one place a player is set up (input, sound, amp, save, remove). Levels are on the Mixes tab.
- The drummer gets one kit editor (pads and notes with Learn, velocity curve, hi-hat pedal) in place of three separate windows.

![Stage, drummer selected with the kit editor](previews/stage-drum-kit.png)

## Mixer

![Mixer, main mix](previews/mixer.png)

- Pick whose mix along the top (Main mix, Yash, John, Mason); the same faders then show that mix. A player's mix tints the screen and says whose it is.
- Channels are grouped by player. The chosen mix's own strip and the output master are pinned at the right.
- A "more me" control for each player's mix, and a grid overview of every send for when you want the whole picture.

## Phone remote

![Phone, first screens](previews/phone.png)

- "More me" comes first, then four groups (vocals, guitars, bass, drums) that open into single channels.
- Tabs along the bottom: My mix, My sound, Kit (drummer), Song.
- Headphone level and mute stay under the thumb. If the phone drops off Wi-Fi the screen holds the last levels and says it is reconnecting.

## Studio

![Studio, a song mid-work](previews/studio.png)

- Classic layout: toolbar with transport, two counters (bars and time), loop, punch, click, tools, snap and zoom; track headers at the left; ruler, markers and clips in the middle.
- Three panels each open with one key: Inspector (I), Browser (B), and the lower zone with Mixer (X), Editor (E) and Effects (D).
- Track headers reflow with height and always keep name, I R M S and a meter. Wet, dry, MIDI, output and bus are plain words, not chips that look like buttons.
- A smart pointer: where you grab a clip decides what happens (move, trim, fade, gain, select a range).

![Studio, header sizes, pointer zones, take lanes](previews/studio-closeups.png)

![Studio, song mixer in the lower zone](previews/studio-mixer.png)

![Studio, clip editor and effect picker](previews/studio-editor-effects.png)

- The song mixer uses the same strip as the Mixer tab, with effects, sends and output on every strip, and can fill the whole Studio as a big console.
- Drum MIDI is shown as a grid with your kit's piece names, not piano keys.
- Effects are a left-to-right chain with a searchable picker.

## Settled between the designers

These were conflicts between the designers; I chose so the designs agree.

- The name plate sits at the bottom of every strip.
- Track colour settings are a Studio page in the one Settings window.
- Effects opens with D. Double-clicking an audio clip opens it in the Editor.
- Add player is always in the Stage toolbar (Perform / Edit was removed on 2026-12-07).
- Every setting has exactly one home (2026-12-07). A mix's output and click live in the Mixes toolbar only.
- The window's smallest width is 1240.

## Decisions that are yours

1. **Space plays the song on every tab, and the click moves to K.** Today Space starts the click on Stage and Mixer.
2. **Main mix and output master.** Today they are the same control. The design draws two; either the engine splits them or the design merges them.
3. (Settled 2026-12-07: the Stage has no faders and no Perform mode; levels are on the Mixes tab.)
4. **How dark the room is.** It is drawn at about half brightness.
5. **Dry and MIDI copies in a band take:** shown as slim rows under each player (as drawn) or folded away until asked for.
6. **Every song gets a Song master automatically**, or only when you add one (as today).
7. **Default colours.** Bass blue and drums pink sit close to mute blue and record red; the designers suggest shifting them.
8. **Setup on the phone.** Whether room setup and "other rooms" stay on the phone page or move to the desktop only.
9. **Build order.** Several drawn things need new engine work, not just new screens: a tuner, input monitoring in the Studio, pan and solo inside player mixes, the audio clip editor, in-device plugin settings, automation recording (touch and latch), and a stored "more me". Each spec has its full list.

Each spec ends with its own longer list of open questions.

## Not verified

- Pixel sizes taken from other programs are estimates; no vendor publishes them.
- The Pro Tools details are the weakest-sourced part of the research (Avid's pages refused to load).
- Whether the shared strip can double as the window's title bar needs checking in JUCE.
- The mockups were checked as rendered images, not on a real phone.
