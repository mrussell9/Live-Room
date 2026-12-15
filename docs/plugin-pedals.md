# The pedals inside each amp plugin

By plugin-host, 2026-12-09, in two passes. Sections 1 to 7 were written from files and manuals with no plugin loaded, for the stage-artist (the `BOARDS` table in `art/pedals.py`). Section 8 was added the same evening with the three plugins loaded in a muted test copy (`Tests/plugin_pedals.py`), for the live Stage's pedal close-up (`docs/stage-photoreal-plan.md` 9.5): every control's parameter, range, steps and direction. What the loaded plugins showed has been corrected into sections 3, 4 and 6 and is marked "seen in the plugin's window". No app code changed.

**2026-12-15 (plugin-host; `docs/cleanup-old-stage.md` step 5, `docs/stage-photoreal-plan.md` 10.7):** the Stage's pedal calls of section 9 were taken out with the dropped 3D room: `Source/PluginPedals.h/.cpp`, their declarations in `Engine.h`, the lamp timer's line, the pedal half of Edit > Undo on the Stage, the two test aids (`/pedals`, the `pedal` command), and the two tests this document names, `Tests/plugin_pedals.py` and `Tests/stage_pedals.py`. They are in git under the tag `live-room-prototype`. Sections 1 to 8 stand as what was learned about the three plugins' parameters on 2026-12-09 and 2026-12-10, no longer held by a test; section 9 is the record of code that is gone. The phone's plugin pages never used these calls: they list a plugin's parameters as the plugin gives them and set them with `param`.

The plugins' pictures are reference for effect type, colour, layout and counts only. Nothing here is to be traced, copied or used as a texture, and no pedal carries a name, logo or the makers' line art.

## 1. Which plugins

`pluginsFor` (`Source/Engine.cpp`) offers a guitar "Nolly" and "Tone King", a bass "Darkglass", a voice "Mantra", and drums and keys "Superior Drummer". The Stage art map (`Source/StageArt.cpp`, `Source/Art.h`, `art/amps.py`) draws amps for the first three only. Installed in `/Library/Audio/Plug-Ins/VST3`:

| Plugin (installed version) | Offered to | Stage art today | Pedals drawn in the plugin |
|---|---|---|---|
| Archetype Nolly X 1.0.2 | Guitar | `nolly_<head>_<cab>`, 4 heads x 4 cabs | 4 before the amp, 2 after |
| Tone King Imperial MKII X 1.0.0 | Guitar | `toneking_<colour>`, 4 colours | A wah and 3 before the amp, 3 after |
| Darkglass Ultimate 1.0.1 | Bass | `darkglass_<cab>_<pedal>`, 2 cabs x 2 preamp pedals | 4 before the preamp, the preamp pedal itself, 2 after |
| Mantra 1.1.1 | Voice | none | None: a vocal channel of modules, no stomp boxes |
| Superior Drummer 3 | Drums, keys | the kit | None |

All three amp plugins are by the same maker and share one layout: a "Pre FX" page of stomp boxes in a row (left to right is signal order), then amp, cab, EQ, and a "Post FX" page that is also drawn as stomp boxes.

## 2. Archetype Nolly X (guitar)

Signal order: guitar -> Compressor -> Overdrive 1 -> Delay 1 -> Overdrive 2 -> amp -> cab -> EQ -> Delay 2 -> Reverb.

Shared look: upright stomp boxes of one size, about 1 wide to 1.65 deep, a brushed anodised top in one colour over a dark base, black skirted knobs with a white pointer dot and a ring of scale dots, a small violet lamp in the middle, one chrome footswitch on a hex nut at the bottom centre, jacks on both sides. The compressor has dark lettering, the others white.

### Before the amp (the pedalboard)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 1 | Compressor | Yes | Brushed silver `#D0CFCB` | 2, side by side at the top | 1 | A mini toggle below and between the knobs |
| 2 | Overdrive | Yes | Sea green `#5F9C8E` | 3, two at the top and one centred below | 1 | A mini toggle between the top two knobs |
| 3 | Delay (short, before the amp) | Yes | Purple `#9170A0` | 4, two by two | 1 | A small dark read-out at the top centre between the upper knobs; a mini toggle in the middle of the four |
| 4 | Overdrive (second, with bass and treble) | Yes | Burnt orange `#D07750` | 4, two by two | 1 | Nothing else |

### After the amp (drawn as pedals too)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 5 | Delay (stereo, tap tempo) | Yes, double width (about 1.25 wide to 1 deep) | Slate blue-grey `#7C9397` | 6: one each side of the read-out, four in a row below | 2, bottom left and bottom right, a lamp beside each | A wide read-out at the top centre; two mini toggles above it |
| 6 | Reverb | Yes, standard size | Dusty burgundy `#A76D78` | 4, two by two | 1 | Nothing else |

Left out: nothing is drawn as a rack. The gate, transpose and doubler are header controls, the 9-band EQ is a panel, the room reverb belongs to the cab page; none is a pedal.

## 3. Tone King Imperial MKII X (guitar)

Signal order: guitar -> Wah -> Compressor -> Overdrive 1 -> Overdrive 2 -> amp (its own spring reverb and tremolo are on the amp) -> cab -> EQ -> Chorus -> Delay -> Reverb. The wah has its own page ahead of Pre FX; the manual does not state the order in a sentence, the order of the pages gives it.

Shared look: a flat brushed-aluminium top plate, the same pale silver on every pedal (`#C1C1C1`), set into a body whose colour shows as a rim round the plate and as the skirt below it. So from above each pedal reads as silver with a coloured edge; from the player's side the coloured skirt shows. Seen in the plugin's window: cream chicken-head pointer knobs on every pedal (a knob that is out of use is drawn dark grey), each in a thin numbered scale ring of the pedal's own colour; one chrome footswitch on a hex nut at the bottom centre; a small lamp to the right of the footswitch, bright blue-white when lit and a dark hole when not; the lettering is in the pedal's colour, the name in a script hand (not ours to copy).

### Before the amp (the pedalboard)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 0 | Wah, with an auto-wah mode | A treadle pedal, not a box | Black, dark grey ribbed rubber tread `#4B4B4B` in a brushed silver frame | 0 on the pedal (its four settings are drawn beside it) | 0 (the treadle; on/off is a switch beside it) | Long rocker, slightly wider at the toe (the top in the plugin's picture) than the heel, a pivot pin showing on each side at mid length. The treadle tilts with its position: heel down at 0 %, toe down at 100 % |
| 1 | Compressor | Yes | Warm grey (taupe) body: rim `#868377`, skirt `#45433B` | 3, two at the top and one centred below | 1 | A mini toggle between the top two knobs; a row of eleven small dots across the face below the knobs (a gain-reduction meter: not a parameter, so nothing the Stage can light) |
| 2 | Overdrive | Yes | Teal body: rim `#478B8A`, skirt `#1D4B4A` | 4, two by two | 1 | Nothing else |
| 3 | Overdrive (second) | Yes | Copper red body: rim `#8A503C`, skirt `#472219` | 4, two by two | 1 | Same layout as the first, colour apart |

### After the amp (drawn as pedals too)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 4 | Chorus | Yes, standard size | Blue-grey body: rim `#7C8C91`, skirt `#404A4F` | 3, two at the top and one centred below | 1 | Nothing else |
| 5 | Delay (stereo, tap tempo) | Yes, double width (about 1.2 wide to 1 deep) | Amber-brown body: rim `#99652D`, skirt `#523018` | 6: one each side of the read-out, four in a row below | 2, bottom left and bottom right, a lamp on the inner side of each | A wide grey-green read-out (`#626A5E`) at the top centre; two mini toggles above it. The right footswitch (tap tempo) is drawn black instead of chrome while it has no effect |
| 6 | Reverb | Yes, about one and a quarter standard widths | Dark grey body: rim `#727170`, skirt `#393837` | 5: three in a row at the top, two below at the outer edges | 1 | Nothing else |

Left out: the amp's own reverb and tremolo knobs (part of the amp face), the attenuator, gate, transpose, doubler and the 9-band EQ panel. None is a pedal.

Noticed along the way: this version of the plugin holds pictures of the combo in five colours (black, brown, cream, red, turquoise). Live Room offers four (`toneKingColour`: turquoise, red, brown, cream).

## 4. Darkglass Ultimate (bass)

Signal order: bass -> Compressor -> Auto-wah -> Octaver -> Fuzz -> preamp pedal (one of two) -> cab -> EQ -> Chorus -> Delay. The manual says the auto-wah sits after the compressor by design.

Shared look of the six effect pedals: matte, single-colour pastel enclosures with soft rounded edges and a darker base of the same hue, large black knobs with a flat grip across them and a white pointer line, one chrome footswitch on a hex nut at the bottom centre with a small lamp to its left (bright blue when lit, a dark bead when not: seen in the plugin's window). Each face carries thin dark line art in the plugin; that is the maker's artwork and is not to be imitated.

### Before the preamp (the pedalboard)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 1 | Compressor | Yes | Pale sage green `#A8BC98` (lit top `#D7E0D0`, base `#2D3823`) | 3, two at the top and one centred below | 1 | A row of twelve small dark lamps across the face above the footswitch (a gain-reduction meter: not a parameter, so nothing the Stage can light) |
| 2 | Auto-wah (envelope filter) | Yes, a box, not a treadle | Lilac `#B8A6BA` (base `#524254`) | 4, two by two | 1 | Nothing else |
| 3 | Octaver | Yes | Sand `#C2AB8E` (base `#5F4B32`) | 3, two at the top and one centred below | 1 | Nothing else |
| 4 | Fuzz | Yes | Dusty rose `#A6797A` (base `#2D1716`) | 4, two by two | 1 | Nothing else |
| 5 | Preamp pedal, one of two (the Stage's `b7k` / `vdu`) | Yes, double width (about 1.2 wide to 1 deep) | `b7k`: black face `#484648` on a brushed silver body `#777475`. `vdu`: brushed silver face `#B9B6B8` on the same body | 8, two rows of four | 2, bottom left and bottom right, a blue lamp above each | Four mini toggles, one above the other in the middle of each half, each with three positions. Both models have the same controls in the same places (seen in the plugin's window). This is the pedal the Stage stands on the cab today |

### After the cab (drawn as pedals too)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 6 | Chorus | Yes, standard size | Pale blue-grey `#AAB8C2` (base `#37434C`) | 3, two at the top and one centred below | 1 | A mini toggle between the top two knobs |
| 7 | Delay (tape style, tap tempo) | Yes, double width | Dusty rose `#AB8488` (base `#4B2F32`), close to the fuzz | 6: one each side of the read-out, four in a row below | 2, bottom left and bottom right, a lamp on the inner side of each | A wide blue-grey read-out (`#788793`) at the top centre; two mini toggles above it |

Left out: the 9-band EQ (drawn as a black rack unit with slots lit violet, the only rack in the three plugins), the gate and transpose.

## 5. For the pedalboard art

- Sizes are not given by the plugins; proportions are. Every standard pedal is about 1 : 1.65 (a common 66 x 122 mm box fits). The double-width ones (the three tap delays and the bass preamp) are about 1.2 : 1 (roughly 145 x 120 mm). Tone King's reverb is in between.
- Each plugin has its own family look, which is what makes the board change visibly with the plugin: Nolly is saturated brushed colour, Tone King is silver tops with coloured edges and pointer knobs, Darkglass is matte pastel. The six tables above give 4, 3 (plus a wah) and 4 (plus the preamp pedal) pedals before the amp.
- Whether the board shows only the pedals before the amp, or the after-amp pedals too, is the owner's call. Real boards carry delay and reverb, and all three plugins draw them as pedals, but they sit after the cab in the signal, which a board in front of the amp cannot be literal about.
- Lamp colours seen: Nolly violet (above the footswitch, in the middle of the face), Tone King blue-white (right of the footswitch), Darkglass blue (left of the footswitch). See sections 6 and 8 before lighting any of them: until the engine follows the switches, a pedal's lamp is drawn dark on every pedal alike.
- The colours are sampled from the plugins' own pictures (shaded renders), so treat each as "about".

## 6. Can Live Room tell which pedals are switched on?

Yes, from the plugin's parameters, not from its saved state. Confirmed with the loaded plugins (section 8): every switch below exists under this name, may be set by Live Room, reads `Off` at 0 and `On` at 1, and the plugin's own window lights the lamp at 1. Not built in the engine yet, and not to be drawn until it is.

What exists today:
- Every pedal has its own on/off parameter, and each page has a section switch above them. The phone already lists and turns them (`Remote::describePlugin` in `Source/Remote.cpp`, drawn by `stomp()` in `Assets/remote.html`), so the names below are the ones the plugins report to Live Room now. They were first read from `Assets/remote.html` and then checked against the loaded plugins by `Tests/plugin_pedals.py`: all are right.
- The engine already follows other parameters of these plugins for the Stage: `Engine::followPluginAmps` (`Source/Engine.cpp`) looks parameters up by name when the plugin instance changes and reads `getValue()` on the message thread ("Amp Type", "Cab Type (Unlinked)", "Amp/Cab Linked", "Preamp Model", "Cab Type"). Pedal switches can be followed the same way: no audio-thread work, no lock, no plugin call that is not safe (the value is JUCE's cached copy).

| Plugin | Section switch | Pedal switches |
|---|---|---|
| Archetype Nolly X | `Active Pre FX Section`; `Active Post FX Section` | `Compressor Active`, `Overdrive-1 Active`, `Delay-1 Active`, `Overdrive-2 Active`; `Delay-2 Active`, `Reverb Active` |
| Tone King Imperial MKII X | `Wah Section Active` (the wah's own on/off); `Pre FX Section Active`; `Post FX Section Active` | `Auto-Wah Active` (a mode of the wah, not its on/off); `Compressor Active`, `Overdrive 1 Active`, `Overdrive 2 Active`; `Chorus Active`, `Delay Active`, `Reverb Active` |
| Darkglass Ultimate | `Pre-FX Section Active`; `Preamp Section Active`; `Post FX Section Active` | `Compressor Active`, `Auto-Wah Active`, `Octaver Active`, `Fuzz Active`; `Preamp Model` (which preamp pedal, already followed), `Preamp Distortion` (its second footswitch); `Chorus Active`, `Delay Active` |

What a later change must get right:
- A pedal is heard only when its own switch and its section's switch are both on. A lit lamp must mean both.
- Direction, checked: every pedal switch and every section switch in all three plugins is `Off` at 0 and `On` at 1. (Nolly's binary still carries "bypass" names beside the "active" ones; the parameters it reports are the "active" ones.) The bass preamp pedal has two lamps: the left one is `Preamp Distortion`, the right one is `Preamp Section Active`, and with the section off the plugin dims the whole pedal.
- Changes arrive from four places and all must move the picture: the plugin's own window, the phone, a plugin preset, and a saved band or scene being put back.
- The saved state is the plugin's own opaque block. The factory preset files do show readable keys (`compressorActive`, `overdrive1Active`, `fuzzActive`, `sectionActive` and so on), but the format is undocumented and may change with a plugin update: do not parse it. Ask the loaded plugin. A player whose plugin is not loaded (failed to load, or crashed) therefore has no known pedal state, and the board must have a look for "not known" that is not "off".
- With a section switched off, the plugin's own window dims that page's sign and leaves the page for the amp's.
- In the factory default of all three plugins every pedal before the amp is off (Tone King's wah section too; its delay and reverb after the amp are on). A board that drew only switched-on pedals would be empty for a new player, so the board should show the plugin's pedals whether on or off, and the lamp, if ever drawn, carries the state.

How to test it when it is built (test copy in `build-drums`, own data folder, output muted, owner's OK if the band may be playing):
1. Give a guitar Archetype Nolly X. Open its window, go to its pedal page, click each of the four footswitches in turn, then the page's power switch: the Stage's lamp for that pedal follows within the poll, and all four go dark with the section off.
2. Do the same from the phone's Pedals tab, and by loading a factory preset that has pedals on, and by quitting and starting again with the band saved.
3. Repeat with Tone King Imperial MKII X (wah section, compressor, both overdrives) and Darkglass Ultimate (four pedals, then switch the preamp model and see the preamp pedal change as it does today).
4. Swap the plugin on the same instrument (Nolly to Tone King): the board changes with the amp and no lamp state carries over.
5. Remove the plugin, or start with it missing: the board goes with the amp, and nothing reads a parameter of a plugin that is gone (`followPluginAmps` already drops its pointers when the instance changes; the new ones must be dropped at the same place).

## 7. Sources, and what was and was not checked

Installed, read-only:
- `/Library/Application Support/Neural DSP/Archetype Nolly X/Archetype Nolly X v1.0.0.pdf`, pages 9-11 and 16-17: the pedal lists, every control, and pictures of all six pedals. The only manual installed on this Mac; none ships inside the plugin bundles (their `Resources` hold an icon and the copy-protection files only).
- Factory presets in `/Library/Audio/Presets/Neural DSP/<plugin>/Default.xml`: each plugin's sections and per-pedal settings, and the default on/off states.
- The interface pictures held inside the plugin binaries of Tone King Imperial MKII X and Darkglass Ultimate (`Contents/MacOS/...` in the `.vst3` bundles), looked at in a scratch folder for layout, counts and colour. None was copied into the repo.

Maker's pages:
- https://neuraldsp.com/manual/tone-king-imperial-mkii-x (sections, the three pre effects "in series", every control of the wah and the six pedals)
- https://neuraldsp.com/manual/darkglass-ultimate (the four pre effects in series and in this order, preamp controls, the two post pedals)

In the repo: `Source/Engine.cpp` (`pluginsFor`, `followPluginAmps`), `Source/Engine.h`, `Source/StageArt.cpp`, `Source/Art.h`, `art/amps.py`, `Assets/remote.html` (`drawNolly`, `drawToneKing`, `drawDarkglass`), `Source/Remote.cpp`.

The loaded plugins (second pass): `Tests/plugin_pedals.py`, and pictures of each plugin's own window taken by the test copy (`/shot`), looked at and not kept. See section 8 for what was and was not confirmed.

Not checked in the first pass, and how it came out in the second:
- No plugin window had been opened, so Tone King's and Darkglass's knobs, footswitch caps and lamps were guessed from background pictures. The windows have now been seen: the counts were right for every pedal; the knob colours, lamp places and footswitches in sections 3 and 4 are corrected from them.
- Nolly's pictures were from the 1.0.0 manual; the installed 1.0.2 draws the same six pedals with the same controls.
- The parameter names and each switch's direction are now tested (sections 6 and 8).

## 8. Every control and its parameter, with the plugins loaded

For the live Stage's pedal close-up (`docs/stage-photoreal-plan.md` 9.5), which asked five things of plugin-host. Checked on 2026-12-09 with Archetype Nolly X 1.0.2, Tone King Imperial MKII X 1.0.0 and Darkglass Ultimate 1.0.1 loaded as VST3 in a test copy (`build-drums`, its own data folder, no inputs, muted), by `Tests/plugin_pedals.py`.

### 8.1 The five answers

1. **Names, and which knob is which.** Every name in 9.5 is right: each parameter exists under exactly that name and is one Live Room may set (automatable). The tables in 8.3 give each control's place on its pedal's face, read from the plugins' own windows.
2. **Direction.** Every on/off switch on or beside the pedals, the section switches included, reads `Off` at 0 and `On` at 1: 10 in Nolly, 10 in Tone King, 13 in Darkglass. The plugin's window lights the pedal's lamp at 1. No switch runs backwards.
3. **Steps and words.** In the tables. Two-position toggles are 0 and 1, three-position ones 0, 0.5 and 1, the note choices 21 steps (`k / 20`). Knobs are continuous. The words are the plugin's own (`getText`).
4. **Tap tempo is not a parameter**, in any of the three, automatable or not (each plugin's whole list was read: 161, 100 and 98 parameters a person would use, plus 2,080 named "MIDI CC" each, and none hidden). But the tempo it sets is one: `Delay-2 Tempo` (Nolly) and `Delay Tempo` (the other two), 40 to 240 BPM, linear (`value = (BPM - 40) / 200`). Pressing the plugin's own tap footswitch five times 0.4 s apart moved that parameter from 120.0 to 147.5, 147.8 and 146.7 BPM in the three plugins while the delay's Sync read `Tap`. So Live Room can back a tap footswitch itself: time the presses, write the tempo. It has an effect only while Sync reads `Tap`. With Sync on `Daw` or `Free`, Nolly's footswitch left the tempo alone, and Tone King draws its footswitch black.
5. **The plugin's own window follows a parameter set from the host.** Seen for all three, with the window open while `param` (`setValueNotifyingHost`) was sent: lamps light and go dark, toggles move, knobs turn to the new angle, the delays' read-outs change their words and numbers, the wah's treadle tilts, the bass preamp pedal swaps model and dims when bypassed. The preset name gains a `*` (edited) at the first write.

### 8.2 What else the close-up needs to know

- **A knob's sweep.** In all three plugins a knob at 0 points to about 7 o'clock and at 1 to about 5 o'clock, clockwise through 12.
- **The TIME knobs do two jobs.** On every delay the one TIME knob sets the time in milliseconds while Sync reads `Ms` or `Free`, and the note length while Sync reads anything else; these are two parameters (`... Time` and `... SyncNote` / `Note` / `Sync Note`). The read-out shows whichever is in use. Seen on Tone King (the knob stands at the note's value while Sync reads `Tap`, at the time's while it reads `Free`); by the manuals for the others.
- **Tone King's TIME R** is drawn dark and does nothing while Mode reads `Single`.
- **The tempo has no knob.** It lives in the read-out (typed, dragged, or tapped).
- **The bass preamp's four toggles** are down at 0, in the middle at 0.5 and up at 1 (seen). The frequency toggles' words match the legend printed beside them, top to bottom. The words the plugin gives for ATTACK (`Cut`, `Boost`, `Neutral`) and GRUNT (`Neutral`, `Cut`, `Boost`) do not follow one order, and which is which was not checked by ear: show the plugin's own word for the position, never one of ours.
- **The bass preamp's second set of tone controls.** `Preamp Unlinked Bass`, `Preamp Unlinked Low-Mids`, `Preamp Unlinked High-Mids`, `Preamp Unlinked Treble`, `Preamp Unlinked Low-Mid Frequency` and `Preamp Unlinked High-Mid Frequency` exist under those names with the same ranges and steps as the first set (confirmed). That the pedal's knobs turn this set while `Preamp EQ Link` and `Preamp Distortion` are both off is how the phone page already treats it (`drawDarkglass` in `Assets/remote.html`); it was not re-checked here.
- **The gain-reduction dots** on Tone King's and Darkglass's compressors are meters, not parameters. Nothing can light them truthfully; leave them dark or leave them out.
- **A section switched off:** the plugin's window dims that page's sign and goes to the amp's page. The pedals' own switches keep their values.
- **Finding the parameters.** Each plugin lists over 2,100 parameters, so look the names up once when the plugin instance changes (as `followPluginAmps` does), not at every read.

### 8.3 The controls

Every row is **confirmed** with the loaded plugin unless its note says otherwise: the name, that it may be set, its words, and that a value set from the host reads back in those words (`Tests/plugin_pedals.py` checks all of it). The place on the face and the way a toggle leans were read from pictures of the plugin's window. Ranges are what the knob reads at 0 and at 1; the middle reading is given because several are not straight lines.

#### Archetype Nolly X

Section switches (2 steps, `Off` 0, `On` 1): `Active Pre FX Section`, `Active Post FX Section`.

| Pedal | Control (the plugin's label) | Where on the face | Parameter | Range or steps, low to high | Notes |
|---|---|---|---|---|---|
| Compressor | COMP | top left | `Compressor Compression` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LEVEL | top right | `Compressor Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | ATTACK | centre, below the knobs | `Compressor Attack` | 2 steps: `Smooth` 0 (left), `Snappy` 1 (right) |  |
|  | footswitch | bottom centre | `Compressor Active` | 2 steps: `Off` 0, `On` 1 | lamp above it, centre |
| Overdrive 1 | DRIVE | top left | `Overdrive-1 Drive` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LEVEL | top right | `Overdrive-1 Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TONE | bottom centre | `Overdrive-1 Tone` | `0 %` to `100 %` (middle `50 %`) |  |
|  | bright (a shelf sign) | between the top knobs | `Overdrive-1 Bright` | 2 steps: `Off` 0 (down), `On` 1 (up) |  |
|  | footswitch | bottom centre | `Overdrive-1 Active` | 2 steps: `Off` 0, `On` 1 |  |
| Delay 1 | MIX | top left | `Delay-1 Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | FBK | top right | `Delay-1 Feedback` | `0 %` to `90 %` (middle `45 %`) |  |
|  | TIME | bottom left | `Delay-1 Time` | `50 ms` to `1000 ms` (middle `525 ms`) | the time while Sync reads Ms |
|  | TIME, in Note | the same knob | `Delay-1 SyncNote` | 21 steps: `1/64T` to `1/1D` | the note while Sync reads Note; shown in the read-out |
|  | TONE | bottom right | `Delay-1 Tone` | `0 %` to `100 %` (middle `50 %`) |  |
|  | NOTE / MS | centre of the four knobs | `Delay-1 Sync` | 2 steps: `Ms` 0 (down), `Note` 1 (up) |  |
|  | footswitch | bottom centre | `Delay-1 Active` | 2 steps: `Off` 0, `On` 1 |  |
| Overdrive 2 | GAIN | top left | `Overdrive-2 Gain` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LEVEL | top right | `Overdrive-2 Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | BASS | bottom left | `Overdrive-2 Bass` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TREBLE | bottom right | `Overdrive-2 Treble` | `0 %` to `100 %` (middle `50 %`) |  |
|  | footswitch | bottom centre | `Overdrive-2 Active` | 2 steps: `Off` 0, `On` 1 |  |
| Delay 2 (after the amp) | MIX | top left, beside the read-out | `Delay-2 Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | FEEDBACK | top right, beside the read-out | `Delay-2 Feedback` | `0 %` to `100 %` (middle `50 %`) |  |
|  | low cut (a sign) | lower row, 1st | `Delay-2 Low Cut` | `60 Hz` to `500 Hz` (middle `280 Hz`) |  |
|  | TIME | lower row, 2nd | `Delay-2 Time` | `21.00 ms` to `3000.00 ms` (middle `1510.50 ms`) | the time while Sync reads Free |
|  | TIME, synced | the same knob | `Delay-2 Note` | 21 steps: `1/64T` to `1/1D` | the note while Sync reads Daw or Tap |
|  | MOD | lower row, 3rd | `Delay-2 Mod` | `0 %` to `100 %` (middle `50 %`) |  |
|  | high cut (a sign) | lower row, 4th | `Delay-2 High Cut` | `500 Hz` to `5.00 kHz` (middle `2.75 kHz`) |  |
|  | SYNC | above the read-out, left | `Delay-2 Sync` | 3 steps: `Free` 0 (left), `Daw` 0.5 (middle), `Tap` 1 (right) |  |
|  | PING-PONG | above the read-out, right | `Delay-2 Ping Pong` | 2 steps: `Off` 0 (left), `On` 1 (right) |  |
|  | read-out, tempo | read-out, right half | `Delay-2 Tempo` | `40.0 BPM` to `240.0 BPM` (middle `140.0 BPM`) | no knob on the pedal: typed or dragged in the read-out, or tapped |
|  | ENGAGE | bottom left | `Delay-2 Active` | 2 steps: `Off` 0, `On` 1 | lamp to its right |
|  | TAP TEMPO | bottom right | none | none | no parameter: see Tap tempo |
| Reverb (after the amp) | MIX | top left | `Reverb Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | DECAY | top right | `Reverb Decay` | `1.00s` to `8.50s` (middle `4.75s`) |  |
|  | low cut (a sign) | bottom left | `Reverb Low Cut` | `0 %` to `100 %` (middle `50 %`) |  |
|  | high cut (a sign) | bottom right | `Reverb High Cut` | `0 %` to `100 %` (middle `50 %`) |  |
|  | footswitch | bottom centre | `Reverb Active` | 2 steps: `Off` 0, `On` 1 |  |

#### Tone King Imperial MKII X

Section switches (2 steps, `Off` 0, `On` 1): `Wah Section Active`, `Pre FX Section Active`, `Post FX Section Active`.

| Pedal | Control (the plugin's label) | Where on the face | Parameter | Range or steps, low to high | Notes |
|---|---|---|---|---|---|
| Wah | the treadle | the whole pedal | `Wah Position` | `0 %` to `100 %` (middle `50 %`) | 0 % heel down, 100 % toe down |
|  | WAH | beside the pedal, not on it | `Wah Section Active` | 2 steps: `Off` 0, `On` 1 | the wah's on and off |
|  | AUTO-WAH | beside the pedal | `Auto-Wah Active` | 2 steps: `Off` 0, `On` 1 |  |
|  | ATTACK | beside the pedal | `Auto-Wah Attack` | `10.0 ms` to `1000.0 ms` (middle `505.0 ms`) |  |
|  | RELEASE | beside the pedal | `Auto-Wah Release` | `10.0 ms` to `1000.0 ms` (middle `505.0 ms`) |  |
|  | SENSITIVITY | beside the pedal | `Auto-Wah Sensitivity` | `0 %` to `100 %` (middle `50 %`) |  |
| Compressor | COMP | top left | `Compressor Compression` | `0 %` to `100 %` (middle `50 %`) |  |
|  | VOLUME | top right | `Compressor Volume` | `0 %` to `100 %` (middle `50 %`) |  |
|  | BLEND | bottom centre | `Compressor Blend` | `0 %` to `100 %` (middle `50 %`) |  |
|  | FAST / SLOW | between the top knobs | `Compressor Speed` | 2 steps: `Slow` 0 (down), `Fast` 1 (up) |  |
|  | footswitch | bottom centre | `Compressor Active` | 2 steps: `Off` 0, `On` 1 | lamp to its right |
| Overdrive 1 | DRIVE | top left | `Overdrive 1 Drive` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LEVEL | top right | `Overdrive 1 Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TREBLE | bottom left | `Overdrive 1 Treble` | `0 %` to `100 %` (middle `50 %`) |  |
|  | BASS | bottom right | `Overdrive 1 Bass` | `0 %` to `100 %` (middle `50 %`) |  |
|  | footswitch | bottom centre | `Overdrive 1 Active` | 2 steps: `Off` 0, `On` 1 | lamp to its right |
| Overdrive 2 | DRIVE | top left | `Overdrive 2 Drive` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LEVEL | top right | `Overdrive 2 Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TREBLE | bottom left | `Overdrive 2 Treble` | `0 %` to `100 %` (middle `50 %`) |  |
|  | BASS | bottom right | `Overdrive 2 Bass` | `0 %` to `100 %` (middle `50 %`) |  |
|  | footswitch | bottom centre | `Overdrive 2 Active` | 2 steps: `Off` 0, `On` 1 | lamp to its right |
| Chorus (after the amp) | MIX | top left | `Chorus Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | RATE | top right | `Chorus Rate` | `0 %` to `100 %` (middle `50 %`) |  |
|  | DEPTH | bottom centre | `Chorus Depth` | `0 %` to `100 %` (middle `50 %`) |  |
|  | footswitch | bottom centre | `Chorus Active` | 2 steps: `Off` 0, `On` 1 | lamp to its right |
| Delay (after the amp) | MIX | top left, beside the read-out | `Delay Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | FEEDBACK | top right, beside the read-out | `Delay Feedback` | `0 %` to `100 %` (middle `50 %`) |  |
|  | low cut (a sign) | lower row, 1st | `Delay HPF` | `20 Hz` to `800 Hz` (middle `266 Hz`) |  |
|  | TIME L | lower row, 2nd | `Delay Time L` | `100.0 ms` to `1100.0 ms` (middle `600.0 ms`) | the time while Sync reads Free |
|  | TIME L, synced | the same knob | `Delay Sync Note L` | 21 steps: `1/64T` to `1/1D` | the note while Sync reads DAW or Tap |
|  | TIME R | lower row, 3rd | `Delay Time R` | `100.0 ms` to `1100.0 ms` (middle `600.0 ms`) | dark and dead while Mode reads Single |
|  | TIME R, synced | the same knob | `Delay Sync Note R` | 21 steps: `1/64T` to `1/1D` |  |
|  | high cut (a sign) | lower row, 4th | `Delay LPF` | `1.00 kHz` to `16.0 kHz` (middle `4.32 kHz`) |  |
|  | SYNC | above the read-out, left | `Delay Sync` | 3 steps: `Free` 0 (left), `DAW` 0.5 (middle), `Tap` 1 (right) |  |
|  | MODE | above the read-out, right | `Delay Stereo Mode` | 2 steps: `Single` 0 (left), `Dual` 1 (right) |  |
|  | read-out, tempo | read-out, right half | `Delay Tempo` | `40.0 BPM` to `240.0 BPM` (middle `140.0 BPM`) | no knob on the pedal |
|  | ENGAGE | bottom left | `Delay Active` | 2 steps: `Off` 0, `On` 1 | lamp to its right |
|  | TAP TEMPO | bottom right | none | none | no parameter; drawn black and dead unless Sync reads Tap |
| Reverb (after the amp) | MIX | top left | `Reverb Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | PRE DELAY | top centre | `Reverb Pre-Delay` | `1.0 ms` to `200.0 ms` (middle `63.7 ms`) |  |
|  | DECAY | top right | `Reverb Decay` | `0 %` to `100 %` (middle `50 %`) |  |
|  | low cut (a sign) | lower left | `Reverb Low Cut` | `20 Hz` to `800 Hz` (middle `215 Hz`) |  |
|  | high cut (a sign) | lower right | `Reverb High Cut` | `800 Hz` to `12.0 kHz` (middle `3.60 kHz`) |  |
|  | footswitch | bottom centre | `Reverb Active` | 2 steps: `Off` 0, `On` 1 | lamp to its right |

#### Darkglass Ultimate

Section switches (2 steps, `Off` 0, `On` 1): `Pre-FX Section Active`, `Preamp Section Active`, `Post FX Section Active`.

| Pedal | Control (the plugin's label) | Where on the face | Parameter | Range or steps, low to high | Notes |
|---|---|---|---|---|---|
| Compressor | COMP | top left | `Compressor Compression` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LEVEL | top right | `Compressor Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | BLEND | bottom centre | `Compressor Blend` | `0 %` to `100 %` (middle `50 %`) |  |
|  | footswitch | bottom centre | `Compressor Active` | 2 steps: `Off` 0, `On` 1 | lamp to its left |
| Auto-wah | SENSITIVITY | top left | `Auto-Wah Sensitivity` | `+18.0 dB` to `+54.0 dB` (middle `+36.0 dB`) |  |
|  | RANGE | top right | `Auto-Wah Range` | `600 Hz` to `1.70 kHz` (middle `1.15 kHz`) |  |
|  | ATTACK | bottom left | `Auto-Wah Attack` | `100.00 ms` to `1000.00 ms` (middle `550.00 ms`) |  |
|  | DECAY | bottom right | `Auto-Wah Decay` | `100.00 ms` to `1000.00 ms` (middle `550.00 ms`) |  |
|  | footswitch | bottom centre | `Auto-Wah Active` | 2 steps: `Off` 0, `On` 1 | lamp to its left |
| Octaver | OCTAVE 1 | top left | `Octaver Octave 1` | `0 %` to `100 %` (middle `50 %`) |  |
|  | OCTAVE 2 | top right | `Octaver Octave 2` | `0 %` to `100 %` (middle `50 %`) |  |
|  | DRY LEVEL | bottom centre | `Octaver Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | footswitch | bottom centre | `Octaver Active` | 2 steps: `Off` 0, `On` 1 | lamp to its left |
| Fuzz | GAIN | top left | `Fuzz Gain` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LEVEL | top right | `Fuzz Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TONE | bottom left | `Fuzz Tone` | `0 %` to `100 %` (middle `50 %`) |  |
|  | MIX | bottom right | `Fuzz Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | footswitch | bottom centre | `Fuzz Active` | 2 steps: `Off` 0, `On` 1 | lamp to its left |
| The preamp pedal (both models alike) | which pedal | not on the pedal | `Preamp Model` | 2 steps: `B7K` / `VDU` | already followed |
|  | MASTER | top row, 1st | `Preamp Master` | `0 %` to `100 %` (middle `50 %`) |  |
|  | BLEND | top row, 2nd | `Preamp Blend` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LEVEL | top row, 3rd | `Preamp Level` | `0 %` to `100 %` (middle `50 %`) |  |
|  | DRIVE | top row, 4th | `Preamp Drive` | `0 %` to `100 %` (middle `50 %`) |  |
|  | BASS | bottom row, 1st | `Preamp Bass` | `0 %` to `100 %` (middle `50 %`) |  |
|  | LO MIDS | bottom row, 2nd | `Preamp Low-Mids` | `0 %` to `100 %` (middle `50 %`) |  |
|  | HI MIDS | bottom row, 3rd | `Preamp High-Mids` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TREBLE | bottom row, 4th | `Preamp Treble` | `0 %` to `100 %` (middle `50 %`) |  |
|  | ATTACK | left half, upper toggle | `Preamp Attack` | 3 steps: `Cut` 0 (down), `Boost` 0.5 (middle), `Neutral` 1 (up) |  |
|  | LO MIDS (frequency) | left half, lower toggle | `Preamp Low-Mid Frequency` | 3 steps: `250 Hz` 0 (down), `1 kHz` 0.5 (middle), `500 Hz` 1 (up) |  |
|  | GRUNT | right half, upper toggle | `Preamp Grunt` | 3 steps: `Neutral` 0 (down), `Cut` 0.5 (middle), `Boost` 1 (up) |  |
|  | HI MIDS (frequency) | right half, lower toggle | `Preamp High-Mid Frequency` | 3 steps: `750 Hz` 0 (down), `3 kHz` 0.5 (middle), `1.5 kHz` 1 (up) |  |
|  | DISTORTION | bottom left | `Preamp Distortion` | 2 steps: `Off` 0, `On` 1 | lamp above it |
|  | BYPASS | bottom right | `Preamp Section Active` | 2 steps: `Off` 0, `On` 1 | lamp above it; off dims the whole pedal |
|  | DISTORTION EQ LINK | beside the pedal, not on it | `Preamp EQ Link` | 2 steps: `Off` 0, `On` 1 |  |
| Chorus (after the cab) | RATE | top left | `Chorus Rate` | `0.32 Hz` to `3.85 Hz` (middle `1.44 Hz`) |  |
|  | DEPTH | top right | `Chorus Depth` | `0 %` to `100 %` (middle `50 %`) |  |
|  | MIX | bottom centre | `Chorus Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | STEREO | between the top knobs | `Chorus Stereo` | 2 steps: `Off` 0 (down), `On` 1 (up) |  |
|  | footswitch | bottom centre | `Chorus Active` | 2 steps: `Off` 0, `On` 1 | lamp to its left |
| Delay (after the cab) | MIX | top left, beside the read-out | `Delay Mix` | `0 %` to `100 %` (middle `50 %`) |  |
|  | FEEDBACK | top right, beside the read-out | `Delay Feedback` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TONE | lower row, 1st | `Delay Tone` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TIME | lower row, 2nd | `Delay Time` | `7.0 ms` to `6000.0 ms` (middle `1894.7 ms`) | the time while Sync reads Free |
|  | TIME, synced | the same knob | `Delay Sync Note` | 21 steps: `1/64T` to `1/1D` | the note while Sync reads App or Tap |
|  | TAPE SAT | lower row, 3rd | `Delay Tape Saturation` | `0 %` to `100 %` (middle `50 %`) |  |
|  | TAPE MOD | lower row, 4th | `Delay Modulation` | `0 %` to `100 %` (middle `50 %`) |  |
|  | SYNC | above the read-out, left | `Delay Sync` | 3 steps: `Free` 0 (left), `App` 0.5 (middle), `Tap` 1 (right) |  |
|  | PING PONG | above the read-out, right | `Delay Ping Pong` | 2 steps: `Off` 0 (left), `On` 1 (right) |  |
|  | read-out, tempo | read-out, right half | `Delay Tempo` | `40.0 BPM` to `240.0 BPM` (middle `140.0 BPM`) | no knob on the pedal |
|  | BYPASS | bottom left | `Delay Active` | 2 steps: `Off` 0, `On` 1 | lamp to its right |
|  | TAP-TEMPO | bottom right | none | none | no parameter; lamp to its left |

### 8.4 Confirmed, and not

Confirmed by the test (it fails if a plugin update changes any of it): 142 parameter names; that each may be set; every toggle's steps and words; every knob's reading at 0, 0.5 and 1; that each takes a value from the host and reads it back; that all 33 on/off switches are `Off` at 0 and `On` at 1; that no parameter is a tap-tempo button.

Confirmed by looking at pictures of the plugins' windows (once, on 2026-12-09; the pictures were not kept): each control's place on its face; which way each toggle leans; lamps lit at 1 for Nolly's compressor, overdrive 1 and delay 2, Tone King's wah switch, compressor, overdrive 1, chorus and delay (and its reverb dark at 0), Darkglass's compressor, fuzz, chorus, delay and both preamp lamps; the knobs' sweep; the window following the host.

Not confirmed:
- The lamp of a pedal whose switch was not turned on while its window was watched (Nolly's delay 1, overdrive 2 and reverb, Tone King's overdrive 2, Darkglass's auto-wah and octaver): by the plugin's word `On` only.
- The left position of Nolly's and Darkglass's delay Sync toggles (`Free`): seen in the middle and at the right only; Tone King's was seen at the left.
- That tap tempo does nothing outside `Tap`: seen on Nolly only, once; Tone King by its black footswitch; Darkglass not at all.
- Nothing was listened to. That `On` is the position in which the effect is heard rests on the plugin's words, its lamps, and the factory default (`compressorActive false` in `Default.xml` loads as 0, `gateActive true` as 1).
- Which of ATTACK's and GRUNT's positions cuts and which boosts (8.2).
- The Audio Unit builds: Live Room hosts these plugins as VST3 only.

### 8.5 Running the check

`python3 Tests/plugin_pedals.py` (about a minute): makes a band of two guitars and a bass with no inputs in its own data folder, loads the three plugins, checks every row above and stops its copy. `--dump <folder>` writes each plugin's parameters as JSON; `--every` lists the parameters Live Room may not set (none today). `--look <folder>` opens each plugin's window on the Mac's screen, sets parameters from the host and saves pictures to look at, then presses the tap footswitches.

One thing to know about `--look`: the pages of a plugin's window are turned by a press sent to the window (`click`), and that press does not always land. On the first runs of the evening every press landed, and the pictures and the tap-tempo readings in this section come from those runs. On the later runs no press landed in any of the three plugins: the windows stayed on the amp's page and the tap footswitch did nothing. Why was not established; the likeliest cause is another app's window lying over the plugin's (the test copy is never the front app), but that was not tested. The run now compares the window's picture before and after a press, says "PAGE NOT TURNED" and saves no picture of the wrong page; that check has only been run in the failing state, so its passing side is untried. Setting parameters from the host needs no press and worked on every run.

## 9. The Stage's pedal calls, as built

**Removed on 2026-12-15** (see the note at the top). What follows is the record.

Built on 2026-12-10 for `docs/stage-photoreal-plan.md` 9.5 and `Design/03-stage.md` R6 to R9. The code is `Source/PluginPedals.cpp` (types in `Source/PluginPedals.h`, declarations in `Source/Engine.h` under "The pedals inside a player's plugin"). Checked by `Tests/stage_pedals.py` with the three plugins of section 8 loaded as VST3.

### 9.1 The calls

All on `Engine`, message thread only. A control is named by its plugin parameter's name, as `controls.json` has it.

| Call | What it does |
|---|---|
| `ControlValue controlValue (int memberId, const String& parameterName) const` | Reads a control. `known` is false when there is no plugin behind it (none, loading, could not be loaded) or no such parameter: then nothing else in it means anything. Otherwise `value` (0..1), `text` (the plugin's words), `parameter` (the one actually read), `second` (doing its second job, 9.3), `idle` (does nothing as the plugin is set now), `steps` (0 for a smooth knob, else 2, 3 or 21), `defaultValue`, `defaultText` |
| `bool beginControl (int memberId, const String& parameterName, const String& undoName = {})` | Takes hold. False, doing nothing, for an unknown or idle control or one already held. `undoName` is the Stage's own label for Undo ("Drive") |
| `bool setControl (int memberId, const String& parameterName, float value01)` | Sets it, clamped, rounded to the nearest step. False when it is not held |
| `bool endControl (int memberId, const String& parameterName)` | Lets go. If the value moved: the band is saved once (`touch()`), and the gesture can be undone as one |
| `bool cancelControl (int memberId, const String& parameterName)` | Lets go and puts back what the gesture began with; nothing to undo (Escape in the middle of a drag) |
| `bool resetControl (int memberId, const String& parameterName, const String& undoName = {})` | One gesture to the plugin's default (double-click) |
| `bool controlHeld (int memberId, const String& parameterName) const` | Between `beginControl` and its end |
| `bool canUndoControl() const`, `String undoControlName() const`, `bool undoControl()` | The last gesture, if it was the last thing done on the Stage and its control still reads what the gesture left |
| `bool canUndoOnStage() const`, `String undoOnStageName() const`, `bool undoOnStage()` | The last thing done on the Stage, a gesture or a move to another place, whichever was later. The Stage's Undo command uses these |
| `PedalLamp pedalLamp (int memberId, const String& switchParameter) const`, `std::vector<PedalLamp> pedalLamps (int memberId) const` | A pedal's lamp: `known`, `on` (its own switch), `rowOn` (the switch over its row), `lit()` (both), `notHeard()` (on, but its whole row is off), `row` (before the amp, after it, or its own pedal's), `rowParameter`. `pedalLamps` is the plugin's pedals in signal order, empty for a plugin without pedals |
| `void followPluginPedals()` | Called from the app's timer beside `followPluginAmps`, five times a second: sends the engine's change message when any lamp has changed, by any hand |

A control with two jobs is always asked for and turned by its first name (`Delay Time L`, `Preamp Bass`); the engine reads and sets whichever parameter is in use and says which in `ControlValue::parameter`.

### 9.2 How it behaves

- **Threads.** Nothing here runs on the audio thread and nothing was added to it. A value is written with `setValueNotifyingHost` on the message thread, as the phone's `param` does; JUCE's VST3 wrapper hands it to the audio side through its own lock-free cache. No parameter listeners. The parameters are found by name once for each plugin instance (all that the plugin lets a host set, not only the pedals') and dropped in `Engine::clearPlugin` before the plugin's node is removed.
- **A plugin that goes in the middle of a drag** (changed for another, taken away, or its player removed): `clearPlugin` ends the gesture on the parameter while it is still alive and forgets that plugin's parameters and its gestures to undo. The rest of the drag does nothing: `setControl` and `endControl` return false. While the new plugin loads, and for a plugin that could not be loaded, every control reads not known and every lamp is there but not known.
- **A scene or saved band of the same plugin does not unload it** (a correction to R9 and plan 9.5, which expected a "loading" state there): Live Room keeps the plugin running and hands it the scene's settings. A knob in hand stays in hand, reads the scene's value until the hand moves, and the drag carries on and ends as ever. A gesture from before the scene is no longer offered for undo if the scene moved its knob.
- **Undo.** One list for the Stage, moves and gestures in the order they were done, 50 deep. Only the last is offered. A gesture is offered only while its control still reads what the gesture left it at (a phone, the plugin's own window or a scene may have moved it since); putting the value back by any hand makes it offered again. Undoing one that can no longer be undone forgets it and returns false, and the one before it is then offered. Nothing is offered while any control is held. The undo itself is a gesture (the band is saved once).
- **Text.** `getText` is not a cached copy in JUCE (a correction to plan 9.5): it asks the plugin's controller, on the message thread. Here a control's text is asked for again only when its value has changed or after half a second, so reading a pedal's controls 30 times a second costs one atomic read each.
- **Values hold.** A value set from the host read back unchanged in every case tried, so "still reads what the gesture left" is tested exactly (to 0.0001, or to under half a step).
- **What the plugins give as their settings lags a write by a moment.** A scene kept in the same instant as a parameter write held the old value; one kept 20 ms later held the new one, in all three plugins. Nothing by hand is that fast. A test must wait before keeping or recalling a scene.

### 9.3 Second jobs, idle controls, lamps

- **Time knobs.** `Delay-1 Time` sets `Delay-1 SyncNote` while `Delay-1 Sync` reads `Note`; `Delay-2 Time` sets `Delay-2 Note`, Tone King's `Delay Time L` and `R` set `Delay Sync Note L` and `R`, Darkglass's `Delay Time` sets `Delay Sync Note`, each while its Sync reads anything but `Free`.
- **Tone King's `Delay Time R`** is idle while `Delay Stereo Mode` reads `Single`: it reads, and cannot be taken hold of.
- **The bass preamp's tone controls** (`Preamp Bass`, `Low-Mids`, `High-Mids`, `Treble` and the two frequency toggles) set the `Preamp Unlinked ...` set while `Preamp EQ Link` and `Preamp Distortion` are both off, and the first set otherwise. **Confirmed**, two ways: by sound (a 60 Hz tone through the preamp alone: in that one state `Preamp Unlinked Bass` moved it by 28.1 dB and `Preamp Bass` by 0.0; in the other three states the reverse), and in the plugin's own window, whose knobs stood at the second set's values in that state only. So the phone's page (`drawDarkglass`) was right.
- **Lamps.** Nolly: compressor, overdrive 1, delay 1, overdrive 2 under `Active Pre FX Section`; delay 2, reverb under `Active Post FX Section`. Tone King: `Wah Section Active` (no row over it), compressor and the two overdrives under `Pre FX Section Active`, chorus, delay, reverb under `Post FX Section Active`. Darkglass: compressor, auto-wah, octaver, fuzz under `Pre-FX Section Active`; `Preamp Section Active` (the preamp's Bypass lamp, no row); `Preamp Distortion` under `Preamp Section Active`; chorus, delay under `Post FX Section Active`. One difference from the plugin's own window: with the preamp bypassed and Distortion on, the plugin keeps the Distortion lamp lit and dims the whole pedal; here it reads "on, not heard".

### 9.4 Defaults and typed values

- **`getDefaultValue` is useful** and is in `ControlValue`. Knobs 50 %, pedal switches `Off`, section switches `On`, delay times 80 ms (Nolly's delay 1) and 500 ms, notes 1/8 and 1/4, tempo 120 BPM. They are the parameters' own defaults, not what the plugin's "Default" preset loads: Tone King's `Reverb Mix` defaults to 50 % and loads at 16 %, Nolly's `Delay-2 Ping Pong` defaults to `On` and loads `Off`, Darkglass's `Preamp Attack` defaults to `Neutral` and loads `Boost`. So a double-click gives "the middle", not "as it came".
- **Text can be turned into a value** (`getValueForText`; not in the surface, nothing uses it yet). It takes the plugin's own text and a bare number in the unit shown: `75 %` and `75` give 75 %, `250 ms` and `250` give 250.0 ms, `2940` and `2940 Hz` give 2.94 kHz, `36` gives +36.0 dB, `140` gives 140.0 BPM, `1/8D` and `Fast` give themselves. It does not refuse what it cannot read: `0.75` gave 1 %, `loud` 0 %, `0.25 s` the lowest time, `1/8 D` the shortest note, `fast` and `1` gave `Slow`, and Nolly's `Reverb Decay` took `4.75s` and `4.75 s` but read `4.75` as its lowest. A typed value must be read back and shown, and anything that is not a number or one of the control's own words refused by Live Room before the plugin is asked.

### 9.5 What was measured about the plugins (2026-12-10)

`python3 Tests/stage_pedals.py --answers`: a tone in place of the player's input, the Main mix captured, the copy's output muted. Nothing was listened to by ear. One run each unless said.

1. **Switching a row on or off changes nothing else**: no other parameter of the plugin moved (161, 100 and 98 parameters compared), in all three, for every section switch. In the test.
2. **The wah's treadle while auto-wah is on** (Tone King): `Wah Position` keeps the value it was given; the plugin does not move it as the wah sweeps, and its window shows the knob at that value, not dimmed. The sound no longer follows it: an 880 Hz tone came out within 0.2 dB with the treadle at 0, 50 and 100 % (2.2 dB apart with auto-wah off). One frequency, a steady tone. The manual does not say.
3. **Attack and Grunt** (Darkglass preamp, Distortion on): the plugin's words are true to the sound. Attack on `Boost` raised a 3 kHz tone by 5 dB and a 6 kHz tone by 11 dB against `Neutral`; `Cut` lowered them by 3 and 6 dB. Grunt on `Boost` raised an 80 Hz tone by 7 dB against `Neutral`, `Cut` lowered it by 7 dB. The words stand at different positions on the two switches (8.3): keep showing the plugin's word.
4. **Which of the preamp's knobs are heard.** With Distortion off: Master and the tone controls only; Blend, Level, Drive, Attack and Grunt moved nothing (0.0 dB), as the manual's hint says. With Distortion on: all of them. Level and Drive do nothing with Blend at 0 % and Level moved the output by 14 dB over the middle half of its travel with Blend at 100 %: Level is the distorted sound's loudness before the blend. Master moved the output by the same 17 dB in every state: it is the whole preamp's loudness.
5. **Tone.** Nolly's `Overdrive-1 Tone`: brighter to the right (a 3 kHz tone 16 dB louder at 100 % than at 0 %, a 150 Hz tone unchanged). Darkglass's `Fuzz Tone` and `Delay Tone`: brighter and thinner to the right (3 kHz up 8 and 14 dB, 150 Hz down 11 and 9 dB). Nolly's `Delay-1 Tone`: not confirmed; the measurement was too quiet to read (a 150 Hz tone fell 17 dB from left to right, a 3 kHz tone did not move). Tone King has no Tone knob.
6. **Nolly's compressor Attack.** `Snappy` let the start of a loud note through 16 to 22 dB above where it settled (4 ms in), back to settled within 40 ms; `Smooth` was within 4 dB of settled after 4 ms. Two runs. Letting go was the same in both.
7. **Tone King's compressor Speed.** `Fast` clamps sooner (settled within 12 ms; `Slow` took about 40 ms) and lets go more slowly: after a loud note the quiet one was back within half a second on `Slow` and still 7 to 10 dB down after 0.9 s on `Fast`. At Compression 100 % and 50 %. The manual says only that the switch changes "attack and release speed behavior".
8. **The band's tempo and the echoes** (the tempo set through `Engine::setBpm`, which the toolbar's Tap and tempo box call; the Tap button itself was not pressed). A quarter-note echo at 120, 80 and 150:
   - Nolly's delay 2 on `Daw` and Darkglass's delay on `App` follow at once, band stopped or playing: 500, 750 and 400 ms.
   - **Tone King's delay on `DAW` did not follow**: 500 ms at every tempo, stopped or playing, after Play was pressed again, after Sync and the pedal were switched off and on, and when the plugin was loaded with the band's tempo already at 90 or at 100 with the band playing. It does follow the note (1/8 gave 250 ms) and, on `Tap`, its own `Delay Tempo` (which stays at 120.0 BPM on `DAW`, whatever the band's tempo).
   - **Nolly's delay 1 on `Note` took the band's tempo only when Play was pressed** (750 ms after Play at 80, 600 ms after Play at 100, 400 ms after Play at 150, in two runs of three Plays each) and kept it through tempo changes, playing or stopped. Before the first Play it kept the tempo of the last Play, or 120.

9. **Why (2026-12-10): it is the plugins, not what Live Room hands them.**
   - *What Live Room hands over.* Every hosted plugin has the band's `Transport` as its play head from before it is prepared (`Engine.cpp`, `instance->setPlayHead` just before `graph.addNode`; the graph sets it again on every node in every block). `Transport::getPosition` always answers, stopped or not, with the tempo, the time signature, the position in samples, seconds and beats, the last bar's start, and playing, recording and looping. JUCE's VST3 wrapper passes all of it on in every block (`toProcessContext`: tempo valid, time signature valid, beat position valid, bar position valid, playing). Not passed: the system's clock time and the continuous sample count, which a tempo needs neither of. Nolly's two delays are in one plugin, get the same block's information, and behave differently: that cannot be the host.
   - *The same three delays in REAPER 7.66* (a settings folder of its own, offline renders, nothing played aloud; a small script effect before the plugin made the burst and wrote down the tempo REAPER reported, one after it measured). **Tone King on `DAW`: 500 ms throughout**, with REAPER's tempo 80 from before the plugin was loaded, changed to 150 while stopped and rendered again, and changing from 120 to 80 in the middle of a render. So it ignores REAPER's tempo as it ignores ours. Nolly's delay 2 on `Daw`: right every time (750, 400, 500 then 750). Nolly's delay 1 on `Note`: 500 ms on the first render although the tempo had been 80 since before it was loaded; then right (400 at 150; 500 then 745 to 749 across the change from 120 to 80).
   - *What that leaves open.* In REAPER's renders Nolly's delay 1 followed a tempo change in the middle of playing; in Live Room it does not (two readings at each of three tempos, the band playing). A render is not real time, and REAPER could not be measured in real time here (its audio did not start under the scratch settings), so whether delay 1 behaves in a real-time REAPER as it does in Live Room is not known. Either way it does not follow as delay 2 does in either host.
   - *Not seen:* the tempo in Tone King's own delay read-out on `DAW` (the press that turns the window's page did not land; 8.5).

10. **What Live Room should do about Tone King** (a recommendation; the design is the ux-designer's and architect's).
   - Now, no engine change: do not call Tone King's `DAW` position "Band tempo". It is the plugin's fixed 120. Show the plugin's own word and say in the help line that in this version of the plugin the echo does not follow the song's tempo there; `Free` (milliseconds) and `Tap` work.
   - If the band wants a Tone King echo in time with the song: Live Room can keep it in time itself, on the message thread, with what section 9 already has. Sync on `Tap`, and the band's tempo written into `Delay Tempo` (`(BPM - 40) / 200`) whenever it changes. It reaches 40 to 240 only (the band's tempo goes from 30 to 300), the plugin's window and saved settings then read `Tap`, and at 40 BPM a quarter note measured 1100 ms where 1500 was expected, so long echoes may be cut short: to be measured before it is built.
   - The plugin is version 1.0.0; a later version may put it right. Worth one look at the maker's release notes before building anything. Nothing was downloaded or installed.
   - Nolly's delay 1 on `Note`: say that it takes the song's tempo when Play is pressed. Pretending a Play to make it listen would also start Superior Drummer and the click.

### 9.6 The help sentences of R12 against the plugins and their manuals

Confirmed by the measurements above: Level and Master (Darkglass preamp), Attack and Grunt, Nolly's Attack, Tone on Nolly's overdrive 1 and on Darkglass's fuzz and delay ("darker to the left, brighter to the right" holds; on the two Darkglass pedals the right is also thinner).

Not as written:
- **Speed (Tone King compressor)**, "How quickly it lets go after a loud note": measured the other way round for letting go. What `Fast` does sooner is clamp down.
- **Range (Darkglass auto-wah)**, "How far it opens": the manual has it as "the minimum cutoff frequency of the envelope filter" (600 Hz to 1.70 kHz), that is where the sweep starts, not how far it goes. Not measured.
- **Sync, "Band tempo: the song's tempo"**: true of Nolly's delay 2 and Darkglass's delay; not of Tone King's delay, in Live Room or in REAPER (the plugin stays at 120), and of Nolly's delay 1 only from the next Play (9.5, 8 to 10).

Agree with the manuals (not measured): Compression, Drive and Gain, Level and Volume on the pedals, Blend and Mix, Feedback, Low cut and High cut, Rate and Depth, Octave 1, Octave 2 and Dry level, the auto-wahs' Sensitivity, Attack and Decay or Release, Mod and Tape mod, Tape sat, Ping pong, Stereo and Stereo mode, Time, Low mids at and High mids at.

The manuals cannot settle: Tone King's reverb Pre-delay and Decay (the manual's lines for them are another control's text; the parameter reads 1.0 to 200.0 ms and 0 to 100 %), Bright (Nolly's manual was read only for the delays, compressor and reverb), and which position of Attack and Grunt does what (measured instead).

### 9.7 Tap tempo: not built, and what it takes

No parameter is a tap button (8.1, 4); the tempo it sets is one (`Delay-2 Tempo`, `Delay Tempo`; `value = (BPM - 40) / 200`), heard only while Sync reads `Tap` (seen again here on Tone King: 240 BPM gave a 250 ms quarter note).

- One call, `tapControl (memberId, tempoParameter)`, message thread: keeps the times of the last presses (up to five; a gap over two seconds starts again, as the phone's bass page does), and from the second press writes `60000 * (n - 1) / (last - first)` BPM, held to 40 to 240, into the tempo parameter. The press's time should be the mouse event's, not the time the call runs.
- A run of taps is one gesture: begun at the second press, ended by `followPluginPedals` when two seconds pass without a press, so it is saved once and undone as one.
- Refused, returning false, unless Sync reads `Tap`: the footswitch's lamp or cap can be drawn from `controlValue` of the Sync parameter.
- The phone's page should then call the same thing, so both taps agree.
- A test like 9.5's last: five presses 0.4 s apart, the tempo parameter near 150 BPM, the echo measured.

### 9.8 Running the checks, and trying it with the real plugins

`python3 Tests/stage_pedals.py` (about five minutes; needs the three plugins installed, no instruments, makes no sound). It drives the calls through two things that exist only in a test copy: the command `pedal` (`do`: begin, set, end, cancel, reset, turn, undo, undoStage, follow, lamp, watch, textValue, move) and `GET /pedals?id=`. `--answers` runs the measurements of 9.5 instead.

By hand, in a test copy with a guitar on Tone King and a bass on Darkglass, once the Stage's close-up calls these: turn Drive on the Stage with the plugin's window open and watch its knob follow, and the phone's page follow at its next read; turn it in the plugin's window and watch the Stage follow and Undo go grey; switch Pre FX off in the plugin and see the row's lamps read "on, not heard"; on the bass, switch EQ link and Distortion off and see the four tone knobs jump to the second set in both places; change the plugin on the phone while a knob is held on the Mac.
