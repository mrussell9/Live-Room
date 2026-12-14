# Live Room

> **Phone companion app:** [`Companion/ios/`](Companion/ios/) in this repository: the iPhone app each player uses to control their own sound and mix.

Live Room is a macOS app that runs a whole band through one computer and one audio interface. Every player plugs in and gets their own sound: an amp sim, a vocal chain or a drum sampler. Each player also has their own headphone mix and controls both from their phone. One press records the whole band. The Studio tab is a full multitrack editor for working on takes afterwards.

![The live room: every player and their gear on the Stage](docs/images/desktop-room.png)

## What it does

- **The Stage.** The band stands in a room drawn like a real studio, each player at their own place with their instruments, amps and pedals. Click a player to open their gear; double-click to open their sound. Drag a player to move them.
- **The equipment room.** Each player's own instruments, side by side. A player has one live instrument at a time, plus any microphones. Instruments on standby are faded, the selected one is outlined, and "Make live" switches between them, though never during a take.
- **Real plugins inside Live Room.** Amp sims, effects and drum samplers open on the Stage, next to the player's settings, not in a separate window. Clicking a player's pedals or amp in the room opens their plugin on that page. Kept settings and "Put my edited … back" mean a preset tried by mistake never costs a sound.
- **A built-in amp.** Neural Amp Modeler is built in: an amp sound, a cab and pedals, each loaded from a file, plus a Doubler that turns one guitar into two.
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

## Download

The ready-to-run app for Apple silicon Macs is on the [Releases page](https://github.com/mrussell9/Live-Room/releases/latest). Unzip it and move **Live Room** into Applications.

The app is not notarized by Apple, so the first time you open it macOS will refuse. Open **System Settings > Privacy & Security**, scroll down to the message about Live Room and click **Open Anyway**. Live Room then asks for the microphone, which it needs to hear your audio interface.

Phones need no app: on the same Wi-Fi, open the address Live Room shows. An iPhone wrapper is in [`Companion/ios/`](Companion/ios/).

Plugins are not included. Live Room hosts whichever VST3 plugins (for players) and VST3 or Audio Unit plugins (for Studio track effects) are installed on the Mac.

## Building from source

Requirements: macOS 12 or later, Xcode command line tools, CMake 3.22 or later and Ninja.

```bash
git clone https://github.com/mrussell9/Live-Room.git
cd Live-Room
git clone --branch 9.0.5 --depth 1 https://github.com/juce-framework/JUCE.git third_party/JUCE
git clone --branch v0.6.2 --depth 1 https://github.com/sdatkinson/NeuralAmpModelerCore.git third_party/NeuralAmpModelerCore
git init third_party/eigen
git -C third_party/eigen fetch --depth 1 https://gitlab.com/libeigen/eigen.git bc3b39870ecb690a623a3f49149a358b95c5781d
git -C third_party/eigen checkout FETCH_HEAD
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
open "build/LiveRoom_artefacts/Release/Live Room.app"
```

The Eigen commit is the one NeuralAmpModelerCore v0.6.2 pins.

## Development

This branch holds only what is needed to build and run Live Room. Design documents, tests, the scripts that render the rooms and the full history are on the [`devel`](https://github.com/mrussell9/Live-Room/tree/devel) branch.

## Credits

The rooms and gear are rendered from 3D models, textures and a typeface by other people, under CC0, CC BY 4.0 and Apache 2.0 licences. Every author, source and licence is listed in [Assets/stage/credits.json](Assets/stage/credits.json) and in the app's Credits window. Live Room is built with [JUCE](https://juce.com); the built-in amp's software (NeuralAmpModelerCore, JSON for Modern C++, Eigen) is listed in [Assets/software_credits.json](Assets/software_credits.json).
