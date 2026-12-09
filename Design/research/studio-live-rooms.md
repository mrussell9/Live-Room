# Real studio live rooms, and the room to build for the photoreal Stage

Researched 2026-12-08 for the owner's request: "look at what real studios' Live Rooms look like. Model them off of one of those."

**Inputs**
- `docs/competitive-research.md`, section A (the photoreal Stage).
- `Design/03-stage.md`.
- `docs/stage-photoreal-plan.md`, sections 1.3, 2.1 to 2.5 and 3.5. Its requirements are what section 4 must meet: 14 stations and 36 spots, about 0.4 m between footprints, one raised camera, every spot's largest item at least about 70% visible, a horizontal field of view of about 52° or less across the safe frame, a list of the fixed things that stand in front of gear, and a room modelled beyond the frame.

**Owner's decisions this follows**
- A generic studio.
- An acoustic drum kit.
- Built by us in Blender 3.6 from free assets.
- The app may one day be shared, so only licences that allow redistribution in an app; CC0 preferred.

**Conventions**, as in `docs/competitive-research.md`:
- **Fact** lines carry a source link. **Assessment** lines are my judgment.
- "Not in text" means the studio's pages and the articles I could read do not describe it. The photo galleries in section 5 may show it; the modeller should look rather than trust a description I could not check.
- **Every number in section 4 is ours.** It is a room of our own with a real room's character, not a replica. Values go into `art/stage/room.json` in metres and degrees.

---

## 0. In short

**The model: Sound Emporium, Studio A (Nashville).**
- A 9.75 x 13.7 m tracking room with a 6.1 m (20 ft) ceiling ([Sound Emporium](https://soundemporiumstudios.com/studio-a)).
- Original parquet floor ([Mix](https://www.mixonline.com/recording/studio-showcase-the-legacy-of-sound-emporium)).
- Three booths, among them "our famous drum room", and Private Q cue boxes, one per player ([Sound Emporium](https://soundemporiumstudios.com/studio-a)).
- It is a member of the classic mid-size wood-room family. Its siblings Ardent A, EastWest 2 and Sunset Sound supply the dressing: maple and mahogany woodwork, warm geometric lamps, wood panelling.
- We take its size, height, floor, booths and character. We do not use its name, signage or any photograph.

**Why this room**
- It is the smallest room in the survey that holds the plan's 14 stations with 0.4 m gaps inside a 52° view.
- Wood, fabric and plaster are the easiest surfaces to make photoreal from CC0 textures.
- It reads at once as "a band recording studio", and as no one studio in particular.

**Runner-up: Ardent Studio A** (Memphis): 7.8 x 12.0 m, 5.6 m ceiling ([Ardent](https://ardentstudios.com/the-studios/studio-a/)).
- Same family, cosier. I tried it first.
- It holds about 10 stations, not 14, under the plan's rules. Pick it if the station count drops.

**Alternative character: Rockfield's Coach House**: stone walls and a timber ceiling ([Sound On Sound](https://www.soundonsound.com/music-business/rockfield-studios-wales)).

**Key brief**
- The room: 9.75 W x 13.7 D x 6.1 H, seen down its length from a raised control room at one end, as Abbey Road Two's control room overlooks its floor.
- The camera: 4.0 m behind the glass, 3.8 m up, tilted 19.2° down, 24 mm lens on a 36 mm sensor. That gives 51.3° across the 3840 px safe frame and 73.7° across the 6000 px master.
- The plan:
  - At the back: the drum riser and a second kit, one guitar or bass station beside the riser, and the vocal booth behind the back wall's window.
  - In the middle: two keys stations, with a guitar station along each side wall.
  - At the front: three guitar stations and three open vocal mics.
- Surfaces: parquet floor, mahogany-tone dado, maple-tone slats, fabric panels, corner traps, a QRD diffuser and fabric clouds.
- Light: warm sconces and lamps plus soft fill from above.
- Dressing: cables, stands and a cue mixer at every station.

---

## 1. The rooms surveyed

Twelve rooms: famous halls, the classic rock rooms, and mid-size and small professional rooms. Sizes are converted to metres (1 ft = 0.305 m) and rounded.

### 1.1 Summary table

| Room | Size (m), ceiling | Character in one line | Fit (assessment) |
|---|---|---|---|
| Abbey Road Studio Two, London | about 18.3 x 12.2, 7 to 7.3 high | A tall, plain hall; the control room up a staircase, overlooking the floor | Too big and too recognisable. Its **raised control room** is the precedent for our camera |
| Electric Lady Studio A, New York | 10.7 x 11.6; 5.5 high (one secondary source) | A curved plaster shell over a wood floor | Good size. The curves are hard to build and too recognisable |
| Sound City Studio A (now Dave Grohl's), LA | about 185 m² | An odd-shaped room famous for drums against the back wall | Right type, but too little documented to model |
| Blackbird Studio C, Nashville | Not in text | Walls and ceiling covered in wooden diffusion blocks | A striking look, but one specific room, and now a mix room |
| EastWest Studio 1 / 2, LA | Not in text (Studio 3 is 40 m²) | Cream floor and walls (1); wood-panelled walls (2) | Studio 2 is in the chosen family |
| Sunset Sound, LA | Studio 2 probably 10.7 x 13.7, 7 high | Wood and faux-wood surfaces, non-parallel walls | Same family and nearly the same size; less documented |
| RAK Studio 1, London | Not in text (up to 35 musicians) | A large room with plenty of natural light | Too big; daylight fixes a time of day |
| Real World Big Room, Box (UK) | about 185 m² | A glass extension over a millpond, with no separate control room | No "through the glass" view |
| Rockfield Coach House / Quadrangle, Wales | 150 m² / 170 m² | Stone walls and a timber ceiling in a farm building | The alternative character |
| Sonic Ranch Adobe, Texas | 9.1 x 8.5, 4.9 high | A vaulted wooden ceiling in a 100-year-old adobe | Lovely but regional; too small for 14 stations |
| Ardent Studio A, Memphis | 7.8 x 12.0, 5.6 high | Maple and mahogany wood, three big booths, cue stations | **Runner-up**: too narrow for 14 stations under the plan's rules |
| **Sound Emporium Studio A, Nashville** | **9.75 x 13.7, 6.1 high** | **Two storeys high; parquet floor; three booths, one a drum room; a cue box per player** | **Chosen** |

Smaller professional rooms, for scale:
- **Kingsize Soundlabs Studio A** (Chicago): a 5.8 x 7.6 x 4.3 m live room and three iso booths ([Kingsize](https://www.kingsizesoundlabs.com/studio-a)).
- **Hyde Street Studio A** (San Francisco): a 7.9 x 5.8 m live room and two iso rooms ([Hyde Street](https://hydestreet.com/studio-a.html)).
- A rock and metal room profiled by Mix: 6.7 x 4.3 m with a 3.7 m ceiling ([Mix search result, Class of 2024/2025 profiles](https://www.mixonline.com/recording/mixs-recording-studio-class-of-2024-part-4)).
- Assessment: rooms this small seat 4 to 5 players at most.

### 1.2 Room by room

Each line is a fact with its source unless it is marked otherwise.

**Abbey Road Studio Two (London)**
- Size: 60 x 40 x 23 ft, about 18.3 x 12.2 x 7.0 m ([IOA technical history, PDF](https://www.ioa.org.uk/system/files/publications/PC%20DIX%20ABBEY%20ROAD%20RECORDING%20STUDIOS.pdf)). A hire listing gives a 7.3 m ceiling ([Hire Space](https://hirespace.com/Spaces/London/164343/Abbey-Road-Studios/Studio-Two/Events)).
- Ceiling: it keeps its decorative plaster ceiling ([Historic England](https://HistoricEngland.org.uk/listing/the-list/list-entry/1393688)).
- Control room: at mezzanine level, reached by wooden stairs ([Historic England](https://HistoricEngland.org.uk/listing/the-list/list-entry/1393688)) running "along a side wall" ([PS Audio Copper](https://www.psaudio.com/blogs/copper/inside-an-audio-legend-abbey-road-studios)).
- Treatment: large hanging drapes deaden the sound, and swing-out screens divide the space ([PS Audio Copper](https://www.psaudio.com/blogs/copper/inside-an-audio-legend-abbey-road-studios)).
- Booths: "modern isolation booths" ([Abbey Road](https://www.abbeyroad.com/studio/studio-two)).
- "The live room itself hasn't changed since it opened" (staff quote, [MusicRadar](https://www.musicradar.com/news/guitars/in-pictures-abbey-road-studio-two-403975)).
- Not in text: floor, lighting, cue system, colours.

**Electric Lady Studios, Studio A (New York)**
- Size: live room 35 x 38 ft (10.7 x 11.6 m); control room 16 x 26 ft ([Electric Lady](https://electricladystudios.com/studio-a/)). An 18 ft (5.5 m) ceiling appears only in a secondary listing ([Unity Asset Store publisher page](https://assetstore.unity.com/publishers/2175); low confidence).
- Shape and materials: a curved room under a "twisted propeller" ceiling of thin air-entrained plaster over a frame, which works as a bass absorber. The floor is wooden and deliberately not parallel to the ceiling ([Berklee interview with John Storyk](https://www.berklee.edu/berklee-now/news/lessons-from-electric-lady-studios-plus-seven-tips-on-building-your-own)).
- Lighting: Hendrix wanted lights that could change colour (same source).
- Contents: "an impressive collection of vintage microphones, instruments, and amplifiers" ([Electric Lady](https://electricladystudios.com/studio-a/)).
- Not in text: walls, booths, the window, cue system.

**Sound City Studio A (Van Nuys) / Studio 606**
- A live area of 185 m², "reportedly remained untouched for decades", "famed for its drum sounds" ([Sound On Sound](https://www.soundonsound.com/music-business/fairfax-recording-california)). The room was acoustically untouched since 1969 ([HiFi News](https://www.hifinews.com/content/sound-city-studios)).
- Drum placement: drums against the back wall with open floor in front, or in "the wood corner beside the control room window" ([zZounds blog](https://blog.zzounds.com/?p=37844)).
- The Neve 8028 console went to Grohl's Studio 606 ([Sound On Sound](https://www.soundonsound.com/music-business/fairfax-recording-california)). I found no reliable description of 606's live room.
- Assessment: "drums at the back, open floor in front" is the composition our camera uses.

**Blackbird Studio C (Nashville)**
- 138,646 pieces of wood on the walls, no two the same length, cut from 1,732 sheets of MDF ([Mix](https://www.mixonline.com/recording/studio-showcase-blackbird-studio-nashville)).
- Diffusors on the walls and the ceiling ([EurekAlert image](https://www.eurekalert.org/multimedia/966766)).
- Now a 9.1.6 Atmos mix room ([ProSoundWeb](https://www.prosoundweb.com/nashvilles-blackbird-studio-adds-dolby-atmos/)).

**EastWest Studios (Hollywood)**
- Studio 1: "cream-coloured floor and walls", Bill Putnam's early-'60s design.
- Studio 2: "distinctive wood-panelled walls".
- Studio 3: a 40 m² room that held up to 15 players.
- All three from [Sound On Sound](https://www.soundonsound.com/music-business/eastwest-studios-los-angeles).

**Sunset Sound (Hollywood)**
- A former car repair garage with non-parallel walls, ceiling and floor; "wooden (and their distinctive faux wood!) surfaces"; "a natural '70s kind of tone" ([Sound On Sound](https://www.soundonsound.com/music-business/sunset-sound-los-angeles)).
- A Sunset page lists a 35 x 45 x 23 ft live room with the Neve 8068/8088 console, which matches Studio 2. Search result only; the page did not name the studio.

**RAK Studios, Studio 1 (London)**
- "Up to 35 musicians", "a plentiful supply of natural light" ([RAK](https://rakstudios.co.uk/studios/studio-1)).
- Eight Aviom 320A personal mixers (same page).

**Real World Studios, Big Room (Box, UK)**
- About 2,000 sq ft, an "all-in-one live room and control room", in a glass extension with "giant windows" ([Real World](https://realworldstudios.com/studios/big-room/)).
- 13 acoustic screens, two isolation booths, nine Livemix foldback units (same page).

**Rockfield Studios (Monmouth, Wales)**
- Coach House: a 150 m² live area with "stone walls and wooden ceiling" and several booths ([Sound On Sound](https://www.soundonsound.com/music-business/rockfield-studios-wales)).
- Quadrangle: about 170 m², with booths for amps and drum kits (same source).
- Mix describes a large carpeted live room and gives 28 x 19 ft and 26 x 14 ft rooms ([Mix](https://www.mixonline.com/recording/rockfield-studios-more-history-374215)). This conflicts with SOS; unverified.

**Sonic Ranch, Adobe Studio (Texas)**
- 30 x 28 x 16 ft (9.1 x 8.5 x 4.9 m), a vaulted wooden ceiling in a 100-year-old adobe ([Wikipedia](https://en.wikipedia.org/wiki/Sonic_Ranch); [Sonic Ranch](https://www.sonicranch.com/adobe-studio)).
- A diffusion wall; tweed amps and a Leslie kept in the room ([Sonic Ranch](https://www.sonicranch.com/adobe-studio)).

**Ardent Studios, Studio A (Memphis)**: the runner-up
- 25'6" x 39'5" (7.8 x 12.0 m), ceiling 18'5" (5.6 m) ([Ardent](https://ardentstudios.com/the-studios/studio-a/)).
- "Three large isolation booths", "tiger maple and mahogany woodwork", "Frank Lloyd Wright-inspired" lighting (same page).
- "Me More" 12-channel cue stations (same page).
- A Mix caption mentions two booths, not three (search result; the article now returns 404).

**Sound Emporium, Studio A (Nashville)**: the chosen model
- "32' x 45' recording space" (9.75 x 13.7 m) with "20' ceilings" (6.1 m) ([Sound Emporium](https://soundemporiumstudios.com/studio-a)).
- Three booths, including "our famous drum room" and a new "fiddle room"; Mytek Private Q cue boxes; a separate live reverb chamber (same page).
- "The original parquet floor" ([Mix](https://www.mixonline.com/recording/studio-showcase-the-legacy-of-sound-emporium)).
- Two storeys high with a wood floor ([WNYC Studio 360](https://wnyc.org/story/rca-studio-a-the-room-your-favorite-song-came-from/), via search summary).
- Wikipedia gives 35 x 45 ft with a 22 ft ceiling; I use the studio's own figure.
- Live-room treatment upgraded in 2014 ([Sound Emporium history](https://www.soundemporiumstudios.com/history)).
- Not in text: walls, ceiling detail, lighting, window placement.

**Also useful: Electrical Audio Studio A (Chicago)**
- Three rooms of different liveness. "Kentucky", a "bright, reflective medium-ambience room", is most often used for drums.
- "Headphone mixers provide independent unique mixes for each musician without any attention from the engineer" ([Electrical Audio](https://www.electricalaudio.com/studio-a)).

### 1.3 What the rooms have in common

**Facts**
- **A personal cue mixer for each player** is standard: Aviom (RAK), Me More (Ardent), Private Q (Sound Emporium), Hearback (Kingsize), Livemix (Real World), and per-musician mixers at Electrical Audio.
- **Booths off the main room**, often one meant for drums (Sound Emporium, Rockfield Quadrangle, Electrical Audio).
- **Movable screens and gobos**: Abbey Road, Real World's 13 screens, and the Mix profiles of Wallbanger and Trilix ([Mix](https://www.mixonline.com/recording/mixs-recording-studio-class-of-2024-part-4)).
- **Wood dominates**: floors (Electric Lady; Sound Emporium's parquet), surfaces (Sunset), panelling (EastWest 2, Ardent), diffusion (Blackbird C, Sonic Ranch).
- **Clouds and slats in newer rooms**: "new ceiling clouds", a "wood slat bass trap", a fabric-covered cloud with cove lighting ([Mix](https://www.mixonline.com/recording/mixs-recording-studio-class-of-2024-part-4)). Builders hang a cloud over the drums (users report, [Gearspace](https://gearspace.com/threads/drum-cloud-size.363256/)).

**Assessment**
- A room reads as a studio, not a rehearsal space, because of the glass, the heavy booth doors, the treatment, and the stands and cables in use. Expensive gear matters less.
- The famous rooms are too large or defined by one signature feature. The mid-size wood rooms share one look, and that look is the "generic studio".

---

## 2. The pick

### 2.1 Scored against the criteria (assessment)

| Criterion | **Sound Emporium A** | Ardent A | Rockfield Coach House | Abbey Road 2 | Electric Lady A |
|---|---|---|---|---|---|
| Holds the plan's 14 stations with 0.4 m gaps, all inside a 52° safe frame from one raised camera | **Yes** (section 4.3) | No: about 10 fit across its 7.8 m width | Yes, roomy; small bands look sparse | Yes, but a trio looks lost | Probably; curved walls complicate it |
| Reads instantly as "a band recording studio" | **High** | High | High, but also "barn" | High, but "orchestra hall" | High, but "that famous room" |
| Buildable by script from CC0 | **Easiest**: box room, parquet, slats, panels | Easiest | Good; stone corners take work | Easy shell, fiddly ceiling | Hard |
| Fits 16:10 to 16:9 with the gear low in the frame | **Good**: seen down its length, the floor fills the frame and the back wall closes it | Good | Fair: busy stone behind the gear | Poor: mostly wall | Fair |
| Generic, not a copy of one recognisable room | **Yes** | Yes | Yes | No | No |

### 2.2 Choice

**Model: Sound Emporium Studio A.** Its footprint is the first in the survey that passes the plan's capacity test. Its parquet, height and booths, with its family's wood and lamps, are the strongest "real studio" signal for the least modelling.

- **Runner-up: Ardent Studio A.** Same character, 1.95 m narrower. Choose it if the station count drops to about 10. Its "maple and mahogany" and "Frank Lloyd Wright-inspired lighting" also inform the dressing below.
- **Alternative character: Rockfield's Coach House.** Stone and timber, for an owner who wants character over polish.

**Licence and naming.**
- We use public facts: dimensions, materials described in words, booth counts.
- We copy no photograph, signage, logo, art or fixture design.
- The app never names the room after a real studio.
- Lamps are our own geometric designs. Frank Lloyd Wright's name and designs are protected by his foundation and are not used.

---

## 3. What this challenges

- **Real rooms confirm fixed stations.** Every room has places: a riser, a drum corner, an amp wall, booths. The survey backs the plan's station model.
- **The view comes from the end of the room, not the side.** With at most 52° across the safe frame, a wide room seen across its long side needs the camera 9 to 10 m back, and the gear comes out small. Looking down the length of a 9.75 m-wide room keeps the camera about 8 m from the middle of the band.
- **A raised camera is real.** Abbey Road Two's control room sits up a staircase, overlooking the floor (1.2). Our camera at 3.8 m is "the producer's window, one floor up". That raised view is what lets back-row gear show over front-row gear.
- **The ceiling is mostly out of frame.** From 3.8 m, tilted 19°, the master's top edge is only 5° above level. The clouds show as thin undersides in wide windows. The room reads as a studio through its walls, floor, gear and booth, not its ceiling. If the owner wants more ceiling, the cost is a higher camera, which means more tilt and more floor near the bottom of the frame.
- **The booth window must stay clear of tall things in front of it.** This shapes the plan (4.4).
- **Rules from `Design/03-stage.md` superseded by the plan.** The marker lane over the floor and the room picture moving up both go: the plan puts markers under the picture (plan 3.5 and 4.3). Section 4.2 depends on that.
- **Glowing things must be backed by the engine.** The recording light, cue-mixer LEDs and console glow are rendered off, or as on/off patches the engine backs (plan 2.5 step 2).

---

## 4. Design brief for the Blender build

**Coordinates**
- Metres and degrees.
- Origin: the floor at the centre of the control-room glass wall's inner face.
- +X to the camera's right, +Y into the room, +Z up.
- Yaw 0 means the item's front faces −Y, toward the camera.
- Footprints are W (along X) x D (along Y) x H, centred on the spot point.

### 4.1 Room

| Part | Value |
|---|---|
| Live room, inside the structure | **9.75 W x 13.70 D x 6.10 H**: X −4.875 to +4.875, Y 0 to 13.70 |
| Treatment depth on all walls | 0.15. Usable floor X ±4.72, Y 0.15 to 13.55 |
| Control-room wall (Y = 0) | A window across X −3.0 to +3.0, Z 2.2 to 4.6: the raised control room's glass. **Hidden from camera rays**; it still bounces light and shows in reflections. Model the control room behind it as a box: Y −6.0 to 0, floor at Z 2.2, with a console and two screens |
| Floor toward the camera | Model the floor through to Y = −1.0, under the glass line. The master's bottom edge meets the floor at about Y = 0 |
| Vocal booth (behind the back wall, right) | Booth interior X 1.6 to 4.4, Y 13.80 to 16.20, height 3.0. Window in the back wall at X 1.9 to 3.4, sill Z 1.10, head Z 2.10, double glass |
| Booth door | Solid wood with a small window, at X 3.6 to 4.2 in the back wall, beside the window. The right corner trap is narrower (0.45 m faces) to leave room for it |
| Back wall, left to right | Corner trap (0.6) · QRD diffuser X −1.30 to 1.70 · booth window X 1.9 to 3.4 · booth door X 3.6 to 4.2 · corner trap (0.45) |
| Second booth door (an iso booth, dressing only) | Left wall, Y 11.8 to 12.7: a heavy door with a small dark window. "There is more studio than you see" |
| Drum riser | 2.44 W x 2.00 D x 0.20 H, centre (0.40, 10.30): X −0.82 to 1.62, Y 9.30 to 11.30 |
| Ceiling clouds | Bottom at Z 4.60 (raised, so they are not seen edge-on from a 3.8 m camera) |
| Pendants and anything hung | Bottom at Z 3.10 or higher. That keeps them above the safe frame for everything beyond 6 m of the camera |

### 4.2 Camera

| `room.json` field | Value | Note |
|---|---|---|
| position | **(0.0, −4.0, 3.8)** | 4.0 m behind the glass, eye 3.8 m above the live-room floor: a mezzanine control room |
| rotation (Blender XYZ Euler) | **(70.8, 0.0, 0.0)** | 19.2° below level |
| lens | **24 mm** | |
| sensor | **36 mm, fit Horizontal** | |
| master | **6000 x 3600** | 73.7° wide, 48.5° high |
| safe frame | **[1080, 864, 3840, 2160]** (the plan's start split: 864 above, 576 below) | **51.3° wide** (requirement: 52° or less); 13.2° above and 17.0° below the view axis |
| depth of field | none | Per the plan (2.2); any softness is a grade applied equally to every layer |
| clip | 0.1 to 60 | |

**What the safe frame covers.** These are calculated values; the block-out render verifies them.
- Near edge: the floor at **Y ≈ 1.2**.
- Far edge, the tallest thing the safe frame shows at each depth (`h_max ≈ 3.8 − 0.106 × (Y + 4)`):

| Y | 6 | 8 | 10 | 11.2 | 12 | 13.55 (back wall) | 14.9 (booth mic) |
|---|---|---|---|---|---|---|---|
| h_max (m) | 2.74 | 2.53 | 2.32 | 2.19 | 2.11 | 1.95 | 1.80 |

- Half-width on the floor (`±0.48 × (0.944 × (Y + 4) + 1.25)`):

| Y | 1.2 | 2.0 | 3.0 | 4.0 | 5.0 | ≥ 5.1 |
|---|---|---|---|---|---|---|
| X ± | 2.96 | 3.32 | 3.77 | 4.23 | 4.68 | the whole floor (±4.72) |

- Master margins: the floor down to Y ≈ 0 below the safe frame. The side walls from Y ≈ 1.3 at the sides. Above: the walls up to about 4.8 m at mid-room and 5.3 m at the back wall, and the undersides of the clouds.

**Scale on screen** (assessment, from the projection): a guitar on a stand at the front stations is about 480 px tall in the master. That is about 140 pt on a 1440 x 900 window with Player settings open. The riser kit is about 540 px wide.

### 4.3 Floor plan

Seen from above, back wall at the top, camera below. Roughly to scale; the table is authoritative.

```
 Y                X: -4.7          -2           0           2          4.7
16.2                                            +-----VOCAL BOOTH------+
14.9                                            |   v4 mic (1.55 m)    |
13.7  ===TRAP=======QRD DIFFUSER (behind riser)=======[ window ][door]=TRAP===
12.0                                                       s6.amp
11.3  [===d2 kit===] |gobo|  [=======d1 riser=====]   s6.A     s6.B
10.4   rug                 d1.mic  kit on rug          s6.mic
 9.0       room mic->  d2.mic   o
 8.5  s1.amp                                                    s2.amp
 7.8  s1.A    s1.B   [=k2 keys=]  [=k1 keys=]         s2.A          s2.B
 7.2    s1.mic          k2.mic       k1.mic                s2.mic
 5.8                        s5.amp
 5.0  lamp             s5.A          s5.B
 4.5       s3.amp           s5.mic                  s4.amp
 3.7   s3.A     s3.B                            s4.A     s4.B
 3.3      s3.mic          v1      v2                s4.mic
 2.2                   v3
 1.2  - - - - - - - - - - - near edge of the safe frame - - - - - - - - - - -
 0.0  ======== control-room glass (hidden from camera), raised control room ========
-4.0                              CAMERA, 3.8 m up, 19.2° down
```

**Footprints by spot kind** (the largest item each spot must take; the plan's `footprint`):

| Kind | W x D x H | Notes |
|---|---|---|
| `kit` | 2.00 x 1.70 x 1.95, plus 0.20 when on the riser | Shells, cymbals, hardware, throne, and the kick and snare mics. Overheads are room dressing (4.5) |
| `keys` | 1.45 x 0.55 x 1.05 | Keyboard on an X stand, sustain pedal, stool tucked under |
| `stand` | 0.45 x 0.45 x 1.15 | A guitar or bass on its stand |
| `amp` | 0.80 x 0.45 x 1.40 | The largest rig (head on cab) |
| `mic` | 0.55 x 0.55 x 1.80 | Boom stand. **The boom swings to the side (±60°), not over the amp** |

**Stations and spots.** Points are (X, Y); Z is 0 unless given; yaw is 0 unless given.

| Station | Spots |
|---|---|
| **d1** drum, the riser | `d1.kit` (0.40, 10.30), Z 0.20 · `d1.mic` (−1.35, 10.30), boom over the hi-hat side |
| **d2** drum, on the floor | `d2.kit` (−3.45, 10.50), on its own rug 2.4 x 2.2 · `d2.mic` (−2.00, 8.90), boom swung back toward the kit |
| **k1** keys | `k1.keys` (0.90, 7.70) · `k1.mic` (0.90, 6.75) |
| **k2** keys | `k2.keys` (−1.00, 7.90) · `k2.mic` (−1.00, 6.95) |
| **s1** stringed, left wall | `s1.amp` (−3.40, 8.50) · `s1.standA` (−4.45, 7.80) · `s1.standB` (−2.35, 7.80) · `s1.mic` (−3.40, 7.25) |
| **s2** stringed, right wall | `s2.amp` (3.40, 8.60) · `s2.standA` (2.35, 7.90) · `s2.standB` (4.45, 7.90) · `s2.mic` (3.40, 7.35) |
| **s3** stringed, front left | `s3.amp` (−2.40, 4.40) · `s3.standA` (−3.45, 3.70) · `s3.standB` (−1.35, 3.70) · `s3.mic` (−2.40, 3.15) |
| **s4** stringed, front right | `s4.amp` (2.50, 4.60) · `s4.standA` (1.45, 3.90) · `s4.standB` (3.55, 3.90) · `s4.mic` (2.50, 3.35) |
| **s5** stringed, centre | `s5.amp` (0.00, 5.75) · `s5.standA` (−1.05, 5.05) · `s5.standB` (1.05, 5.05) · `s5.mic` (0.00, 4.50) |
| **s6** stringed, beside the riser | `s6.amp` (3.40, 11.60) · `s6.standA` (2.35, 10.90) · `s6.standB` (4.45, 10.90) · `s6.mic` (3.40, 10.35) |
| **v1** vocal | `v1.mic` (−0.45, 3.50) |
| **v2** vocal | `v2.mic` (0.55, 3.30) |
| **v3** vocal | `v3.mic` (−1.00, 2.20) |
| **v4** vocal, the booth | `v4.mic` (2.75, 14.90), mic height 1.55 (the top of the pop filter at 1.65) |

That is 14 stations and 36 spots, as the plan requires. Every stringed station follows one pattern: the amp at the back, stand A 1.05 m to its left and 0.70 m forward, stand B the same to its right, and the mic 1.25 m forward of the amp.

**Preference orders** (`stage.json` `prefer`):

| Instrument | Order | Why |
|---|---|---|
| drums | d1, d2 | The riser first |
| keys | k1, k2 | k1 sits more to the centre |
| guitar | s3, s4, s1, s2, s5, s6 | Two guitarists frame the front corners and leave the centre open toward the riser. Then the side walls, then the centre, then beside the riser |
| bass | s6, s2, s1, s4, s3, s5 | Beside the riser first (plan 1.3), then the side walls |
| vocals | v1, v2, v3, v4 | Front centre first; the booth last (it is for an isolated singer) |

A four-piece (drums, guitar, bass, singer) lands at d1, s3, s6 and v1: a balanced picture, with the kit centred.

**Checked by hand, with box approximations:**
- **Gaps.** Every pair of footprints is at least 0.40 m apart. The closest pairs are s1.standB to k2.keys, k1.keys to s2.standA, and the s5 stands to v1 and v2.
- **Safe frame.** Every footprint lies inside it.
  - Tightest at the sides: s1.standA and s2.standB, 5 cm inside the walls; s3.standA and s4.standB inside the near width.
  - Tightest at the top: d1.kit (2.15 against 2.20) and v4.mic (1.65 against 1.80).
- **Visibility.** Every largest item is at least about 70% visible with its neighbours full. Tightest pairs:
  - d2.kit behind s1.amp: about 23% hidden, the kick and lower shells only.
  - d1.mic behind k2.keys: about 23%, its base.
  - d1.kit behind k1.keys: about 8%.
- **Booth window.** Clear of everything except the top edge of s6.amp, which touches the sill line.

**Not checked by me:** real silhouettes, off-axis precision, and shadow overlap between neighbours. The plan's depth and visibility checks (plan 2.4) are the real test. If one fails, move the station along X first; the floor has spare width from Y 5 back.

### 4.4 The booth window

The plan ships v4's microphone as an opaque patch, so nothing may stand in front of the window. The window's column on the floor, at depth Y, is X between `1.9 × (Y+4)/17.55` and `3.4 × (Y+4)/17.55`. The checks were made with 3.6 as the right edge, so the 3.4 window has margin. Inside that column, an item overlaps the window if it is taller than `3.8 − 0.154 × (Y + 4)` m:

| Item | Must stay out of the column from |
|---|---|
| Kits (2.15 m) | Y ≥ 6 |
| Mics (1.8 m) | Y ≥ 9 |
| Amps (1.4 m) | Y ≥ 11.9 |

The layout keeps to this. Any later move must keep to it too.

### 4.5 Fixed things in front of gear (the plan's "foreground" list)

| Object | Where | In front of | Script action |
|---|---|---|---|
| Booth window frame and both panes | Back wall, X 1.9 to 3.4 | v4.mic | Rendered with the patch (plan 2.4) |
| Overhead pair on two boom stands, mics at about 2.3 m over the cymbals | Stands at the riser's front corners, (−0.70, 9.45) and (1.50, 9.45), on the riser | d1.kit | Holdout in d1.kit's layers |
| Overhead pair, the same | At d2's front corners, (−4.30, 9.75) and (−2.60, 9.75) | d2.kit | Holdout in d2.kit's layers |
| Room mic on a tall thin stand, 2.2 m | (−0.70, 9.00) | d1.kit (its left edge) | Holdout |
| Cue mixer on a short stand (a 0.25 x 0.15 box at 1.2 m), one per station | Stringed: amp + (0.70, +0.25) · keys: keys + (0.95, +0.15) · d1: on the riser's back-right corner (1.45, 11.15) · d2: (−4.55, 9.60) · v1 to v3: one shared stand at (0.05, 2.70) | Whatever stands behind it in its column; the script finds out | Holdout where it overlaps a spot; list each in `room.json` |

**Not foreground**, by placement:
- The gobo stands at (−2.05, 10.6 to 11.8), running front to back, edge-on between d2 and the riser. It covers no spot.
- Pendants hang at 3.10 m or higher, above the safe frame.
- The floor lamp at (−4.50, 5.60) has nothing behind it in its column.
- Cables, stage boxes and rugs lie on the floor. They pass under items or in front of their bases, which sit lower in the picture, so they never cover an item.

**Rule for any later dressing:** nothing taller than 0.3 m may stand in a spot's column between it and the camera unless it is added to this list.

### 4.6 Materials per surface (all CC0)

**Licences.**
- Poly Haven: CC0, commercial use and redistribution allowed, no credit needed ([Poly Haven licence](https://polyhaven.com/license)).
- ambientCG: CC0 1.0 ([ambientCG licence](https://docs.ambientcg.com/license/)).
- The slugs below are from their APIs ([Poly Haven textures](https://api.polyhaven.com/assets?type=textures&categories=wood); [ambientCG](https://ambientcg.com/api/v2/full_json?type=Material&q=acoustic&limit=50)). Choose by look; nothing has been downloaded.

| Surface | Look | CC0 starting point | Notes |
|---|---|---|---|
| Floor | **Parquet** (the model room's floor), honey oak, satin, worn in the walkways | Poly Haven `rectangular_parquet`, `herringbone_parquet`; plank fallback `oak_wood_planks` | A wear map; darker and scuffed under the throne and in front of the amps |
| Rugs (riser, d2, under s6 and k1) | Worn, patterned | The Met's CC0 rug photographs via Wikimedia Commons, already used (plan 2.9); ambientCG `Carpet001` to `Carpet004`, `Fabric045` | Bevelled edge and a slight curl; one rug a little off-square |
| Riser sides | Stained wood fascia with a black kick strip | Poly Haven `sapele_veneer` or `dark_wood` | |
| Dado, Z 0 to 1.0 | Mahogany-tone panelling | `sapele_veneer`, `dark_paneled_wood` | |
| Slats, Z 1.0 to 3.2 | Maple-tone slats over black cloth | `fine_grained_wood`, `ash_veneer`, `oak_veneer_01` to `_05` (no CC0 maple found; warm-tinted ash reads as maple) | Real geometry (4.7) |
| Fabric panels and traps | Oatmeal and charcoal cloth | Poly Haven `rough_linen`, `hessian_230`, `poly_wool_herringbone`; ambientCG `Fabric022` to `Fabric029` | Desaturate; soft bevelled edges |
| Upper walls, Z 4.4 and up; ceiling deck | Off-white plaster | ambientCG `Plaster001` to `Plaster007`, `PaintedPlaster016` / `017` | Mostly in the margin; keep it dim |
| Clouds | Charcoal fabric | As the panels | |
| QRD diffuser | Birch or maple-like wood | Poly Haven `plywood`, `ash_veneer` | |
| Glass (booth, control room) | Clear float glass, two panes | Principled: Transmission 1, IOR 1.5, Roughness 0.02, a faint smudge map | |
| Doors | Heavy solid wood, rubber seals, lever handle | `sapele_veneer` | |
| Stands, metal | Black powder coat, chrome | Plain Principled | |
| Runner-up or alternative only | Stone and timber | Poly Haven `stone_brick_wall_001`, `large_sandstone_blocks_01`, `roof_planks`, `old_planks_02` | If the owner picks the Coach House character |

### 4.7 Acoustic treatment to model (our own generic designs)

- **QRD diffuser** on the back wall behind the riser: X −1.30 to 1.70, Z 0.9 to 3.3, 0.20 deep. Wells follow n² mod 13; fins 15 mm. Only its lower part is inside the safe frame; the rest shows in the top margin. It still reads at once as "studio".
- **Slat walls** on both side walls, Z 1.0 to 3.2: slats 45 mm wide, 18 mm deep, 15 mm apart, over black fabric. Vary each slat's tint by about ±4%.
- **Broadband panels**, 1.2 x 0.6 x 0.10, Z 3.2 to 4.4 on the side walls, alternating oatmeal and charcoal. One is hung 1 cm off level.
- **Corner traps** in both back corners, floor to 4.4 m: 0.6 m faces on the left, 0.45 m on the right (beside the booth door).
- **Clouds**: three, 2.4 x 1.2 x 0.10, bottom Z 4.60, hung on thin visible cables. One is over the riser, at (0.40, 10.3); the others are over (0, 6.5) and (0, 3.5).
- **Gobos**: 1.2 W x 1.8 H x 0.10 D on casters, fabric on one face and wood on the other.
  - One between d2 and the riser (4.5).
  - One folded against the right wall at (4.55, 5.8), unused, in the margin.
  - A third with a 0.5 m window, parked by the left-wall booth door at (−4.50, 12.2).
- **Drape**: a heavy charcoal curtain on a ceiling track along the right wall, Y 9 to 13. It softens the room and adds vertical folds.

### 4.8 Lighting

**Blender 3.6 facts that bear on this**
- No light linking; it came in 4.0 ([Blender 4.0 Cycles notes](https://wiki.blender.org/release_notes/4.0/cycles/)). The plan does not want it: every layer must be lit exactly as the plate is.
- Light Groups can balance the practicals against the fill in the compositor ([manual](https://docs.blender.org/manual/en/4.4/render/layers/passes.html); in 3.x since 3.2 as I know it; verify in 3.6).
- Colour management is Filmic (plan 2.12).

**Fill: soft and low-frequency**, so composited gear matches the plate (A.3).

| Light | Where | Colour | Role |
|---|---|---|---|
| Cloud fill | One large area light above each cloud, pointing down | 4000 K | The main soft light, even over all stations, falling off toward the walls |
| Wall wash | Linear area lights along the tops of the slat walls (Z 3.2), pointing down | 3500 K | Grazes the slats and the diffuser |
| Window fill | An area light the size of the control-room window, at the glass, low | 5000 K | Light "from the control room" on the fronts of the gear facing the camera |

**Practicals: warm and visible**, our own geometric wood-and-amber-glass designs.

| Light | Where | Colour |
|---|---|---|
| Four wall sconces | On the side walls at Z 2.3, at Y 6.5 and 10.0 on each side: in the safe frame, the visible warm sources | 2700 K |
| Three linear pendants | Bottom at Z 3.10 or higher, over Y 5, 8 and 11; seen in the top margin | 2400 to 2700 K |
| Floor lamp | (−4.50, 5.60) | 2700 K |
| Clip lamp | On s2's amp side wall bracket, never on an item | 2700 K |
| Booth pendant | Inside the booth, a little brighter than the room, so the window glows | 2700 K |

**Engine-backed states**
- A "RECORDING" box over the booth door, in plain lettering of our own, rendered **off** in the plate. An **on** patch (the emission and its glow on the wall) is switched by the engine (plan 2.5 step 2).
- The cue-mixer LEDs are off in the plate.

**Finish**
- Filmic, Medium High Contrast; exposure set so the riser rug sits at mid-grey.
- Light Fog Glow on the practicals, vignette about 15%, grain about 2%.
- One grade over plate and layers alike: warm mids, slightly cool shadows.

**Render settings**
- Cycles, 1024 to 2048 samples, OpenImageDenoise.
- Clamp indirect at 10; caustics off.

### 4.9 Set dressing that sells "real"

**At every station** (fixed dressing, so present even when empty, as in a real room)
- The cue mixer on its stand (4.5): our own generic box with 16 small knobs, a small screen and LEDs off. No brand.
- Closed-back headphones hung on its hook.

**Belonging to items** (rendered with the item, so they change with it)
- A short-stand mic at each amp's grille.
- The kick and snare mics.
- The pedalboard at each stand spot.
- A DI box on bass rigs.

**Cables** (room plate; the biggest "session, not showroom" cue)
- XLRs from every station run along the floor toward **two floor stage boxes** at (−1.8, 0.6) and (1.8, 0.6), just below the safe frame.
- Snakes run from the boxes under the glass wall.
- Bezier curves with a small bevel, lying flat with gentle S-bends, a few crossings, gaffer tape on two of them, and slack coiled by the boxes.

**Walls**
- A tie-line panel (rows of XLR sockets) on the left wall at Z 1.2, Y 6.0.
- A plain wall clock.
- A plain fire-exit sign over the left-wall booth door.
- One fire extinguisher on a bracket.

**Wear and life**, placed only where 4.5's rule allows:
- An open guitar case against the left wall at Y 9.6.
- A gig bag by the right wall at Y 5.6.
- A coffee mug and a water bottle on the tie-line panel's shelf.
- Spike tape at the riser's front edge.
- A setlist taped to the floor at (−0.2, 2.9).
- Scuffs under both throne positions.
- A jacket over a spare stool at (4.40, 12.9).

**Control room** (behind the hidden glass)
- A console with lit meter strips, two screens and a desk lamp.
- It is never seen directly. It shows faintly in the booth glass and the booth door's window: the glimpse of the console, true to where the camera stands.

**Never in the scene:** people; logos; real albums, posters or gold records; branded drum heads.

### 4.10 Avoid looking like a showroom

- **Nothing perfectly aligned.** Stations keep yaw 0 for the first proof; afterwards, turn each up to ±12° toward the riser if the gap check still passes. Stand heights vary, gobos are not parallel, one panel is off level, rugs sit off-square.
- **No pristine surfaces.** Floor wear, a scuffed riser edge, slight variation in panel tone.
- **Uneven light.** One sconce dimmer than the others; the booth warmer than the room.
- **No symmetry.** The second kit is on the left and the booth on the right; s4 sits 0.2 m deeper than s3; the clouds and pendants are not mirrored.
- **Moderate saturation.** Colour comes from the woods, the amber lamps and the gear. The walls are oatmeal and charcoal.
- **Real sizes.** Doors 0.9 x 2.1 m, throne about 0.55 m high, vocal booms 1.5 to 1.7 m.
- **No CGI tells.** Bevel every edge by 2 to 5 mm, no uniform roughness, no black shadows, no straight cables.

### 4.11 For `room.json`, in short

```
room:    width 9.75, depth 13.70, height 6.10, treatment 0.15, origin = floor at the glass, centre
camera:  position [0.0, -4.0, 3.8], rotation [70.8, 0.0, 0.0], lens 24, sensor 36 (horizontal)
         master [6000, 3600], safe [1080, 864, 3840, 2160], no depth of field
riser:   centre [0.40, 10.30], size [2.44, 2.00, 0.20]
booth:   window x [1.9, 3.4], z [1.10, 2.10] in the back wall; door x [3.6, 4.2]; interior x [1.6, 4.4], y [13.80, 16.20]
spots:   the table in 4.3; footprints by kind in 4.3; preference orders in 4.3
foreground: the table in 4.5
```

**First check:** build a grey block-out of the room and footprint boxes. Render it at 1500 x 900 with every spot at its largest size. Run the plan's depth and visibility checks before any materials are made.

---

## 5. Reference links for the modeller

These are links only; nothing has been downloaded. Look for character, proportion and material. Do not trace, project or reproduce any photo.

**The model and its family**
- Sound Emporium, Studio A (specs, gallery): https://soundemporiumstudios.com/studio-a
- Sound Emporium history: https://www.soundemporiumstudios.com/history
- Mix, the legacy of Sound Emporium: https://www.mixonline.com/recording/studio-showcase-the-legacy-of-sound-emporium
- Ardent Studios, Studio A (runner-up; gallery and floor plan): https://ardentstudios.com/the-studios/studio-a/
- EastWest studio file: https://www.soundonsound.com/music-business/eastwest-studios-los-angeles
- Sunset Sound studio file (Studio 2's live area): https://www.soundonsound.com/music-business/sunset-sound-los-angeles

**The raised control room**
- Historic England's listing of the Abbey Road studios: https://HistoricEngland.org.uk/listing/the-list/list-entry/1393688
- PS Audio Copper, inside Abbey Road: https://www.psaudio.com/blogs/copper/inside-an-audio-legend-abbey-road-studios

**Alternative character**
- Rockfield studio file: https://www.soundonsound.com/music-business/rockfield-studios-wales
- Rockfield's Coach House on Record Production: https://www.recordproduction.com/features/rockfield-studios-coach-house

**Details**
- Electrical Audio Studio A: https://www.electricalaudio.com/studio-a
- Real World Big Room: https://realworldstudios.com/studios/big-room/
- RAK Studio 1: https://rakstudios.co.uk/studios/studio-1
- Blackbird Studio C diffusion: https://www.eurekalert.org/multimedia/966766
- Kingsize Soundlabs: https://www.kingsizesoundlabs.com/studio-a
- Mix "Class of" profiles (clouds, slats, gobos, curtains): https://www.mixonline.com/recording/mixs-recording-studio-class-of-2024-part-4 and https://www.mixonline.com/recording/facilities/mixs-recording-studio-class-of-2025-part-2

**Assets and tools**
- Poly Haven: https://polyhaven.com (licence https://polyhaven.com/license)
- ambientCG: https://ambientcg.com (licence https://docs.ambientcg.com/license/)
- Blender manual, passes and light groups: https://docs.blender.org/manual/en/4.4/render/layers/passes.html (3.6 manual: https://docs.blender.org/manual/en/3.6/)

**Gap in free assets.** Poly Haven has no mic stands, headphones, cue mixers, stage boxes or rugs (its model list, checked 2026-12-08). The plan already has us model these by script (plan 2.9). Do not fill the gap with Sketchfab or BlenderKit models without checking each licence (plan 2.9's "never used" list).

---

## 6. Questions for the owner

1. **The model room**: Sound Emporium A's size and parquet (recommended; it fits 14 stations), Ardent A (cosier; about 10 stations), or Rockfield's stone and timber character?
2. **The raised view**: a camera at 3.8 m, as from a control room one floor up, shows the floor and back-row gear well but little ceiling. Acceptable?
3. **The glimpse of the console**: only as a reflection in the booth glass (recommended), or a direct view? A direct view needs a second camera-side window, which this camera cannot see.
4. **Cue mixers and overheads stay in place** at empty stations, as in a real room. Acceptable, or should an empty station be bare?
