# 3D model credits

The instrument models the Stage's gear is rendered from (`art/models.py`, used by `art/stage_items.py`) were downloaded
from Sketchfab. Details below are taken from the metadata inside each file. All are CC BY 4.0 and are credited in
`Assets/stage/credits.json` (from `art/items.json`) and the app's Credits window.

| File | Title | Author | Licence | Source |
|---|---|---|---|---|
| Guitar/Stratocaster/stratocaster.glb | Stratocaster | varin | CC-BY-4.0 | https://sketchfab.com/3d-models/stratocaster-2a29975b708b4106a84d5b51e3ede608 |
| Guitar/LesPaul/epiphone_les_paul_standard.glb | Epiphone Les Paul Standard | proudlove1 | CC-BY-4.0 | https://sketchfab.com/3d-models/epiphone-les-paul-standard-bd6d9c5cb48743288106cfa1d527932c |
| Guitar/ES335/gibson_es-335_bigsby_cherry_electric_guitar.glb | Gibson ES-335 Bigsby Cherry Electric Guitar | petshopboy6900 | CC-BY-4.0 | https://sketchfab.com/3d-models/gibson-es-335-bigsby-cherry-electric-guitar-19c2d407936348fea793733a44e95342 |
| Guitar/Acoustic/acoustic_guitar.glb | Acoustic Guitar | Blaž Mraz (Mraz3D) | CC-BY-4.0 | https://sketchfab.com/Mraz3D |
| Bass/PBass/percussion_bass_guitar.glb | Percussion bass guitar | Kanade_Tatibana | CC-BY-4.0 | https://sketchfab.com/3d-models/percussion-bass-guitar-d1f04fc920b8425a9a78b057b532dd89 |
| Bass/PJBass/fender_pj_bass.glb | Fender PJ Bass | Ryan_Nein | CC-BY-4.0 | https://sketchfab.com/3d-models/fender-pj-bass-50bdb58f21dd4d2bb6d4b884b760ce52 |
| Drums/drum_kit.glb | Drum Kit | art.katja | CC-BY-4.0 | https://sketchfab.com/3d-models/drum-kit-898f2f4ba1704abe9c784066e2b0f751 |
| Keys/yamaha_keyboard.glb | Yamaha Keyboard | Ryan_Nein | CC-BY-4.0 | https://sketchfab.com/3d-models/yamaha-keyboard-2aa552c16dc745a888a3a8ba31d84822 |
| Microphone/microphone.glb | microphone | ssmilerok | CC-BY-4.0 | https://sketchfab.com/3d-models/microphone-545b82406abf465cb0fd91a4be42ac05 |

Two models with non-commercial licences (a bass and a black drum set) were taken out of the repository on 2026-12-15
(`docs/cleanup-old-stage.md` step 2b); the app holds no picture made from them since `29d940f`. The black kit is a finish of the CC BY
kit above.

## The room

`Assets/room/` holds the free materials the rooms still use, fetched by `art/fetch_room_assets.py`.

| What | Used by | Source | Licence |
|---|---|---|---|
| Plaster and ceiling-board textures (white_plaster_02, dark_wooden_planks) | `art/lookdev.py` | Poly Haven, https://polyhaven.com | CC0 |
| A silk Kashan carpet (Met accession photo DT5450; rug_kashan_a) | The riser's rug, `art/stage/study.json` | Metropolitan Museum of Art open access, via Wikimedia Commons | CC0 |
