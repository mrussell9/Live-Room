# Live Room

> **Phone companion app:** [`Companion/ios/`](Companion/ios/) in this repository: the iPhone app each player uses to control their own sound and mix.

Live Room is a macOS app that runs a whole band through one computer and one audio interface. Every player plugs in and gets their own sound: an amp sim, a vocal chain or a drum sampler. Each player also has their own headphone mix and controls both from their phone. One press records the whole band. The Studio tab is a full multitrack editor for working on takes afterwards.

## What it does

- **The Stage.** One tab per player, plus the Main mix. A player's tab is their signal chain: the instrument's input, its plugins, the player's headphone mix and where it goes out. A player can have several instruments; one is live at a time, plus any microphones, and "Make live" switches between them, though never during a take.
- **Real plugins inside Live Room.** Amp sims, effects and drum samplers open on the player's tab, not in a separate window. Kept settings and "Put my edited … back" mean a preset tried by mistake never costs a sound. The built-in amp (Neural Amp Modeler) has its own amp, cab and pedal pages.
- **Mixes.** A Main mix plus one mix per player, each sent to its own headphone outputs, so everyone hears what they want.
- **Record take.** One press records the whole band. Each instrument is kept both with its sound and dry, and drums and keys played over MIDI also as MIDI, so a take can be re-amped or re-voiced later.
- **The Studio.** A multitrack timeline for recording, editing, comping, track effects (VST3 and Audio Units) and export.
- **Import.** File > Import... brings in a song to play along to, a MIDI file for a player, or a Logic project (.logicx or .zip) as a new song.
- **Songs, scenes and setlist.** Save the band's whole setup for a song and step through a setlist. A scene that would change someone's instrument or drum kit waits until the take is stopped.
- **Tempo and click.** A shared tempo and metronome, which each player can put in or out of their own mix.
- **Phone companion.** Each player picks themselves on their phone and controls their own sound, presets and mix. The Mac serves the page itself, so any phone on the same Wi-Fi can use it from a browser, or from the [iPhone app](Companion/ios/).
- **E-drums.** Choose kits and drums, set levels, map pads to notes, and edit velocity curves and hi-hat positions. Live Room keeps a copy of the curves and hi-hat settings and puts them back when the kit changes.
- **Other audio.** A second audio device (for example an e-drum module's own sound over USB) and line-in sources such as a tablet or phone, in mono or stereo.

## What it looks like

**The band.** Everyone on one screen: what they play, what it runs through, their headphone level and "More me".

![The Band tab with four players](docs/images/desktop-band.png)

**A player.** Their signal chain down the left, and the part you click opens beside it. Here, the built-in amp.

![A guitarist's tab with the built-in amp open](docs/images/desktop-player.png)

**A player's own headphone mix.** Changing it changes nobody else's.

![A player's headphone mix](docs/images/desktop-mixer.png)

**The Studio.** Tracks, markers and clips, with the song's mixer below.

![The Studio with the song mixer open](docs/images/desktop-studio-mixer.png)

**Import.** One window for audio, MIDI and Logic projects.

![The Import window over the Studio](docs/images/desktop-import.png)

**On the phone.** Pick yourself, then control your own sound and what you hear.

| Pick yourself | Your sound | What you hear |
|---|---|---|
| <img src="docs/images/phone-home.png" width="260" alt="Choosing who you are on the phone"> | <img src="docs/images/phone-player.png" width="260" alt="A player's instruments on the phone"> | <img src="docs/images/phone-mix.png" width="260" alt="A player's headphone mix on the phone"> |

## Building

Requirements: macOS 12 or later, Xcode command line tools, CMake 3.22 or later, Ninja, and [JUCE](https://github.com/juce-framework/JUCE) (developed against 9.0.5).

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

Configuring changes three lines of JUCE in `third_party/JUCE` the first time it runs (`cmake/juce_changes.cmake`), so that JUCE's audio graph never asks for memory while sound is playing. It says so when it does, changes nothing after that, and stops with an explanation if the JUCE in that folder is not 9.0.5 as fetched above.

`deploy.sh` builds, installs a signed copy into `dist/` and starts it. It expects a local signing keychain and falls back to an unsigned copy if there is none.

Plugins are not included. Live Room hosts whichever VST3 plugins (for players) and VST3 or Audio Unit plugins (for Studio track effects) are installed on the Mac.

## Layout

| Path | What is there |
|---|---|
| `Source/` | The app: audio engine, the Stage, mixes, plugin hosting, the server for phones |
| `Source/Studio/` | The Studio tab: timeline, recording, editing, track effects, export |
| `Assets/amp/` | The rendered pictures of the built-in amp's amp, cab and pedal pages |
| `Assets/remote.html` | The phone companion's page, served by the app |
| `Companion/ios/` | The iPhone app; see [Companion/ios/README.md](Companion/ios/README.md) |
| `art/` | Blender scripts that render the built-in amp's pictures |
| `Design/` | The design specs and mockups |
| `docs/` | Architecture, the phone protocol, real-time rules, glossary and product direction |
| `Tests/` | Checks that drive a test copy of the app; see [Tests/README.md](Tests/README.md) |

## Credits

The built-in amp's pictures are modelled for Live Room; the figures printed on them are set in Roboto (Apache License 2.0). It is listed in [Assets/credits.json](Assets/credits.json) and in the app's Credits window, with the notices of the software built in ([Assets/software_credits.json](Assets/software_credits.json)).

The amp, effect and drum plugins a band uses belong to their makers. Live Room is not affiliated with any of them.
