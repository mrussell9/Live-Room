# The pedals inside each amp plugin

Research only, 2026-12-09, by plugin-host. No code changed, no plugin loaded, no test copy started. Written for the stage-artist (the `BOARDS` table in `art/pedals.py`) and for whoever later lets the Stage follow a pedal's on/off state.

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

Shared look: a flat brushed-aluminium top plate, the same pale silver on every pedal (`#C1C1C1`), set into a body whose colour shows as a rim round the plate and as the skirt below it. So from above each pedal reads as silver with a coloured edge; from the player's side the coloured skirt shows. Chicken-head pointer knobs (cream, with a grey and a taupe set as well: most likely taupe on the compressor and grey on the reverb, not confirmed), one footswitch bottom centre. The lamp is white in the plugin's lamp picture; where it sits on each pedal was not seen.

### Before the amp (the pedalboard)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 0 | Wah, with an auto-wah mode | A treadle pedal, not a box | Black, dark grey rubber tread `#4B4B4B` | 0 on the pedal (its four settings are drawn beside it) | 0 (the treadle; on/off is a switch beside it) | Long rocker, slightly wider at one end (the top in the plugin's picture) than the other, a pivot pin showing on each side at mid length |
| 1 | Compressor | Yes | Warm grey (taupe) body: rim `#868377`, skirt `#45433B` | 3, two at the top and one centred below | 1 | A mini toggle between the top two knobs |
| 2 | Overdrive | Yes | Teal body: rim `#478B8A`, skirt `#1D4B4A` | 4, two by two | 1 | Nothing else |
| 3 | Overdrive (second) | Yes | Copper red body: rim `#8A503C`, skirt `#472219` | 4, two by two | 1 | Same layout as the first, colour apart |

### After the amp (drawn as pedals too)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 4 | Chorus | Yes, standard size | Blue-grey body: rim `#7C8C91`, skirt `#404A4F` | 3, two at the top and one centred below | 1 | Nothing else |
| 5 | Delay (stereo, tap tempo) | Yes, double width (about 1.2 wide to 1 deep) | Amber-brown body: rim `#99652D`, skirt `#523018` | 6: one each side of the read-out, four in a row below | 2, bottom left and bottom right | A wide grey-green read-out (`#626A5E`) at the top centre; two mini toggles above it |
| 6 | Reverb | Yes, about one and a quarter standard widths | Dark grey body: rim `#727170`, skirt `#393837` | 5: three in a row at the top, two below at the outer edges | 1 | Nothing else |

Left out: the amp's own reverb and tremolo knobs (part of the amp face), the attenuator, gate, transpose, doubler and the 9-band EQ panel. None is a pedal.

Noticed along the way: this version of the plugin holds pictures of the combo in five colours (black, brown, cream, red, turquoise). Live Room offers four (`toneKingColour`: turquoise, red, brown, cream).

## 4. Darkglass Ultimate (bass)

Signal order: bass -> Compressor -> Auto-wah -> Octaver -> Fuzz -> preamp pedal (one of two) -> cab -> EQ -> Chorus -> Delay. The manual says the auto-wah sits after the compressor by design.

Shared look of the six effect pedals: matte, single-colour pastel enclosures with soft rounded edges and a darker base of the same hue, black round knobs with a white pointer line, one large dark round footswitch at the bottom centre with a small lamp to its left (blue-white when lit). Each face carries pale line art in the plugin; that is the maker's artwork and is not to be imitated.

### Before the preamp (the pedalboard)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 1 | Compressor | Yes | Pale sage green `#A8BC98` (lit top `#D7E0D0`, base `#2D3823`) | 3, two at the top and one centred below | 1 | Nothing else |
| 2 | Auto-wah (envelope filter) | Yes, a box, not a treadle | Lilac `#B8A6BA` (base `#524254`) | 4, two by two | 1 | Nothing else |
| 3 | Octaver | Yes | Sand `#C2AB8E` (base `#5F4B32`) | 3, two at the top and one centred below | 1 | Nothing else |
| 4 | Fuzz | Yes | Dusty rose `#A6797A` (base `#2D1716`) | 4, two by two | 1 | Nothing else |
| 5 | Preamp pedal, one of two (the Stage's `b7k` / `vdu`) | Yes, double width (about 1.2 wide to 1 deep) | `b7k`: black face `#484648` on a brushed silver body `#777475`. `vdu`: brushed silver face `#B9B6B8` on the same body | 8, two rows of four | 2, bottom left and bottom right, a lamp above each | Four mini toggles between the knob rows, two in each half. This is the pedal the Stage stands on the cab today |

### After the cab (drawn as pedals too)

| # | Effect | Stomp box? | Main colour (about) | Knobs | Footswitches | Other |
|---|---|---|---|---|---|---|
| 6 | Chorus | Yes, standard size | Pale blue-grey `#AAB8C2` (base `#37434C`) | 3, two at the top and one centred below | 1 | A mini toggle between the top two knobs |
| 7 | Delay (tape style, tap tempo) | Yes, double width | Dusty rose `#AB8488` (base `#4B2F32`), close to the fuzz | 6: one each side of the read-out, four in a row below | 2, bottom left and bottom right | A wide blue-grey read-out (`#788793`) at the top centre; two mini toggles above it |

Left out: the 9-band EQ (drawn as a black rack unit with slots lit violet, the only rack in the three plugins), the gate and transpose.

## 5. For the pedalboard art

- Sizes are not given by the plugins; proportions are. Every standard pedal is about 1 : 1.65 (a common 66 x 122 mm box fits). The double-width ones (the three tap delays and the bass preamp) are about 1.2 : 1 (roughly 145 x 120 mm). Tone King's reverb is in between.
- Each plugin has its own family look, which is what makes the board change visibly with the plugin: Nolly is saturated brushed colour, Tone King is silver tops with coloured edges and pointer knobs, Darkglass is matte pastel. The six tables above give 4, 3 (plus a wah) and 4 (plus the preamp pedal) pedals before the amp.
- Whether the board shows only the pedals before the amp, or the after-amp pedals too, is the owner's call. Real boards carry delay and reverb, and all three plugins draw them as pedals, but they sit after the cab in the signal, which a board in front of the amp cannot be literal about.
- Lamp colours seen: Nolly violet, Tone King white, Darkglass blue-white. See section 6 before lighting any of them: until the engine follows the switches, a pedal's lamp is drawn dark on every pedal alike.
- The colours are sampled from the plugins' own pictures (shaded renders), so treat each as "about".

## 6. Can Live Room tell which pedals are switched on?

Yes in principle, from the plugin's parameters, not from its saved state. Not built, and not to be drawn until it is.

What exists today:
- Every pedal has its own on/off parameter, and each page has a section switch above them. The phone already lists and turns them (`Remote::describePlugin` in `Source/Remote.cpp`, drawn by `stomp()` in `Assets/remote.html`), so the names below are the ones the plugins report to Live Room now. They were read from `Assets/remote.html`, not re-read from the plugins for this note.
- The engine already follows other parameters of these plugins for the Stage: `Engine::followPluginAmps` (`Source/Engine.cpp`) looks parameters up by name when the plugin instance changes and reads `getValue()` on the message thread ("Amp Type", "Cab Type (Unlinked)", "Amp/Cab Linked", "Preamp Model", "Cab Type"). Pedal switches can be followed the same way: no audio-thread work, no lock, no plugin call that is not safe (the value is JUCE's cached copy).

| Plugin | Section switch | Pedal switches |
|---|---|---|
| Archetype Nolly X | `Active Pre FX Section`; `Active Post FX Section` | `Compressor Active`, `Overdrive-1 Active`, `Delay-1 Active`, `Overdrive-2 Active`; `Delay-2 Active`, `Reverb Active` |
| Tone King Imperial MKII X | `Wah Section Active` (the wah's own on/off); `Pre FX Section Active`; `Post FX Section Active` | `Auto-Wah Active` (a mode of the wah, not its on/off); `Compressor Active`, `Overdrive 1 Active`, `Overdrive 2 Active`; `Chorus Active`, `Delay Active`, `Reverb Active` |
| Darkglass Ultimate | `Pre-FX Section Active`; `Preamp Section Active`; `Post FX Section Active` | `Compressor Active`, `Auto-Wah Active`, `Octaver Active`, `Fuzz Active`; `Preamp Model` (which preamp pedal, already followed), `Preamp Distortion` (its second footswitch); `Chorus Active`, `Delay Active` |

What a later change must get right:
- A pedal is heard only when its own switch and its section's switch are both on. A lit lamp must mean both.
- Check each switch's direction with the real plugin. Nolly's "Amp/Cab Linked" already reads the opposite way to its name, and Nolly's binary still carries "bypass" names for the pedal switches beside the "active" ones.
- Changes arrive from four places and all must move the picture: the plugin's own window, the phone, a plugin preset, and a saved band or scene being put back.
- The saved state is the plugin's own opaque block. The factory preset files do show readable keys (`compressorActive`, `overdrive1Active`, `fuzzActive`, `sectionActive` and so on), but the format is undocumented and may change with a plugin update: do not parse it. Ask the loaded plugin. A player whose plugin is not loaded (failed to load, or crashed) therefore has no known pedal state, and the board must have a look for "not known" that is not "off".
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

Not checked:
- No plugin window was opened. Tone King's and Darkglass's knobs, footswitch caps, lamps and lettering are separate layers in the plugin, so their knob counts come from the knob shadows in the background pictures matched against the manuals' control lists (they agree for every pedal); which Tone King pedal wears which knob colour is a guess, and where Tone King's lamps sit was not seen.
- Nolly's pictures are from the 1.0.0 manual; the installed plugin is 1.0.2.
- The parameter names in section 6 were not re-read from the plugins, and no switch's direction was tested.
