# Live Room Phone Companion

> **Desktop app:** [Live Room](../../README.md), at the top of this repository — the macOS app this companion connects to. You need it running to use this.

The iPhone app for [Live Room](../../README.md), a macOS app that runs a band practice from one computer. Each band member opens the companion, picks themselves, and controls their own sound and headphone mix from their phone.

| Pick yourself | Drum kit |
|---|---|
| <img src="docs/phone-home.png" width="280" alt="Choosing who you are"> | <img src="docs/phone-drums.png" width="280" alt="The drum kit page"> |

## What you can do from the phone

- Choose which band member you are, or add a new one.
- Control your instrument's plugin: presets, amp and pedal settings, bypass.
- Set your own headphone mix without changing anyone else's.
- Start and stop recording the band.
- For drummers using Superior Drummer 3: change kits and drums, set levels, map pads, and edit velocity curves and hi-hat pedal positions.

## How it works

The app is a thin shell. It finds Live Room on the local network (Bonjour, service type `_liveroom._tcp`), then shows the page the Mac serves. The page itself is part of the desktop app, [`Assets/remote.html`](../../Assets/remote.html), so the interface always matches the version of Live Room it is talking to.

Because the Mac serves the page, any phone or tablet on the same Wi-Fi can also use it from a browser at `http://<the Mac's name>.local:8750`, without this app.

The phone and the Mac must be on the same network.

## Building

Requirements: Xcode 16 or later, iOS 16 or later.

1. Open `Companion/ios/LiveRoom.xcodeproj` in Xcode.
2. Under Signing & Capabilities, choose your own development team.
3. Run it on an iPhone or in the simulator.

## Source

| File | What it does |
|---|---|
| `LiveRoom/LiveRoomApp.swift` | App entry point |
| `LiveRoom/RoomFinder.swift` | Finds rooms on the network and resolves their address |
| `LiveRoom/RoomPicker.swift` | The list of rooms found, and typing an address by hand |
| `LiveRoom/RoomView.swift` | Shows the room's page |

The companion lives here, in the `Companion/ios` folder of the Live Room repository. It no longer has a repository of its own.
