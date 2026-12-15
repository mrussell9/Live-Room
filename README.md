# Live Room

> **Phone companion app:** [`Companion/ios/`](Companion/ios/) in this repository: the iPhone app each player uses to control their own sound and mix.

Live Room is a macOS app that runs a whole band through one computer and one audio interface. Every player plugs in and gets their own sound: an amp sim, a vocal chain or a drum sampler. Each player also has their own headphone mix and controls both from their phone. One press records the whole band. The Studio tab is a full multitrack editor for working on takes afterwards.

![The live room: every player and their gear on the Stage](docs/images/desktop-room.png)

## What it does

- **The Stage.** The band stands in a room drawn like a real studio, each player at their own place with their instruments, amps and pedals. Click a player to open their gear; double-click to open their sound. Drag a player to move them.
- **The equipment room.** Each player's own instruments, side by side. A player has one live instrument at a time, plus any microphones. Instruments on standby are faded, the selected one is outlined, and "Make live" switches between them, though never during a take.
- **Real plugins inside Live Room.** Amp sims, effects and drum samplers open on the Stage, next to the player's settings, not in a separate window. Clicking a player's pedals or amp in the room opens their plugin on that page. Kept settings and "Put my edited … back" mean a preset tried by mistake never costs a sound.
- **Mixes.** A Main mix plus one mix per player, each sent to its own headphone outputs, so everyone hears what they want.
- **Record take.** One press records the whole band. Each instrument is kept both with its sound and dry, and drums and keys played over MIDI also as MIDI, so a take can be re-amped or re-voiced later.
- **The Studio.** A multitrack timeline for recording, editing, comping, track effects (VST3 and Audio Units) and export.
- **Songs, scenes and setlist.** Save the band's whole setup for a song and step through a setlist. A scene that would change someone's instrument or drum kit waits until the take is stopped.
- **Tempo and click.** A shared tempo and metronome, which each player can put in or out of their own mix.
- **Phone companion.** Each player picks themselves on their phone and controls their own sound, presets and mix. The Mac serves the page itself, so any phone on the same Wi-Fi can use it from a browser, or from the [iPhone app](Companion/ios/).
- **E-drums.** Choose kits and drums, set levels, map pads to notes, and edit velocity curves and hi-hat positions. Live Room keeps a copy of the curves and hi-hat settings and puts them back when the kit changes.
- **Other audio.** A second audio device (for example an e-drum module's own sound over USB) and line-in sources such as a tablet or phone, in mono or stereo.

| The equipment room | A player's own mix |
|---|---|
| ![A player's equipment room: the live guitar outlined, the one on standby faded](docs/images/desktop-gear.png) | ![A player's own headphone mix](docs/images/desktop-mixer.png) |

| The Studio |
|---|
| ![The Studio tab](docs/images/desktop-studio.png) |

| Phone: pick yourself | Phone: your sound and mix |
|---|---|
| <img src="docs/images/phone-home.png" width="280" alt="Choosing who you are on the phone"> | <img src="docs/images/phone-player.png" width="280" alt="A player's page on the phone"> |

## Building

Requirements: macOS 12 or later, Xcode command line tools, CMake 3.22 or later, Ninja, and [JUCE](https://github.com/juce-framework/JUCE) (developed against 9.0.5).

```bash
git clone https://github.com/mrussell9/Live-Room.git
cd Live-Room
git clone --branch 9.0.5 --depth 1 https://github.com/juce-framework/JUCE.git third_party/JUCE
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
open "build/LiveRoom_artefacts/Release/Live Room.app"
```

`deploy.sh` builds, installs a signed copy into `dist/` and starts it. It expects a local signing keychain and falls back to an unsigned copy if there is none.

Plugins are not included. Live Room hosts whichever VST3 plugins (for players) and VST3 or Audio Unit plugins (for Studio track effects) are installed on the Mac.

## Layout

| Path | What is there |
|---|---|
| `Source/` | The app: audio engine, the Stage and equipment room, mixes, plugin hosting, the server for phones |
| `Source/Studio/` | The Studio tab: timeline, recording, editing, track effects, export |
| `Assets/stage/` | The rendered pictures of the live room and the equipment room, which the app assembles for each band |
| `Assets/remote.html` | The phone companion's page, served by the app |
| `Companion/ios/` | The iPhone app; see [Companion/ios/README.md](Companion/ios/README.md) |
| `art/` | Blender scripts that render the rooms and every piece of gear |
| `Design/` | The design specs and mockups |
| `docs/` | Architecture, the phone protocol, real-time rules, glossary and product direction |
| `Tests/` | Checks that drive a test copy of the app; see [Tests/README.md](Tests/README.md) |

## Credits

The rooms and gear are rendered from 3D models, textures and a typeface by other people, under CC0, CC BY 4.0 and Apache 2.0 licences. Every author, source and licence is listed in [Assets/stage/credits.json](Assets/stage/credits.json) and in the app's Credits window.

[Assets/models/CREDITS.md](Assets/models/CREDITS.md) is the list of the instrument models in `Assets/models/`, written for the first version of the room. Nine of them are still what today's pictures of the gear are rendered from, and they are credited in `Assets/stage/credits.json` with everything else. The other two, a bass and a drum kit, are licensed for non-commercial use only: the app no longer holds any picture made from them, and the two models are to be taken out of the repository. The first room itself, a drawn room with cut-out instruments, is gone from the app.

The amp, effect and drum plugins a band uses belong to their makers. Live Room is not affiliated with any of them.
