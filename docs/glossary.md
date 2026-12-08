# Glossary

One word per thing. Use these in everything a person reads: labels, menus, help text, messages, the phone page. The design source is `Design/02-direction.md` section 9.

## Words on screen

| Use | Means | Do not use |
|---|---|---|
| **Player** | A person in the band | Member, musician. The button is "Add player" |
| **Instrument** | One sound source a player has (kit, guitar, microphone) | Rig, attachment |
| **Channel** | An instrument's strip in a mix | |
| **Live / Standby** | Whether an instrument is sounding | Off |
| **Scene** | A saved setup of the band (who is live, plugins, levels, mixes) | Preset (that word is for plugins) |
| **Setlist** | The ordered list of scenes | |
| **Song** | A Studio project: timeline, tracks, takes | Project |
| **Take** | Everything recorded by one press of Record take | Pass |
| **Wet** | A track recorded as heard, after the player's plugin | "as it was recorded" |
| **Dry** | A track of the raw interface input; it plays raw and takes its own effects | |
| **MIDI** | A track of the notes played; it plays through the player's plugin | |
| **Output track** | A track recording one output pair of a drum plugin | |
| **Bus** | A track that other tracks output into or send to | Return, aux, group |
| **Song master** | The last track of a song; everything passes through it | Master, Main |
| **Main mix** | The live mix feeding the main outputs. A take records each player's own tracks, not this mix; recorded tracks play back at their player's Main mix level. An instrument's level ("Main mix" in the Stage inspector, the marker's fader) sets this mix only, never anyone's headphones | Main, Mix level; "in every mix" for a level |
| *Name*'s **mix** | A player's headphone mix | Personal mix, monitor mix |
| **Mixes** | The tab with the Main mix and each player's mix (Cmd 2; View > Mixes). "Open Main mix" in the Stage inspector's Level section goes there, on the Main mix, with the channel selected | "Mixer" or "Mixer tab" in visible text (code keeps `MixerPanel`, `cmdMixer`); the Studio's **Song mixer** is the only mixer |
| **Mix** (link) | The small headphones link in a player's marker header, on a player with a mix of their own: opens the Mixes tab on *Name*'s mix, in Perform and Edit, changing nothing else. Its hover title is "*Name*'s mix". Orange while the player has no headphones chosen | Headphones (the word; the icon shows them) |
| **Output master** | The one level, meter and limiter in the shared strip | Master |
| **Output** | Where a mix or track plays | Plays from |
| **Click** | The metronome | Metronome |
| **Record take** | The one record action | Record Band |
| **Effects** | Plugins on a track or channel | FX, inserts |
| **More me** | One control that raises a player's own channels against the rest in their mix | |
| **Perform / Edit** | The Stage's two modes: Perform is for playing (levels locked by default), Edit adds the controls that change the band | Live mode, setup mode |
| **Marker** (design word; not shown) | The panel on the floor in front of a player's gear: their name and a row per instrument | Name plate |
| **Sound** | What an instrument plays through: its plugin ("No sound chosen" when there is none) | Patch, tone |
| **Hears through** | The headphone output a player's own mix plays from. Unset, it reads **Nowhere yet**, and the player's marker has the orange line **No headphones chosen** (a click goes to Hears through) and an orange Mix link (it goes to their mix) | Monitor output; "Off" for an unset output |
| **own** (tag) | Marks where a player hears their own instrument: the row in the Stage inspector's Output to mixes, and the player's own channels in the Mixes tab (strip, Send overview cell, inspector row). Its help begins "<Name> hearing themselves: ..." | me (confused with More me) |
| **No headphones chosen** | The orange line on a player's marker when their mix plays from no output (they hear nothing); a click chooses Hears through. Worded like "No input chosen" | "Hears nothing: choose Hears through" (too long for a narrow marker) |
| **Not being recorded** | While a take is recorded, a live instrument with no track in it (no input chosen, with an amp plugin or without; a drum kit or keyboard with no MIDI device chosen): a sentence on the Stage and an orange line on its row until Stop | "won't be recorded" |
| **Back to saved** | Brings the band back to the current scene as it was saved | Revert |
| **Amp shown** | Which amp picture stands in the room for an instrument ("Matches the plugin" when the plugin decides) | Amp in room |
| **Inspector** | The panel at the right with the details of what is selected | Properties |

Wet, Dry and MIDI are shown as plain text, never as chips that look like buttons.

## Words in the code

The code predates these terms. Keep code identifiers as they are; change visible text only.

| In the code | On screen |
|---|---|
| `Member`, `members` | Player (a `Member` with `ownerId` set is one of a player's instruments) |
| `Project` (Source/Studio/Project.h) | Song |
| `pass` on a clip | Take |
| `recordBand`, "Record Band" | Record take |
| `master` flag on a track | Song master |
| `FX` child, `addEffect` | Effects |
| `pluginOut` on a track | Output track |
| `scene` | Scene |

## Fixed colour meanings

The same everywhere, including the phone.

| Colour | Means |
|---|---|
| Red | Recording, armed, or an overload |
| Yellow | Solo |
| Blue | Mute |
| Green | Signal, live, connected, input monitoring |
| Orange | A warning about the engine or the limiter working |
| Green to yellow to red | Meter level |

Player and instrument colours appear only as stripes on names, clips and strips.
