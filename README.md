# Live Room

> **Phone companion app:** [mrussell9/Live-Room-Phone-Companion](https://github.com/mrussell9/Live-Room-Phone-Companion) — the iPhone app each band member uses to control their own sound and mix.

Live Room is a macOS app that runs a whole band practice from one computer and one audio interface. Each player plugs in, gets their own plugin (amp sim, vocal chain, drum sampler), their own headphone mix, and a phone remote to control both.

![The stage: every member and instrument in the room](docs/images/desktop-room.png)

## What it does

- **Stage.** Add band members and their instruments. Each instrument takes an input from the interface (or MIDI, for drums and keys) and runs through a VST3 plugin of its own.
- **Mixer.** A main mix plus a separate mix per member, each sent to its own outputs, so everyone hears what they want in their headphones.
- **Studio.** Record the whole band at once, or one member at a time, onto a multitrack timeline with editing and export.
- **Scenes and setlist.** Save the band's whole setup for a song and step through a setlist.
- **Transport and click.** A shared tempo and metronome, per member in or out of their mix.
- **Phone companion.** Every member picks themselves on their phone and controls their own plugin, levels and mix. The Mac serves the page itself, so any phone on the same Wi-Fi can use it from a browser, or from the [iPhone app](https://github.com/mrussell9/Live-Room-Phone-Companion).
- **E-drums with Superior Drummer 3.** Choose kits and drums, set levels, map pads to notes, and edit velocity curves and hi-hat pedal positions. Curves and hi-hat settings are written into Superior Drummer itself; Live Room keeps a copy and puts it back when the kit changes.
- **Other audio.** A second audio device (for example an e-drum module's own sound over USB) and line-in "audio sources" such as a tablet or phone, in mono or stereo.

| Mixer | Studio |
|---|---|
| ![A member's own headphone mix](docs/images/desktop-mixer.png) | ![The Studio tab](docs/images/desktop-studio.png) |

| Phone: pick yourself | Phone: drum kit |
|---|---|
| <img src="docs/images/phone-home.png" width="280" alt="Phone companion home"> | <img src="docs/images/phone-drums.png" width="280" alt="Phone companion drum page"> |

## Building

Requirements: macOS 12 or later, Xcode command line tools, CMake 3.22 or later, and [JUCE](https://github.com/juce-framework/JUCE) (developed against 9.0.5).

```bash
git clone https://github.com/mrussell9/Live-Room.git
cd Live-Room
git clone --branch 9.0.5 --depth 1 https://github.com/juce-framework/JUCE.git third_party/JUCE
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
open "build/LiveRoom_artefacts/Release/Live Room.app"
```

`deploy.sh` builds, installs a signed copy into `dist/` and starts it. It expects a local signing keychain and falls back to an unsigned copy if there is none.

Plugins are not included. Live Room hosts whichever VST3 plugins are installed on the Mac.

## Layout

| Path | What is there |
|---|---|
| `Source/` | The app: audio engine, stage, mixer, plugin hosting, the HTTP server for phones |
| `Source/Studio/` | The Studio tab: timeline, recording, editing, export |
| `Assets/remote.html` | The phone companion's page, served by the app |
| `Assets/` | Artwork built into the app |
| `Companion/ios/` | The iPhone app (published as [Live-Room-Phone-Companion](https://github.com/mrussell9/Live-Room-Phone-Companion)) |
| `art/` | Scripts that render the room and instrument artwork |
| `Tests/` | Checks that drive a test copy of the app; see [Tests/README.md](Tests/README.md) |

## Credits

The 3D instrument models, room textures and carpets come from other people's work under Creative Commons licences. Authors, sources and licences are listed in [Assets/models/CREDITS.md](Assets/models/CREDITS.md). Two of the models are licensed for non-commercial use only.

Superior Drummer is a product of Toontrack; the amp and pedal plugins shown belong to their makers. Live Room is not affiliated with any of them.
