# Competitive research

Earlier research (DAW conventions, live and monitor software, the UI audit) is in `Design/research/` and summarised in `Design/01-findings.md` and `docs/product-direction.md`. This file collects later research. Add to it rather than starting over.

Conventions: **Fact** lines carry a source link. **Assessment** lines are the researcher's judgment. "Users report" means forum or review comments, not vendor statements. Dates are given where something may have changed.

---

## A photoreal Stage: how others get the look, and how Live Room could (researched 2026-12-08)

**The ask (owner, 2026-12-08):** a Stage as photoreal as Superior Drummer 3: "a completely real feeling Live Room that a band would record in". Changing how players are added, or redoing the whole Stage, is allowed.

**Follow-up (2026-12-08):** a survey of 12 real studio live rooms, the room chosen as the model (Sound Emporium Studio A's size and character) and the Blender design brief (room, camera, 14 stations and 36 spots) are in `Design/research/studio-live-rooms.md`.

### A.0 Where today's Stage stands

These points come from reading the repo, not the web.
- The room (`Assets/room.jpg`) and every piece of gear are already **offline Blender Cycles renders** (`art/render.py`). The room uses CC0 Poly Haven textures. The instruments are Sketchfab models (`Assets/models/CREDITS.md`). So today's pipeline is a basic form of option (b) below.
- Each gear item is rendered **once**: as a cut-out with its own floor shadow, from one fixed elevation (`SPRITE_ELEVATION = 17°`, `SPRITE_PX_PER_M = 520`). The app then scales and places that one image anywhere on the floor (`render.py` docstring). **Assessment:** this is the main reason it reads as "stickers on a photo" (see `Design/build/stage3b/stage-8-players-1240.png`).
  - The perspective is the same wherever the item stands. A guitar at the far left is still seen from straight ahead.
  - The shadow does not fall on the rug or the floor actually under the item.
  - Nothing occludes anything else, apart from draw order.
  - The lighting on the item does not match where it stands in the room.
  - Items float on the floor with no contact darkening.
- The spec makes it worse on purpose. `Design/03-stage.md` section 2 tones the room down to about 42% saturation and 46% brightness and draws gear at 80%. The marker lane (4.3) covers the front of the floor. **Assessment:** both work against photorealism and would need to be revisited (flagged in A.7).
- Licences: two of the models are **non-commercial** (Rickenbacker 4001: CC-BY-NC-SA; black drum set: CC-BY-NC) (`Assets/models/CREDITS.md`). The others are CC-BY with varied quality. A hero-quality redo needs new models either way.
- Blender was not found in `/Applications` or `~/Applications` on this Mac (checked 2026-12-08). It has been used before, perhaps installed elsewhere or on another machine.

### A.1 How the drum and amp plugins get their look

| Product | How the picture is made | How it changes content | Can pieces move? |
|---|---|---|---|
| **Superior Drummer 3** (Toontrack) | No room. A kit display where "every kit piece [is] represented by its own photorealistic graphic" ([MusicRadar review](https://www.musicradar.com/reviews/toontrack-superior-drummer-3)). Custom graphics exist for the whole SDX back catalogue ([Sound On Sound](https://www.soundonsound.com/reviews/toontrack-superior-drummer-3)). Toontrack has not said whether these are photos or renders (searched; nothing published). A forum post quoting support says SD3 has "dynamic graphics" where EZdrummer 2 used static images, and EZX kits show "black kit piece color" in SD3 ([Toontrack forum](https://www.toontrack.com/forums/topic-tag/kit-graphics), user-quoted). **Assessment:** "dynamic" plus generic tinted shells suggests per-piece layers with colour and finish applied, which is far easier with renders than with photos. | Replace a piece in its slot: right-click > "Search for Instrument", or the search engine ([Toontrack forum, staff](https://www.toontrack.com/forums/topic/how-do-i-reassign-a-pad-to-trigger-a-different-superior-drum); [MusicRadar](https://www.musicradar.com/reviews/toontrack-superior-drummer-3)). Third-party and EZX pieces fall back to **generic** art: "generic black toms and silver snares" (user, Dec 2024, [forum](https://toontrack.com/forums/topic/request-to-improve-the-graphics-of-ezd3-and-ezx-kit-pieces-in-sd3)). | **No.** Users report an added fourth tom "can't be moved to where it would fit in the kit", and changing the piece behind the snare does not move the hi-hat ([forum search results](https://www.toontrack.com/forums/topic-tag/kit-graphics)). Extra pieces go to fixed "X-Drums" slots ([MusicRadar](https://www.musicradar.com/reviews/toontrack-superior-drummer-3)). |
| **EZdrummer 3** | A kit view showing the current pieces ([Unison](https://unison.audio/ezdrummer/)); fully resizable UI ([Sound On Sound](https://www.soundonsound.com/reviews/toontrack-ezdrummer-3)). Per support (quoted above), EZD2 used static images. | Mix and match pieces across rooms to build kits ([Sound On Sound](https://www.soundonsound.com/reviews/toontrack-ezdrummer-3)). Clicking a piece adds a track grid for it (same source). | Fixed slots (assessment from the reviews; not stated). |
| **Addictive Drums 2** (XLN) | Kit view with per-piece images. Kits have 18 slots, three of them freely assignable ([MusicRadar](https://www.musicradar.com/reviews/tech/xln-audio-addictive-drums-2-603856)). | Swap per slot ([Plugin Boutique](https://www.pluginboutique.com/products/8236-Addictive-Drums-2-Custom-Collection)). | Fixed slots. |
| **BFD3** | "Full colour mugshots" of each drum on a lean 2D layout ([MusicRadar](https://musicradar.com/reviews/drums/fxpansion-bfd3-590357)). | Right-click the kit view to build a kit. **Drag a drum onto an empty space** on the kit display to add it ([Sweetwater quickstart](https://www.sweetwater.com/sweetcare/articles/bfd3-quickstart-guide/)). | Free placement. Users call the UI slow and convoluted ([Plugin Boutique](https://www.pluginboutique.com/products/848-BFD-3-5)). |
| **Steven Slate Drums 5.5** | Kit view. Reviewers call the GUI "dated" ([StrongMocha](https://www.strongmocha.com/2022/05/16/steven-slate-drums-5-5-review/)). | Swap per slot. | Fixed. |
| **GetGood Drums** (Invasion and others) | Kontakt-based instruments ([GetGood](https://www.getgooddrums.com/collections/software/products/invasion)). I found no source on how their kit art is made. | Not verified. | Not verified. |
| **Logic Pro Drum Kit Designer** | "A 3D representation of the drum kit for the currently loaded patch" ([Apple](https://help.apple.com/logicpro-instruments/mac/10.1/en.lproj/lgsi825fc878.html)). | Click a drum: an **Exchange panel** opens beside it listing the alternatives. Kick and snare can be swapped in every kit; toms, cymbals and hi-hat only in Producer Kits ([Apple](https://help.apple.com/logicpro/mac/10.1/en.lproj/lgcp96710ee2.html)). | Fixed. |
| **Neural DSP** (Archetype, Tone King, Darkglass) | Photoreal amp faces. Their design process is not published (searched). The plugin-UI industry commonly models in Blender, Cinema 4D or Redshift and finishes in Figma ([Dribbble portfolios](https://dribbble.com/prfctwhitebrand/services); [HISE forum](https://forum.hise.audio/post/121959)). **Assessment:** the amps are almost certainly renders; clean, even lighting with no lens artefacts is the tell. | A fixed set of amps per plugin, each its own full picture. In the cab section, drag the mic icon within the cone area; the Position and Distance knobs follow ([Cory Wong manual](https://manuals.plus/m/132edabf945d495bfb96cc0fd753ee78ef2eceb97ce631517086dd2f313dbc1b); [Neural DSP tips](https://neuraldsp.com/getting-started/tips-for-using-your-plugin)). | Only the mic, inside a fixed region. |
| **AmpliTube 5** (IK) | A 3D cab room. Mic distance, off-axis angle and height are set on a grid with snap ([MusicTech](https://musictech.com/reviews/plug-ins/ik-multimedia-amplitube-5-review/); [Sound On Sound](https://www.soundonsound.com/reviews/ik-multimedia-amplitube-5)). | A rig view where you "drag components around" ([Guitar World](https://guitarworld.com/reviews/ik-multimedia-amplitube-5-review)). | Mics snap to a grid. |
| **BIAS FX 2** (Positive Grid) | A pedalboard view with enlarged amp and pedal images ([Sound On Sound](https://www.soundonsound.com/reviews/positive-grid-bias-fx-2-elite)). | Drag and drop ([same](https://www.soundonsound.com/reviews/positive-grid-bias-fx-2-elite)). | In a chain, not in space. |

**What the drum plugins have in common.** None of the photoreal drum plugins shows a room. Each shows **a fixed layout of slots against a plain dark ground**, with one image per piece. Photoreal art and free placement do not go together in this group. The one product with free placement (BFD3) is the one users call clunky. The cost of SD3's approach shows at its edges: content without bespoke art gets generic pieces (forum, above).

### A.2 Room views elsewhere in music software

| Product | What it shows | Relevance |
|---|---|---|
| **VSL MIR Pro 3D** | A venue screen with an overhead hall view and a **photo of the hall**. Instrument icons "can be positioned freely on the Venue's main stage area", plus fixed off-stage "HotSpots" ([VSL manual](https://www.vsl.co.at/manuals/mir-pro-3d/starting)). Up to 24 sources in the cheaper edition ([VSL](https://www.vsl.co.at/en/MIR_Pro_3D)). | The closest "instruments placed in a real room" model in pro audio. It is **diagrammatic** (icons on a plan), with the photo as reference, not composited. Its hybrid of free placement plus named hotspots is worth noting. |
| **Universal Audio LUNA** | No room. Its realism is the console: the mixer looks and feels like hardware ([MusicTech](https://musictech.com/reviews/digital-audio-workstations/universal-audio-luna/); [Mix](https://www.mixonline.com/technology/universal-audio-luna-real-world-review)). Macworld criticised tiny low-contrast text and a UI that does not scale ([Macworld](https://www.macworld.com/article/3519611/universal-audio-luna-review.html)). | Shows that the studio *feel* can come from the instruments and tools, not only from a picture. Its scaling complaint applies to any bitmap Stage. |
| **Studio One (now Fender Studio Pro) Show page** | Lists of **Players**, each tied to Console channels, with a setlist and patches; a Performance view with transport, setlist, patches, player status and meters ([Fender manual: Players](https://fenderstudiopromanual.fender.com/en/Content/Show_Topics/Show_Players.htm); [Performance](https://fenderstudiopromanual.fender.com/en/Content/Show_Topics/Show_Perform.htm)). | Not pictorial at all. It is the functional model Live Room's markers already follow. |
| **Logic Drummer** | Drummer "cards"; the kit art is in Drum Kit Designer (A.1) ([Apple](https://help.apple.com/logicpro-instruments/mac/10.1/en.lproj/lgsi825fc878.html)). | The swap-in-place Exchange panel is the pattern to borrow. |
| **Spitfire / Orchestral Tools** | Spitfire publishes a microphone and **placement diagram** for its orchestra ([Spitfire support](https://support.spitfireaudio.com/en/articles/11815972-recording-spitfire-symphony-orchestra-a-placement-diagram)). I found no photographic stage view in BBC SO or SINE. | Diagram, not scene. |
| **Native Instruments, UJAM** | Product-level instrument pictures. UJAM Virtual Drummer splits the UI into performance and sound halves ([UJAM manual](https://www.ujam.com/drummer/en/manual/)). I found no room scene. | None. |

**Assessment:** I found **no shipping DAW or plugin that shows a photoreal recording room with a variable band in it.** A photoreal live room would be new territory. That makes it distinctive, but there is no proven pattern to copy. The patterns below come from games and archviz.

### A.3 Game and archviz techniques that apply

- **Pre-rendered background plus composited objects, with matched cameras.** In one documented hobby engine, each background is rendered in Blender Cycles as a colour image plus a **linear depth image**. The game writes the depth into the depth buffer so 3D objects are hidden behind columns and benches. Cameras share coordinates, lens and near/far planes with Blender ([jmeiners.com](https://jmeiners.com/pre-rendered-backgrounds)).
- **Four passes, and light matched to the plate.** Pillars of Eternity pre-rendered **final, depth, normal and albedo** passes. Characters were lit by a key light matching the scene's sun plus a fill light. A low-resolution map of how much light reaches each point darkens characters in shadowed areas, and the dynamic shadow is tinted to the painted shadow colour ([Obsidian update #79](https://eternity.obsidian.net/news/update--79-graphics-and-rendering-)).
- **Low-frequency lighting.** Disco Elysium's developers relied on the light being "very low frequency and similar on and behind the objects and characters" ([ZA/UM devblog](https://discoelysium.com/devblog/2016/02/02/shedding-light)). **Assessment:** this is why soft, diffuse studio light is the right look. It forgives compositing.
- **Shadow catcher and holdout (VFX compositing).** Cycles can render an object together with its shadow on an invisible floor ("Shadow Catcher" under Visibility, with a transparent film). The background is multiplied by the Shadow Catcher pass, then the object is laid over it ([iRender guide, citing Blender release notes](https://irendering.net/blender-cycles-shadow-catcher-holdout-compositing/)). A Holdout shader punches zero-alpha holes so foreground geometry can cover a rendered object ([Blender manual](https://docs.blender.org/manual/en/2.93/render/shader_nodes/shader/holdout.html)). **Assessment:** this is exactly what makes a rendered guitar sit *on the rug* with the right shadow, instead of floating.
- **Contact shadows and ambient occlusion.** The dark line where an object meets the floor is the single biggest "it is really there" cue. A shadow-catcher pass rendered *in place* gets it for free; a shadow baked under a sprite cannot follow the floor (today's problem).
- **Camera matching to a photo.** fSpy recovers the camera from a still photo and imports it into Blender, with the photo as the camera background ([fSpy-Blender](https://github.com/stuffmatic/fSpy-Blender); [80.lv](https://80.lv/articles/improving-blender-workflows-with-still-image-camera-matching-app)). This is the standard route to rendering CG gear into a photograph of a real room.
- **Gaussian splatting** (capture a real room from video and view it photoreal from new angles) is practical in browsers and on phones now ([Walturn, vendor](https://www.walturn.com/services/3d-modelling-gaussian-splatting); [arXiv 2510.06802](https://arxiv.org/abs/2510.06802v1)). Glass, mirrors and white walls are weak spots (Walturn). **Assessment:** not ready for this use. Inserting lit, shadowed objects into a splat is still research, and there is no mature macOS C++ runtime.

### A.4 Pipelines for a photoreal room with 1 to 12 players

**The key design change that makes every option feasible: fixed spots.** A real live room has places: the drum riser, an amp line along a wall, a bass corner, a keys station, a vocal booth or vocal spots, guitar spots in front of the amps. If the Stage has **a fixed set of named spots**, every gear item can be rendered **in place** in each spot it is allowed to stand in. That gives the right perspective, light, shadow, contact and occlusion (layers drawn back to front by spot). This is SD3's model, applied to a room. If free placement stays, only option (c) can be fully correct.

**Rough size of a fixed-spot catalogue (assessment).** Today's targets are about 28 (`art/render.py` `TARGETS`): 7 guitars and basses, Nolly heads and cabs ×4, Darkglass ×4, Tone King ×4, 2 kits, keys, vocal mic.
- Proposed spots, about 12: 1 drum riser and 1 second drum spot, 4 amp spots, 4 standing guitar or bass spots, 1 keys station, 2 vocal spots, and a booth.
- Not every item goes in every spot. That gives roughly **100 to 150 layer renders**. Each is a cropped region with colour, alpha and a shadow pass, plus a mask for hover and selection.

| | (a) Commissioned photography | (b) Offline path-traced renders, composited at runtime | (c) Real-time 3D in the app | (d) Purchased photoreal scenes and assets |
|---|---|---|---|---|
| **Realism ceiling** | Highest for the room, by definition. Gear is also real if every item is physically there. | Very high: archviz-grade with good models and lighting (Cycles is a path tracer). The real limit is **model and material quality**, not the renderer. | Good-game level. PBR plus baked GI for the room, with dynamic shadows for gear. Assessment: visibly below Cycles in soft light, contact shadows and small details, unless very heavily tuned. | Only as good as the pack. It is a *source* for (b) or (c), not a pipeline. |
| **Cost and effort** | A day shoot: roughly $660 to $3,300 a day; architectural images about $85 to $550 each, with commercial licensing extra ([Fash cost guide](https://fash.com/costs/architecture-photography-prices); [Cherrydeck](https://cherrydeck.com/blog/how-much-do-architectural-photographers-charge/)). Add studio hire, and **every gear item physically present**: the exact guitars, Tone King amps in four colours, Darkglass cabs, two kits. With a locked-off camera and fixed light, 100+ item-in-spot frames in a day or two is achievable. Sourcing the gear is the hard part. | Assessment: room build, dressing and lighting take 3 to 6 weeks of a skilled Blender artist. Upgrading about 20 hero models, by purchase or modelling, takes 2 to 4 weeks. Compositor code is about 1 to 2 weeks. Render time is roughly 10 to 20 h of Mac GPU per full catalogue, overnight batches. Cycles renders on Apple Silicon GPUs through Metal ([Blender 3.1 notes](https://wiki.blender.org/release_notes/3.1/cycles/)). | Assessment: 2 to 4 months of engineering for an embedded renderer, on top of the same assets as (b) and real-time versions of them. Candidates: Google **Filament** (C++, Metal default on macOS, swap chain from an NSView, CMake and Ninja, Apache-2.0 ([Filament](https://raw.githubusercontent.com/google/filament/main/README.md); [BUILDING.md](https://www.github.com/google/filament/blob/main/BUILDING.md))) or **RealityKit**. **SceneKit** is soft-deprecated, in maintenance mode only ([Apple, WWDC25 session 288](https://developer.apple.com/videos/play/wwdc2025/288/)). | Listings range from editorial-only scenes (a $199 V-Ray studio; editorial licences do **not** allow use in an app) to Blender scenes with PBR materials ([TurboSquid](https://www.turbosquid.com/3d-models/recording-studio-673274); [CGTrader](https://www.cgtrader.com/3d-models/interior/other/modern-music-recording-studio-interior)). |
| **Needs from us** | A real studio to shoot in, a photographer, gear sourcing, model releases if people appear, and licensed retouching. No software. | Blender (free; output is ours for commercial use ([Blender FAQ](https://www.blender.org/support/faq/); [manual](https://docs.blender.org/manual/en/4.2/getting_started/about/license.html))). Note: published scripts that call the Blender Python API must be GPL (FAQ). That matters if the repo with `art/render.py` is ever published. Also needed: Blender and lighting skill, purchased models, and a Mac with a good GPU. | A graphics engineer, a dependency added to the app, a real-time asset pipeline, and GPU budget on the band's Mac. Assessment: the GPU work stays off the audio thread, but it adds heat and power on a laptop that is also running Superior Drummer and amp sims. Live Room's real-time rules make this a real risk to weigh. | Purchase budget, and a check of each licence: commercial, embedded in software, not editorial. |
| **Scales to 1–12 players and many gear types?** | **Badly.** Every new gear type means a re-shoot in the same light, and the camera can never change. A Tone King in a new colour means owning that amp. | **Well, with fixed spots.** A new gear type is one batch of renders: the item × its allowed spots. Colour variants are material swaps. The same scene file makes every layer, so light always matches. | **Best.** Any count, free placement, any camera. Cost per new item: one real-time model. | Depends on the pipeline it feeds. |
| **Window sizes** | Shoot wide and high-resolution (overscan), crop per aspect. The current "anchored to the bottom, ceiling crops first" rule still works. Zooming out past the frame is impossible. | Same as (a): render at about 4K to 5K wide with overscan for 16:10 to 21:9. Retina at a 1620 px room needs at least 3240 px across. Fixed camera; crop and scale only. | Native at any size and aspect. The camera can reframe. | Same as the pipeline it feeds. |
| **Hover, select, standby** | Hand-cut masks for every frame. | Free: every layer has an exact alpha mask for rings, outlines and glow; standby is a desaturated layer. | Free. | Same as the pipeline it feeds. |

**Hybrid worth naming, (a)+(b): a photographed real room with rendered gear.** Shoot one real live room: a locked camera, plus an HDRI and photos of the light from the band's positions. Match the camera with fSpy. Then render every gear item into the photo with Cycles shadow catchers lit by that HDRI, which is standard VFX plate work. The room gets photographic truth and the gear scales like (b). Costs: a shoot and a studio's permission, a fixed camera forever, and the CG gear must be good enough not to look pasted on. That is harder against a real photo than against a rendered room.

### A.5 Interaction models for placing things in a photoreal scene

- **Fixed slots, replace in place** (SD3, Addictive Drums, SSD, Logic Drum Kit Designer). A piece is chosen *for a slot*. Logic opens an Exchange list beside the clicked piece ([Apple](https://help.apple.com/logicpro/mac/10.1/en.lproj/lgcp96710ee2.html)). This is the dominant pattern in photoreal tools.
- **Free placement on a picture** (BFD3 drag to empty space, MIR Pro icons on a stage) ([Sweetwater](https://www.sweetwater.com/sweetcare/articles/bfd3-quickstart-guide/); [VSL](https://www.vsl.co.at/manuals/mir-pro-3d/starting)). It works where the picture is a diagram, or where looking real is not the point.
- **Constrained drag inside a region, with snap** (Neural DSP mic within the cone; AmpliTube's grid) ([Neural DSP](https://neuraldsp.com/getting-started/tips-for-using-your-plugin); [MusicTech](https://musictech.com/reviews/plug-ins/ik-multimedia-amplitube-5-review/)).
- **Hover and select.** SD3 shows a selected piece's stack in the Drums window ([Sound On Sound](https://www.soundonsound.com/reviews/toontrack-superior-drummer-3)). In my assessment, every slot-based product hit-tests on the piece's own shape, not on a box.

**What this implies for "Add player" (assessment; for ux-designer and beginner-advocate):**
1. **Spots, not coordinates.** The room has named spots: Drum riser, Amp line 1 to 4, Bass corner, Keys station, Vocal mic 1 and 2, Vocal booth. A player *stands at* a spot; each of their instruments occupies a spot of its kind (the guitar on its stand by their amp).
2. **Add player assigns the next free spot of the right kind**, so the beginner path stays one sheet. Experts can also click an empty spot. A faint "ghost" outline is visible only on hover or while adding, labelled "Add a bassist here", which opens the sheet with the instrument pre-chosen.
3. **Dragging snaps between spots** (a swap if the spot is taken), never in between. This replaces today's free `Member::pos` and amp slide (`Design/03-stage.md` 4.3, 4.4).
4. **More players than spots** (the 13th guitarist, or a third drummer) needs a rule. Either the Stage refuses with a reason, or overflow players get a marker but no gear shown. SD3's answer is generic art in fixed extra slots. Recommend deciding with the owner.
5. **Gear choice in place**: "Amp shown" (Player settings) becomes the Exchange-style list of what can stand in that spot, as Logic does.

### A.6 What makes a recording room read as real

Sources for studio practice: bands tracked in one room with gobos between players and booths for drums or piano ([Recording Magazine](https://www.recordingmag.com/?p=1868); [MusicRadar](https://musicradar.com/how-to/how-to-record-an-entire-band-in-one-room)); a live room should sound lively, not dead ([Neumann](https://www.neumann.com/fr-fr/what-are-the-acoustic-requirements-for-recording-and-mixing)). The list below is an artist's checklist (assessment).

**Light**
- Soft, low-contrast key light from large sources: overhead panels or clouds, and the control-room window.
- Warm practical lamps: floor lamps, Edison bulbs, a lamp on the keys station.
- Visible light falloff into the corners.
- A "RECORDING" light over the door that **really lights during Record take**. The engine backs it with the recording state.
- A faint glow from the control room's screens and console behind the glass.

**Room and treatment**
- Wood floor with **rugs under the drum kit and amps**.
- A **drum riser**.
- Broadband panels at first reflections; **bass traps in the corners**; a wooden QRD **diffuser** on the back wall; **ceiling clouds**.
- One or two **gobos** on wheels between amp and drums.
- A **vocal booth** door with a window.
- A **control-room window**: angled double glass with reflections.
- A wall **stage box or patch panel**.
- Heavy door seals and a wall clock.

**Gear in use (the band is here)**
- **Mic stands at work:** an SM57-style mic on a short stand at each amp's grille; a kick mic at the port; overheads on tall booms over the kit; a room pair; vocal mics on boom stands.
- **Cables:** XLRs snaking across the floor to the stage box; instrument cables to amps and pedalboards; headphone cables. Cables are what separates "showroom" from "session".
- **Headphones:** hung on mic stands, or on a **personal monitor mixer** on a stand at each spot (P16-M style). This is on-brand: every player has their own mix.
- Pedalboards and tuners at the guitar spots; a drum throne; a keyboard stool; a music stand with a lyric sheet; a setlist taped to the floor; gaffer-tape spike marks.

**Clutter and wear (sparingly)**
- Open guitar cases, a gig bag, spare strings, a water bottle or coffee mug, a towel on the floor tom, a stick bag hanging on the floor tom.
- Scuffed floor under the throne, worn tolex, dust in the light.

**Camera and finish**
- A real lens focal length, slight vignette, very slight depth of field (far wall softer), bloom on lamps, a little film grain, one colour grade over everything (room and gear together).
- **Contact shadows on everything.**

**Things to avoid (assessment)**
- Human figures (uncanny, and they cannot match the players). SD3 has none either.
- Perfect symmetry.
- Everything at full saturation.
- Gear dimmed relative to the room (the current 80% rule) and the room dimmed to 46% (`Design/03-stage.md` section 2).
- Anything glowing that is not true. A lit meter or record light must follow the engine ("Do not draw a control the engine cannot back").

Live Room specifics: Mason plays an **EFNOTE 3X electronic kit** through Superior Drummer (`docs/product-direction.md`). Should the room show an acoustic kit (what SD3 "plays") or the e-kit? This is a question for the owner (A.8).

### A.7 What this challenges in the current design

- **`Design/03-stage.md` section 2** (room at about 42% saturation and 46% brightness, gear at 80%) and **4.3** (lanes cover the front of the floor) conflict with the owner's new goal. Assessment: the photoreal room should be shown at full quality. Markers could become smaller overlays or sit in a strip below the picture, not over it. This is ux-designer's call.
- **Free drag of players and amps** (4.3, 4.4; `Member::pos`, `ampX` in `Engine.h`) cannot be photoreal with options (a), (b) or (d). Fixed spots change the data model, so architect would own the migration of stored positions to spot ids.
- **Narrow windows** (9: "the room zooms out before a player would leave the view"): with a fixed rendered camera there is nothing beyond the frame to zoom out to. Render with overscan, and design the spot layout so all spots stay inside the smallest crop.
- **CC-BY-NC models** must go if the app is ever distributed beyond the band.

### A.8 Recommendation (ranked)

1. **(b) Upgraded offline Cycles pipeline with fixed spots, using (d) as a source of room and hero models.** It builds on what exists (`art/render.py`, the shared camera constants). It is the only option that is both near-SD3 realism and scales to 12 players and new gear.
   - Each item is rendered **in its spot** with a shadow-catcher pass, an exact mask, and back-to-front spot order.
   - The room is rendered once at about 5K with overscan.
   - The app composites: room, then per spot (back to front) shadow multiply and colour layer, then hover and selection from the masks.
   - Effort (assessment): about 6 to 10 weeks of skilled 3D art plus 1 to 2 weeks of app code, or faster with a purchased studio scene. Machine time is overnight. App size grows by perhaps 100 to 300 MB of layers (assessment; depends on format: WebP or JPEG plus a mask beats PNG).
   - Owners:
     - ux-designer: the spots, the Add player flow, the markers' new form.
     - architect: spot ids in the data model and project format, migration from `pos` and `ampX`.
     - studio-features or a new art owner: `art/render.py` and the layer catalogue; no agent owns art today, so the owner should assign it.
     - beginner-advocate: review.
     - qa-tester: screenshots at 1240, 1440 and 1920, and 1, 4, 8 and 12 players.
2. **Hybrid (a)+(b): photograph a real live room, render gear into it.** The highest room realism for a modest shoot cost (one day, a studio's permission, an HDRI). Choose this if the owner wants "a real studio" literally, and accepts a camera fixed forever plus the extra skill needed to make CG gear sit in a photo.
3. **(a) Full photography of the room and all gear.** Unbeatable for the first release, but every later gear type or colour means a re-shoot in the same room and light. Assessment: it does not fit an app whose gear list grows with the plugins it supports.
4. **(c) Real-time 3D (Filament or RealityKit).** Only worth it if free placement or camera movement is a must. Lower realism ceiling, months of engine work, and a GPU and heat cost on the band's rehearsal Mac. Revisit later. A (b) scene and models carry over as the source assets.

**First step (needs the owner's OK; nothing installed yet).** A one-spot proof: install Blender, then render one guitar plus amp at two spots, with shadow-catcher layers, into the existing room. Composite them in a test copy and compare with today's picture at 1240 and 1440. That is about 3 to 5 days, and it would show whether (b) reaches the bar before committing to the catalogue.

**Questions for the owner**
1. **Budget:** for purchased models and scenes (about $0 to a few thousand dollars, depending on quality), for a freelance 3D or archviz artist, and, for the hybrid or (a), for a photographer and studio hire (about $660 to $3,300 a day for the photographer, per the cost guides above).
2. **Installs:** may we install Blender, and fSpy only for the hybrid? Nothing has been installed.
3. **Purchasing:** may we buy assets? Is the app ever sold or shared beyond the band? That decides which licences are acceptable (CC-BY-NC, editorial-only) and whether GPL applies to published Blender scripts.
4. **Fixed spots instead of free drag:** acceptable? How many spots, and what happens with more players than spots?
5. **One camera**, or a second view (for example a close view of the drum riser)? Each camera multiplies the render catalogue.
6. **Whose room:** a generic studio, a specific real studio, or a model of the band's own rehearsal space?
7. **Drums:** show an acoustic kit (the sound) or the band's EFNOTE e-kit (what Mason actually plays)?
8. **Markers:** may they leave the floor (a strip under the picture, or small floating tags) so the room is not covered?
9. **App size:** is about 100 to 300 MB more for the Stage acceptable?
