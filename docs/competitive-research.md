# Competitive research

Earlier research (DAW conventions, live and monitor software, the UI audit) is in `Design/research/` and summarised in `Design/01-findings.md` and `docs/product-direction.md`. This file collects later research. Add to it rather than starting over.

Note (2026-12-18): the sections on a photoreal Stage and on room styles were research for the rendered rooms, which the owner dropped that day; the Stage is now the player tabs (`Design/10-player-tabs.md`). Their links to room plans point into git history.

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

---

## B. Phone control for any amp plugin (researched 2026-12-14)

**The ask (owner, 2026-12-14):** what is the best way for the phone to control *whatever* amp plugin a player has (Neural DSP, AmpliTube, Guitar Rig, BIAS, Helix Native, STL, Bogren, Kuassa, ML Sound Lab, NAM-based plugins and others), not only the five with hand-built screens? The owner is not sold on "pin your own knobs". If the best answer is to support popular plugins one by one, say so.

### B.0 Where Live Room stands today (from the repo, not the web)

- `GET /params` already sends each parameter's name, group (the VST3 unit path, `"A / B"`), unit, kind (switch, choice or knob), default and value texts, plus programs and presets (`docs/protocol.md`, `/params`).
- Five plugins have a screen of their own, chosen by a name regex (`Assets/remote.html`, `SCREENS`, around line 5302): Tone King Imperial, Archetype Nolly, Darkglass, Mantra and Superior Drummer.
- Every other plugin goes through `arrange()` (around line 1776). It sorts controls into cards by the plugin's own groups, or into pages of 20 when the plugin has no groups.
- **Assessment:** the hand-built amp screens are mostly data already. Each one has:
  - a tab list (`Utility, Amp, Pedals, Cab, EQ, Post FX`);
  - a group-to-tab map (`NOLLY_HOME`, `DG_HOME`, `MANTRA_HOME`);
  - a chosen set of front controls;
  - `leftovers()`, which puts everything else into a tab.

  The JavaScript is about 150 to 270 lines per amp plugin. Superior Drummer and Mantra are larger and do more than lay out knobs.
- Neural DSP plugins fill in VST3 groups well. Nolly has a long flat list with "… Section Active" switches; Darkglass has nested `" / "` paths. The current code depends on both (`arrange()`, `DG_HOME`). Neural DSP plugins also expose `Preset Previous` / `Preset Next` as parameters (`arrange()`), and they are the only plugins seen that report which page their window shows (`docs/protocol.md`, `/values`).

### B.1 How other products drive arbitrary plugins from a surface or phone

| Product | How a plugin with no special support gets controls | What works / what users complain about |
|---|---|---|
| **Logic Remote** (iPad) | Two layers. **Smart Controls** are a small curated face; "Automatic Smart Controls… Logic Pro determines an appropriate mapping" ([Apple](https://help.apple.com/logicpro/mac/10.2.1/en.lproj/lgcp6deeba65.html)). The **plug-in view** is a generic grid: "For plug-ins that have more than 24 parameters, you can swipe to access multiple pages of controls" ([Apple, Logic Remote guide](https://support.apple.com/guide/logicremote-logicpro-ipad/chsb5b8435b5/ipados)). | Assessment: the closest model to Live Room's need, a curated face over a complete generic list. Apple does not document what the automatic mapping picks for third-party plugins (not found). |
| **Cubase / iC Pro** | **Quick Controls**: 8 per track, assigned by the user, with a per-plugin Quick Control panel since Cubase 12 ([Sound On Sound](https://www.soundonsound.com/techniques/using-midi-remote-cubase-12?amp), [Steinberg forum](https://forums.steinberg.net/t/optimized-plugin-control-via-midi-remote-devices/900093.md)). iC Pro covers mixing and transport ([Yamaha](https://usa.yamaha.com/products/apps/cubase_ic_pro/index.html)); no source says it shows plugin Quick Controls. | Users ask to lift the 8-control limit and note plugin parameters are missing from the Functions Browser ([Steinberg forum](https://forums.steinberg.net/t/optimized-plugin-control-via-midi-remote-devices/900093.md)). |
| **Ableton Live / Push** | A plugin with more than 64 parameters opens with an empty panel; the user adds controls in **Configure** mode and saves them as the default ([Live 12 manual](https://www.ableton.com/en/live-manual/12/using-plug-ins/), [Ableton help](https://help.ableton.com/hc/en-us/articles/209073089)). Third-party banks show only as "Bank 1, Bank 2" ([Ableton forum](https://forum.ableton.com/viewtopic.php?p=1795621)). | Users filled the gap with community remap files (**Ubermap**: "bank and parameter remapping for AudioUnit and VST devices", [Ableton forum](https://forum.ableton.com/viewtopic.php?p=1712556)). |
| **touchAble Pro** (iPad, Ableton) | Device templates "with complete support for third-party plug-ins" ([App Store](https://apps.apple.com/us/app/touchable-pro/id1205967746)). | Reviews report knobs driving the wrong parameters in Live 12, crashes and stalled updates (same page). |
| **Bitwig** | **Remote Controls** pages of 8 per device. The user builds them, or the plugin's makers or users supply them ([Bitwig guide](https://bitwig.com/userguide/latest/vst_plug-ins)). | A long community thread shares page files ([KVR](https://www.kvraudio.com/forum/viewtopic.php?p=9141157)). Users report no automatic mapping for plugins, and parameter names that change at run time are not picked up (same thread). |
| **Avid Control / EuCon** | Plugin makers ship **page tables** (encoder pages) made with Avid's PeTE editor ([AAX SDK](https://learn-cdn.avid.com/AAX_SDK_2p1p1/Documentation/Doxygen/output/html/a00276.html)). Since EuCon 2021.6, users can drag parameters onto encoders as custom knob maps ([Production Expert](https://www.pro-tools-expert.com/production-expert-1/how-to-use-custom-knob-mapping-in-eucon-2021-6)). | Maker-supplied pages are the default; user maps came later as a supplement. |
| **Gig Performer** | Nothing automatic. The user makes a widget per parameter (Learn helps) and names it for OSC, then builds a TouchOSC/OSC layout and imports it on the phone, in 5 steps ([GP: phone control](https://gigperformer.freshdesk.com/support/solutions/articles/47001237737-use-your-mobile-phone-to-control-your-guitar-or-keyboard-effects), [GP: assigning](https://gigperformer.freshdesk.com/support/solutions/articles/47000222054-how-to-rapidly-assign-plugin-parameters-to-widgets)). | Powerful for a keyboard player's rig; far too much work for a beginner. |
| **TouchOSC / Lemur** | Blank canvas; the user draws every control and addresses it ([hexler](https://hexler.net/docs/touchosc-controls)). | Same as Gig Performer: everything is by hand. |
| **Camelot Pro** | Remote control covers mixing and navigation; plugin parameters are left to "the plugin's user interface" ([Audio Modeling KB](https://kb.audiomodeling.com/en/c/how-to/d/camelot-tutorial-10-remote-control)). | No generic plugin face found. |
| **Native Instruments NKS** | Each plugin ships a **preset with its knob pages** (8 per page, named sections). NKS 2 adds self-describing switches and lists and a section jump ([NI blog](https://www.native-instruments.com/de/blogs/blog/what-is-nks)). A non-NKS plugin gets no automatic map; users map by hand or rely on community NKS libraries ([NI community](https://community.native-instruments.com/discussion/305/nks-freelance-soundlabs-3rd-party-nks-libraries-for-komplete-kontrol-maschine/p23)). | NKS is a partner program ([NI NKS Builder](https://www.native-instruments.com/pages/nks-builder)). The `.nksf` format has no public spec (users asking, [NI community](https://community.native-instruments.com/discussion/13469/is-there-any-documentation-on-the-nks-preset-file-format-nksf)). A user reports NKS effects only work in Komplete Kontrol after an NKS instrument, not on an audio track ([KVR](https://www.kvraudio.com/forum/viewtopic.php?p=8744522)). No amp-sim maker in the list was found shipping NKS (searched; not proven absent). |
| **Novation Automap** | Wrapped every plugin to map it automatically. | **Discontinued**, "not recommended for use" ([Novation](https://support.novationmusic.com/hc/de/articles/206863679-Automap-Compatible-software-DAW-control)). Users report crashes and projects that would not open without it ([Steinberg forum](https://forums.steinberg.net/t/novation-automap-and-their-wrapped-plugin-disaster/651945), [KVR](https://kvraudio.com/forum/viewtopic.php?p=7639729)). |
| **Akai VIP** | One host controls any plugin; maps are expected to come from "plugin developers and the user community" (user comment, [KVR](https://www.kvraudio.com/forum/viewtopic.php?p=7499966)). | Users report it faded; Akai still lists VIP 3.1 ([Akai](https://www.akaipro.com/vip)). |
| **Softube Console 1** | **Named plugin families only**: FabFilter and UADx "without the need for mapping" ([Production Expert](https://pro-tools-expert.com/production-expert-1/softube-console-1-update-released-with-fabfilter-and-uadx-plugins-control)); Plugin Alliance brands pre-mapped, May 2025 ([KVR](https://www.kvraudio.com/news/softube-announces-plugin-alliance-control-for-console-1-mixing-system-63818)). The newer Flow Studio maps third-party VST3, but a review says to "expect only basic parameters to map reliably" ([Production Expert](https://www.production-expert.com/production-expert-1/softube-flow-studio-third-party-support-and-lock-track-released)). | **Assessment:** the most polished surface on the market chose a curated list of plugins, added family by family. That is evidence for profiles. |
| **Quad Cortex / BOSS Tone Studio / Line 6 / Fractal** | The maker owns both the sound and the editor, so every block has a designed face. The phone apps are **preset-first**: Cortex Cloud mainly "send[s] Presets, Neural Captures" to the unit ([App Store](https://apps.apple.com/us/app/cortex-cloud/id1484938666)); BOSS Tone Studio pairs Tone Edit with a Tone Librarian ([App Store](https://apps.apple.com/us/app/bts-for-katana-gen-3/id6477823493)). | A reviewer found phone pairing "a doddle", but deeper edits are on the desktop editor ([MusicRadar](https://www.musicradar.com/reviews/boss-katana-go-review)). |

**What the pattern says (assessment):**
1. Every product that feels good on a small surface uses a **curated face of about 8 to 24 controls per page**, with the complete list one step away (Logic Remote, NKS, EuCon, Bitwig, Console 1).
2. The curated face comes from a **mapping file made by someone who has the plugin**: the maker (NKS, EuCon page tables, Bitwig), the surface's maker (Softube), or the community (Ubermap, NKS libraries, the Bitwig thread). A host guessing on its own (Logic's automatic Smart Controls, Flow Studio's third-party mode) gives a usable but basic result.
3. **User-built maps are always the escape hatch, never the main road.** The products that depend on them (Gig Performer, TouchOSC, Live Configure, Quick Controls) are the ones users call fiddly. This supports the owner's doubt about "pin your own knobs".
4. **Wrapping plugins to map them automatically failed** (Automap). Live Room must not add a layer between the host and the plugin.
5. **For guitar, presets come first.** Every amp-modeller phone app leads with presets and leaves deep editing to a bigger screen.

### B.2 What a host can learn automatically, and how amp plugins fill it in

**What the formats offer:**
- **VST3 `ParameterInfo`**:
  - `title`, `shortTitle`, `units`, `stepCount`, `defaultNormalizedValue` and `unitId` (the group);
  - flags `kIsList`, `kIsHidden`, `kIsReadOnly`, `kIsBypass` and `kIsProgramChange`.

  ([Steinberg](https://steinbergmedia.github.io/vst3_doc/vstinterfaces/structSteinberg_1_1Vst_1_1ParameterInfo.html)) JUCE turns units into nested parameter groups, which is what Live Room already sends.
- **VST3 `IXmlRepresentationController`** (since 3.5): a plugin can describe pages of cells (for example 8 per page) for a remote. The host first looks for an XML file named for the remote in a standard folder, then asks the plugin ([Steinberg](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Change+History/3.5.0/IXmlRepresentationController.html)).
  - Assessment: this is exactly the "profile" idea, standardised. Adoption by amp sims is unknown and likely near zero, since nothing found mentions it outside Steinberg's own plugins ([Steinberg forum](https://forums.steinberg.net/t/vst-xmls/630971)).
  - Cheap to check: ask each installed plugin and use the answer if one comes back.
- **VST3 `IParameterFunctionName`** (3.7): lets a plugin tag a parameter by function (for example dry/wet or gain reduction) ([Steinberg](https://steinbergmedia.github.io/vst3_dev_portal/pages/Technical+Documentation/Change+History/3.7.0/IParameterFunctionName.html)). There are no amp-specific functions (gain, bass, treble), so it is no help here.
- **Audio Units**: parameter **clumps** (an ID and a clump name) in AUv2; a nested `parameterTree` of groups in AUv3 ([Apple](https://developer.apple.com/documentation/audiotoolbox/auaudiounit/parametertree.md), [coreaudio-api](https://lists.apple.com/archives/coreaudio-api/2005/May/msg00225.html)). Players' instruments are VST3 only today (`docs/architecture.md` section 6), so this matters only if that changes.
- **CLAP remote-controls**: pages of 8 that the plugin supplies ([CLAP](https://cleveraudio.org/news/2023)). Out of scope (no CLAP in Live Room), but it shows where the industry standard is heading.
- **Programs and presets**: VST3 program lists and `.vstpreset` files, plus each maker's own preset folders. Live Room already reads these (`docs/protocol.md`).

**How amp plugins fall into two families (fact lines sourced; grouping is assessment):**

| Family | Examples | What the host sees | What works for the phone |
|---|---|---|---|
| **A. Fixed rig**: one or a few fixed amps, pedals and cabs | Neural DSP Archetypes and suites; STL Tonality; Bogren AmpKnob; Kuassa; ML Sound Lab; UAD/Softube amps; NAM plugins | Every knob as a stable, named, automatable parameter, usually grouped (Neural DSP: repo evidence, B.0; Neural DSP says "any parameter" can be MIDI-learned: [Neural DSP](https://neuraldsp.com/getting-started/controlling-plugins-with-midi)) | **A face can be made**: by recognising the words, or exactly by a per-plugin profile. One profile per maker family covers many plugins, because Neural DSP plugins share section names (`Pre FX`, `Amp Section`, `Cab Section`, `Post FX`: `NOLLY_HOME`, `DG_HOME`). |
| **B. Modular rack**: the user chooses amps and blocks inside the plugin | AmpliTube 5, Guitar Rig 7, Helix Native, BIAS FX 2 / BIAS X, ToneX | **Generic slots, not the knobs.** AmpliTube exposes 16 slots ("parameter 1-16") that do nothing until mapped inside AmpliTube ([IK forum](https://forum.ikmultimedia.com/viewtopic.php?p=120964)). Guitar Rig 7: IDs 1-16 are fixed to Macros 1-16, and IDs 17-256 are "dynamically mapped" to the current rack ([NI manual](https://docs.native-instruments.com/online-guides/guitar-rig-manual/en/automation-and-midi-control)). Helix Native: a parameter must first be assigned to an automation controller in the plugin ([Line 6](https://manuals.line6.com/helix-stadium-native/live/automation-controller-panel)); one user counts 16 knobs and 16 switches. BIAS: no documentation found. | **No host-side face can be right**, because which amp sits behind slot 5 changes with the preset. What works: **presets first**, the plugin's own **macros** (stable in Guitar Rig; named in Helix), and the **Window** button for deep edits on the computer. |

### B.3 Which amp plugins home and band players use

- **No public market-share data was found.** No vendor publishes user counts. Neural DSP's revenue is only estimated (about $16M a year, [GetLatka](https://getlatka.com/companies/neural-dsp), June 2024).
- **Proxies** (each weak on its own):
  - GearDecider's ranking "by votes": 8 of the top 20 entries are Neural DSP. Then come AmpliTube 5 Max (#4), Helix Native (#7), Bogren (#9), ToneX (#10), STL AmpHub (#11), BIAS FX 2 (#15), S-Gear (#19) and Guitar Rig 7 (#20) ([GearDecider](https://geardecider.com/amp-simulator-plugins/)).
  - KVR's 2025 list (chosen for "widespread popularity"): Helix Native, AmpliTube 5 (and the free CS), Guitar Rig 7, Neural DSP Gojira X, UAD '55 Tweed, S-Gear, BIAS FX 2 / BIAS X, Softube Amp Room, Ampeg SVT-VR, Neural DSP Parallax; also Kuassa and Bogren ([KVR, 2025-10-10](https://www.kvraudio.com/the-best-guitar-amp-simulator-vst-plugins-amp-sims-for-your-daw-in-2025)).
  - **NAM:** TONE3000 reports more than 600,000 monthly active users and 9 million downloads ([SonicState, 2026-09-02](https://sonicstate.com/news/2026/09/02/get-access-to-the-worlds-largest-library-of-guitar-tone)). Live Room's built-in amp already covers NAM.
  - **BIAS X** ($149, AI tone generation) succeeds BIAS FX 2 ([Guitar World](https://www.guitarworld.com/gear/plugins-apps/positive-grid-bias-x-launch)); it has since added NAM support ([Guitar World](https://www.guitarworld.com/gear/plugins-apps/positive-grid-bias-x-nam-support)).
- **Assessment (sizing):** about 10 makers cover most of what a home band will own.
  - Family A: Neural DSP (about 25 plugins sharing one structure), STL, Bogren, Kuassa, ML Sound Lab, UAD/Softube.
  - Family B: AmpliTube, Guitar Rig, Helix Native, BIAS, ToneX.

  Family A is where profiles pay off. Family B is where only presets and macros pay off.

### B.4 Options compared (assessment)

| Option | Covers | Quality | Effort | Main risk |
|---|---|---|---|---|
| 1. Hand-built screens per plugin (today) | 5 plugins | Best | About 150 to 270 lines of JS per amp; a developer with the plugin installed | Does not scale; each new plugin is engineering work |
| 2. Pin your own knobs | Any | As good as the user's effort | Small to build | The pattern users call fiddly (B.1 point 3); beginners will not do it; owner unconvinced |
| 3. Automatic "amp face" by recognising words and groups | All of family A, roughly | Good to fair | Small: phone-side only, the data is already sent | Wrong guesses: a boost pedal's "Gain" or a compressor's "Level" taken for the amp's. Needs group context. |
| 4. Shipped profile files (data, not code) | Named plugins and maker families | Near option 1 | Medium once, then about half a day per maker family | Parameter names or IDs changing between plugin versions; who writes profiles for plugins the team does not own |
| 5. NKS | Almost none of the amp sims | n/a | Partner program; no public format | Not worth pursuing |
| 6. Presets and macros first | All, especially family B | The only right answer for family B | Small: presets already exist | Plugins whose presets Live Room cannot list (maker formats) |

### B.5 Recommendation

**Do not choose between profiles and automatic. Use three layers, each the fallback for the one above. Do not make "pin your own knobs" the main road.**

1. **Profiles (data files) for the popular plugins, by maker family. This is the "one by one" answer, made cheap.**
   - Turn what `SCREENS` and the `*_HOME` maps already hold into a JSON profile. A profile has:
     - a name match and a minimum plugin version;
     - tabs;
     - a group-to-tab map;
     - the front controls, matched by parameter name within a group, never by index;
     - labels and an optional control look.
   - The phone draws a profile with one generic renderer. Today's five hand-built screens stay as they are; they are the gold standard, and Superior Drummer and Mantra do more than knobs.
   - The desktop ships profiles in `Assets/` and serves them with `/params`. It also reads a user folder, so a profile file can be dropped in without a new build (no network, no accounts).
   - Order of work: Neural DSP family template (covers about 25 plugins), STL, Bogren, Kuassa, ML Sound Lab, then the free favourites.
   - Also ask each plugin for `IXmlRepresentationController` pages and use them if present (cheap, probably rare).
2. **Automatic amp face for any family-A plugin without a profile.**
   - Recognise the common amp words within the amp group, or across the whole plugin if it has no groups: Gain/Drive, Bass, Mid(dle), Treble, Presence, Master/Volume, Depth/Resonance, plus Input/Output, Gate and Bypass.
   - Use the groups to tell the amp from pedals and EQ: a "Gain" inside a group named Overdrive, Boost, Comp or Pedal is a pedal.
   - Put these on a first "Amp" page that looks like an amp, and keep today's grouped list as "All controls".
   - Show the face only when enough is recognised (for example at least 4 of the core 6). Otherwise open on the grouped list, so a wrong guess is never forced.
   - This also gives a profile author a draft to start from.
3. **Presets and the plugin's macros first, for family-B plugins.**
   - When the parameters are generic slots, open on the preset list:
     - AmpliTube: "parameter N" slots.
     - Guitar Rig: dynamic IDs after the 16 Macros.
     - Helix Native: only assigned controllers.
   - Then show the plugin's own named macros (Guitar Rig Macros 1-16; Helix's assigned controllers by their names) and hide unnamed, unmapped slots.
   - Add a plain sentence that deep edits are on the computer ("Window").
   - Assessment: no one has solved this better. The plugin is the only thing that knows what sits behind a slot.

**Pin your own knobs:** at most a later advanced extra, from the desktop and saved as a profile in the user folder. Never the default and never needed. This matches the owner's doubt and B.1 point 3.

**Effort (assessment):**
- Layer 2: about 1 to 2 weeks (mobile-app, ux-designer).
- Profile format, renderer and serving: about 2 to 3 weeks (architect for the format, mobile-app for the renderer, companion-sync for serving and versions).
- Each maker family: about half a day to a day, with the plugin installed or its parameter list dumped by a desktop tool.
- Layer 3: about 1 week (mobile-app; plugin-host for slot and macro detection).

**Risks:**
- **Plugin updates rename or regroup parameters.** Match by name within a group, keep a minimum version per profile, and fall back to layer 2 when a profile's controls are missing (qa-tester: a test that loads a profile against a stand-in parameter list).
- **Writing profiles needs the plugin.** The team owns Neural DSP and NAM. For other makers, authors need trial versions, a parameter dump from a user, or the maker's help.
- **Parameter names that change at run time** (family B macros) may not update in hosts (user report, Bitwig, B.1). plugin-host should check that JUCE passes VST3 title-change notices through to `/params`.
- **Wrong automatic guesses.** Mitigated by the threshold and by "All controls" always being one tap away.
- **Look and licences.** Profiles hold names and layouts only: no maker logos or copied artwork (consistent with the owner's rule against maker logos on gear pictures).

**Checked against the vision and rules:**
- "Do not draw a control the engine cannot back": every control in a profile is a real parameter, and missing ones are dropped.
- Not "automatic tone setting" (out of scope): the layers choose which controls to *show*, never what they are set to.
- No control from outside the Wi-Fi, no accounts: profiles ship with the app or come from a local folder.
- **Challenge:** "a phone per player controls their own tone" can only be partly true for family-B plugins. Their phone page will be presets, macros and "edit on the computer", not a full amp face. Say so plainly in the plugin picker.

**Owners:**
- architect: the profile format and where profiles live.
- mobile-app: the renderer and layers 2 and 3.
- plugin-host: slot and macro detection, `IXmlRepresentationController`, a desktop "dump this plugin's controls" tool.
- companion-sync: serving profiles.
- ux-designer: the amp face and the family-B page.
- beginner-advocate: review.
- qa-tester: profile-against-parameter-list tests.

### B.6 Questions for the owner
1. Which amp plugins do the band and the people they will share Live Room with actually own, beyond Neural DSP and NAM? That sets the profile order.
2. May profiles also come from a folder the user can drop files into (no network)? Or only with app releases?
3. For plugins like AmpliTube or Guitar Rig, is a phone page of "presets plus the plugin's own macros, deep edits on the computer" acceptable?

---

## Room styles from real studios (2026-12-16)

**The ask (owner, 2026-12-16):** all three rooms look the same (warm wood, slats, red fabric panels, Persian rug). The Small room (`art/stage/small.json`, 6.2 x 7.0 m, 3.2 m ceiling, up to 4 players) and the Solo room (`art/stage/solo2.json`, 4.2 x 4.6 m, 2.7 m ceiling, 1 player) need styles that differ from the Big room (`art/stage/study.json`) and from each other, each based on real rooms.

**Ground rules for the artist.** The studios below are references for materials, light and mood only. No studio's name, logo, signage, layout signature or gear-maker branding goes into the art, and nothing is downloaded: we build our own rooms from these cues (commercial-safe, as in section A). Every room must still hold what the Stage needs: the player places, the guitar rack, the storage corner with stools and cases, and the amp looks.

**How sure this is.** The sources below document materials and sizes in words; most do not describe colours or lamps. Where a build brief goes beyond what a source says (colour values, lamp types, exact layout), it is marked **Brief** and is my judgment, made to fit the source's look. I did not look at the photos themselves (text only), so the artist should open the linked photo pages before modelling.

**What to avoid in every new room (Assessment):** vertical wood slats, red or oxblood fabric panels, Persian or medallion rugs, warm-orange wood as the dominant surface. Rugs, where used, are plain, flat-woven or striped.

### Candidates for the Small room (6.2 x 7.0 m, 3.2 m ceiling, a band of up to 4)

**S1. The 1950s tile room: white acoustic tile everywhere but the floor**
- **Reference:** a 1950s storefront studio in Memphis whose single recording room is about 18 x 33 ft (5.5 x 10 m), covered on walls and ceiling with 1-ft-square acoustic tiles; the ceiling is set in V-shaped rows; the floor is left bare (linoleum); a large window in one wall looks into the control room. Fact: [scottymoore.net studio page](https://scottymoore.net/studio_sun.html), [NPR transcript](https://www.npr.org/transcripts/334040612), [photo page of the main room and tile ceiling](https://markcz.com/?p=7835), [Premier Guitar on the room](https://www.premierguitar.com/diy/recording-dojo/capturing-the-shine-of-sun-records).
- **Fits the Small room:** yes. Its width (5.5 m) is close to ours; the 3.2 m ceiling takes the V rows well.
- **Brief:** walls and ceiling in 300 mm square perforated fibre tiles, off-white to cream (about #EDE6D3), slightly uneven in tone tile to tile, a few yellowed; the ceiling folded into shallow V ridges running the long way; a painted skirting (dark green-grey) below the tiles; floor of plain mottled linoleum in grey-green or pale tan (no red), scuffed where players stand; one internal window with a steel frame in the back wall (dark glass, no control room visible); light from a row of enamel dome pendants (about 3000 K) plus soft daylight from a frosted street window high on one side. Treatment is the tile itself; one or two free-standing gobos on castors (painted metal frame, cream fabric). Mood: bright, clean, period, matter-of-fact.
- **Different from the Big room:** pale, cool-cream, no wood surfaces, no rug.

**S2. Painted brick and concrete: the city rehearsal loft**
- **Reference:** Brooklyn tracking rooms with "wood and brick walls, wood rafters, high ceilings", whose brick is credited for the drum sound ([SonicScoop, Melody Lanes](https://sonicscoop.com/?p=21128)); a Hollywood studio's iso hall with "original 1960s brick" walls and "retro linoleum" floor ([Boulevard Recording](https://boulevardrecording.com/studio.html)); a DUMBO studio with "just enough exposed brick to feel casual" ([SonicScoop, DUMBO tour](https://sonicscoop.com/?p=25555)); concrete warehouse studios ([SonicScoop, Room 17](https://sonicscoop.com/?p=41316)); a recent Mix studio with brickwork, exposed ducting and acoustic clouds hung asymmetrically, another with a polished concrete floor ([Mix Class of 2025, part 3](https://www.mixonline.com/recording/facilities/mixs-recording-studio-class-of-2025-part-3)). Fact for each as quoted.
- **Fits the Small room:** yes; this is the commonest look for a small band's rented room.
- **Brief:** three walls of common brick painted matte off-white (about #E4E2DC) with brick texture and mortar lines showing through, chipped at the corners; one wall raw grey concrete block; polished grey concrete floor with saw-cut joints and a few paint drips, one flat-woven charcoal-and-cream striped runner under the drums; ceiling painted flat black with exposed black spiral duct and cable tray; treatment as rectangular grey felt clouds hung on wires at different angles and three or four free-standing broadband panels in dark grey fabric with plain black frames; two tall steel-framed factory windows (frosted or blinded, cool daylight about 5600 K); practicals are black enamel warehouse pendants with warm bulbs (about 2700 K) for contrast. Mood: cool, airy, urban, working space.
- **Different from the Big room:** cool neutral palette, hard masonry, no wood at all, black ceiling.

**S3. Adobe ranch room: earth walls, timber beams, desert light**
- **Reference:** a Texas border ranch studio built inside a "hundred-year-old adobe structure with a vaulted wooden ceiling", with pine vigas and absorbers set between them ([TapeOp, Tony Rancich interview](https://tapeop.com/interviews/94/tony-rancich), [Wikipedia, Sonic Ranch](https://en.wikipedia.org/wiki/Sonic_Ranch)); a Chicago studio whose structural walls are "adobe earth brick" ([Electrical Audio studios overview](https://www.electricalaudio.com/studios-overview)); a high-desert studio in an "adobe-style home" ([PBS SoCal Artbound](https://pbssocal.org/shows/artbound/rocks-not-so-secret-musical-hideaway-rancho-de-la-luna), [Wikipedia](https://en.wikipedia.org/wiki/Rancho_De_La_Luna)).
- **Fits the Small room:** yes (a house room, band-sized). Also a possible Solo room in a tighter version.
- **Brief:** walls of lime-plastered adobe, hand-trowelled with soft rounded corners and deep window reveals, colour sand to pale clay (about #D9C4A3), slightly darker at the floor where it is worn; ceiling of round peeled log beams (vigas) about 600 mm apart, grey-weathered not orange, with pale reed or cane (latillas) laid across, and dark-grey absorber batts tucked between two or three bays; floor of square terracotta quarry tile (about #A9583A), matte, with one flat-woven wool rug in undyed cream, charcoal and indigo stripes; one or two small deep-set windows with hard afternoon sun (about 4500 K) throwing a patch on the floor; practicals are a wrought-iron candle-style chandelier and a pierced-tin wall lantern (about 2400 K). Treatment: plain linen-covered panels leaning on the walls, a woven blanket hung on a pole. Mood: sunny, earthy, relaxed, out of town.
- **Different from the Big room:** plaster and clay instead of slats; wood only as rough grey round beams overhead; no red. Watch that it does not read "warm wood" again: keep the beams grey and the walls light.

**Also considered for the Small room:**
- *1970s soul room* (shag carpet, painted panels, curtains, booths jutting into the room): Fact: a Hollywood iso booth from 1974 with "70s muppet brown shag" and "Oscar the Grouch green" side traps ([Boulevard Recording](https://boulevardrecording.com/studio.html)); an Alabama studio of 1969 restored with its original interior, the main room taking most of the floor with the vocal booth, drum booth and control room jutting into it ([Mix, original Muscle Shoals Sound](https://www.mixonline.com/recording/original-muscle-shoals-sound-426272), [Wikipedia](https://en.wikipedia.org/wiki/Muscle_Shoals_Sound_Studio)). Assessment: very characterful, but brown and amber read close to the Big room's warmth; keep as a fourth option only if done in olive, mustard and cream.
- *Converted mill or church with big daylight windows*: Fact: a 19th-century hat factory with acoustic panels, heavy curtains and daylight in every room; a mill of 12th-century stone ([The Vinyl Factory](https://thevinylfactory.com/features/striking-a-chord-6-beautiful-and-innovative-recording-studios)). Assessment: these are big-room volumes; a 3.2 m ceiling cannot carry them.

### Candidates for the Solo room (4.2 x 4.6 m, 2.7 m ceiling, one player; a room one drum kit fills)

**O1. Glazed tile chamber: the hard little room**
- **Reference:** a London studio's echo chamber, a former air-raid shelter converted in the mid-1950s, "this small room" of "hard reflective surfaces" with "large pillars" ([Abbey Road, Studio Two echo chamber](https://www.abbeyroad.com/news/studio-two-echo-chamber-gearthatmadeus-3114), [Audiomovers](https://ftp.audiomovers.com/?p=11571)); described as hard-tiled and concrete-walled, with tall ceramic pipes, and drums once set up in a fire-escape alcove next to it ([Sound On Sound](https://www.soundonsound.com/techniques/inside-abbey-road-reverb-chamber), [Hackaday](https://hackaday.com/tag/echo-chamber/)); users report about 11 x 19 ft and painted concrete ([Gearspace thread](https://gearspace.com/threads/studio-2-echo-chamber.1152411/), forum, not authoritative).
- **Fits the Solo room:** yes, its reported width (about 3.4 m) is at our scale. A playing room built in this style, not a copy of the chamber.
- **Brief:** walls in glazed rectangular ceramic tile (about 150 x 75 mm, running bond) to 1.5 m, colour pale celadon green or white (about #DCE6DC), with a dark green bullnose line at the top; painted concrete above and on the ceiling, cream gloss, a little stained; one squat square pillar or a boxed duct in a corner, also tiled; floor of small red-brown quarry tile or grey terrazzo, a single plain grey rubber mat under the kit; two caged bulkhead lamps on the wall (about 3200 K) and one bare bulb pendant; a narrow steel door with a wired-glass panel. Treatment: one rolling gobo and a moving blanket over a stand, as a player would add. Mood: bright, echoing, utilitarian, a bit underground.
- **Different from the Big room and from S2/S3:** glossy ceramic, green-white, no wood, no masonry texture.

**O2. Stone room: rough-coursed stone, plaster ceiling**
- **Reference:** a Munich studio in an old water mill whose main room is a "stone studio" ([Sound On Sound, Altes Elektrizitätswerk](https://www.soundonsound.com/music-business/altes-elektrizitatswerk-munich)); a Provence studio with a mill "built entirely from 12th-century stone" ([The Vinyl Factory](https://thevinylfactory.com/features/striking-a-chord-6-beautiful-and-innovative-recording-studios)); the 18th-century three-storey stone house whose entrance hall under a wooden stair gave a famous drum sound ([Wikipedia, Headley Grange](https://en.wikipedia.org/wiki/Headley_Grange), [Rolling Stone, Jimmy Page](https://www.rollingstone.com/music/music-features/jimmy-page-swagger-of-led-zeppelins-physical-graffiti-192270/2/)); users report small stone rooms used for drums and tight 1970s-style sounds ([Gearspace, stone room](https://gearspace.com/threads/stone-room.719519/), [Kurzweg on The Farm stone room](https://ikmultimedia.com/blogs/news/kurzweg-on-the-farm-stone-room), forum and vendor sources).
- **Fits the Solo room:** yes; stone drum rooms are typically small, and the Headley-style entrance hall is one-kit scale.
- **Brief:** walls of rough-coursed limestone or fieldstone, grey-beige with some rust and blue-grey stones (average about #A79F92), deep raked mortar joints; ceiling flat, lime plaster, off-white, with one heavy dark beam at most; floor of large grey flagstones, uneven, one plain undyed wool rug (oatmeal) under the kit; one small deep-set window with a cool overcast daylight (about 6500 K) as the key light; a pair of black iron wall sconces (about 2700 K). Treatment: none fixed; one free-standing panel in undyed linen. Mood: cool, solid, old, a little monastic.
- **Different from O1:** rough and matte versus glossy; grey-beige versus green-white. **Different from S3:** stone and grey versus plaster and clay. Do not pair O2 with S3 if they both get warm sun.

**O3. Steel hull room: painted steel, ribs and a porthole**
- **Reference:** a London studio inside a 1939 lightship: the live room is the old engine room, divided by double-storey bulkheads, rooms hung on neoprene mounts inside the steel hull, daylight through portholes ([Lightship95 studio conversion](https://www.lightship95.com/conversion), [Milo Co. studio overview](https://milocostudios.com/studios/lightship-95/studio-overview/), [The Vinyl Factory](https://thevinylfactory.com/features/striking-a-chord-6-beautiful-and-innovative-recording-studios); reportedly renamed Soup Studio, [Sound On Sound](https://www.soundonsound.com/music-business/soup-studio-london)). Sources disagree on size (10 x 6 m vs 520 sq ft) and on which rooms have the portholes.
- **Fits the Solo room:** yes as a style; the real room is bigger, ours would be one compartment.
- **Brief:** walls of steel plate painted gloss off-white (about #EEEDE6) with vertical frames (ribs) every 600 mm and rows of rivets, curving inward slightly at the top; ceiling of painted steel deck beams with a few pipes in red-oxide primer; two round brass-rimmed portholes on the outboard wall with daylight (about 5600 K) and blurred water outside; floor of dark grey ribbed rubber or chequer plate with a deep blue runner; a watertight door with dogs (handles) in the bulkhead; caged marine bulkhead lights (about 3000 K). Treatment: navy-blue fabric panels clipped between the ribs. Mood: enclosed, cocooning, odd and memorable.
- **Different from everything else here:** metal, white-and-navy, round windows. Assessment: the most distinctive option, but the most "themed"; it may feel like a novelty to some players.

**Also considered for the Solo room:**
- *Modern dead booth*: Fact: a Chicago studio's very dry room with "layers of acoustical treatment" used for crisp, dry drums ([Electrical Audio, Studio A](https://www.electricalaudio.com/studio-a)). Brief: charcoal fabric walls in deep framed panels, matte black ceiling with a grey cloud, light grey carpet, one warm floor lamp, LED strip behind a panel edge. Assessment: the easiest to make look professional, but dark rooms show players and gear less clearly on the Stage.
- *Pale birch / Scandinavian booth*: sources are thin (perforated plywood bass absorbers in Stockholm, [Recording Magazine, KMH](https://www.recordingmag.com/news/stockholms-royal-college-of-music-debuts-wsdg-recording-production-studios/); birch plywood interiors, [Dwell](https://www.dwell.com/home/midden-studio-88c404a5/6133579361564733440)). Assessment: rejected; any plywood or slotted wood risks reading as "wood with slats" again.
- *Ocean-view studio*: Fact: natural materials, dark sea tones, Persian rugs, big windows ([The Vinyl Factory](https://thevinylfactory.com/features/striking-a-chord-6-beautiful-and-innovative-recording-studios), [CNN](https://amp.cnn.com/cnn/style/article/ocean-sound-recording-studio-giske)). Rejected: Persian rugs and wood are what the Big room already has.

### Recommendation

| Room | First choice | Second | Third |
|---|---|---|---|
| Small | **S2 Painted brick and concrete** | S1 1950s tile room | S3 Adobe ranch |
| Solo | **O1 Glazed tile chamber** | O2 Stone room | O3 Steel hull |

- **Recommended pair: S2 + O1.** Big = warm wood and red; Small = cool white brick, concrete and black ceiling; Solo = glossy green-white tile and quarry floor. Three palettes, three materials (wood, masonry, ceramic), three light moods (warm lamps, cool daylight, bare bulbs).
- **Pairs to avoid:** S1 + O1 (both pale, both "tile"); S3 + O2 (both earthy and rough-walled under warm sun).
- **Alternative pair if the owner wants more warmth:** S3 Adobe + O1 Tile, or S1 Tile room + O2 Stone.
- **Owners:** ux-designer picks the pair with the owner and writes the material brief into `Design/09-rooms.md`; the room art (`art/stage/small.json`, `art/stage/solo2.json`, the catalogue build) follows; beginner-advocate checks that players, the guitar rack and the storage corner still read clearly against the new walls (pale brick and white tile reflect a lot of light; dark gear on them is fine, white guitars may vanish).
- **Not checked:** I read text only; no photo was looked at by me. Superior Drummer's single-kit rooms were not re-examined for this section.

---

## C. Import a song, split it into stems, play along (researched 2026-12-21)

**The ask (owner):** "In the studio, I want to be able to import a song and have it split into the individual stems so that they can be used as backing tracks." Offline only, no accounts, no paid services. This section covers the **flow** only: where the command is, what is asked, progress, what comes out, practice extras, and how backing tracks are treated in headphones, recordings and exports. Separation models and their licences are researched separately and left out here.

**How sure this is.** Apple's Logic Pro guide pages and the Fender Studio Pro manual would not load in my fetch tool (only their tables of contents came through), so Logic and Studio One details come from Apple text quoted in search results and from Sound On Sound, marked as such. Several items below are only in press coverage of releases from November 2026; they may change. "Official" means the maker's own manual, help or store page.

### C.0 Where Live Room stands (from the repo, not the web)

- **No file import in the Studio yet.** No file-drop target or import function was found in `Source/Studio` (grep for `FileDragAndDropTarget`, `importFile`; I did not run the app). `Design/05-studio.md` lists import as "left out" (lines 403, 439, 851). But its help text for a **No input** track already says "A track for files: drag a song file onto it" (T10, line 1037): a promise the engine cannot back yet.
- **The song reaches each player's ears as one channel.** All Studio audio is one "Song" strip per player's mix (slot 23): one level and one mute per listener (`docs/architecture.md` section 3, table "What the Main mix volume and pan reach"). A player cannot turn up just the bass stem in their own headphones today.
- **Takes are already clean of playback.** Takes are tapped per player before any mix (`wetSink`, `drySink`, `midiSink`), so the song's playback never gets into a take's files. Export renders the mix and a stem per track from the timeline (same section).
- **Headphones-only playback exists.** The glossary has "The song plays only in headphones, not the speakers" as a mix state.
- **Words:** the glossary lists "Import" as a word to avoid for amp sounds ("Add amp sounds..."). The Studio's word for this needs a glossary decision (C.5).

### C.1 How each product does it

| Product (version, date) | 1. Command and words | 2. What it asks; default | 3. Progress, speed, keep working | 4. What comes out; the original; undo | 5. Practice extras, tempo |
|---|---|---|---|---|---|
| **Logic Pro** 11.0 (2024), 11.2 (May 2025), 13.0 (Nov 2026) | Select an audio region, then **Stem Splitter** in the region's local **Functions** menu ([SOS, Dec 2024](https://soundonsound.com/techniques/logic-pro-how-use-stem-splitter); [SOS, Oct 2025](https://www.soundonsound.com/techniques/logic-pro-how-get-best-stem-splitter); press). Greyed out with no audio selected, on Intel Macs and under Rosetta ([Apple 120406](https://support.apple.com/120406), official). | Tick boxes. In 11.0: Vocals, Drums, Bass, Other, **all ticked by default** (Apple guide via search excerpt, official; SOS Oct 2025 also mentions a "Separate All Stems" preset). 11.2 added Guitar and Piano, "up to six stems" ([Apple newsroom, May 2025](https://www.apple.com/newsroom/2025/05/logic-pro-amplifies-beat-making-on-mac-and-ipad-with-advanced-new-capabilities/), official; [SOS 11.2 review](https://www.soundonsound.com/reviews/apple-logic-pro-11-2)). Presets for common combinations. Unticked stems are summed into a submix shown at the bottom of the window (iPad guide via search excerpt, official). 13.0 adds an **"Individual Kit Pieces"** option: kick, snare, hi-hat, toms, cymbals, other percussion ([Production Expert, 2026-11-05](https://www.production-expert.com/production-expert-1/logic-pro-13-splits-drum-stems-into-kit-pieces-and-rebuilds-the-browser), press). No quality choice found. | Progress and cancel: not found in what I could read. "Typically half a minute for an average-length song" (SOS, Dec 2024); "suitably speedy" for a 3-minute song on an M4 (SOS 11.2 review). | A **summing track stack** under the source track, one subtrack per stem. The original region is **muted** "so that you can listen to the extracted stems immediately" (Apple guide via search excerpt, official). Unmuting the original lets you A/B it with the stems; the sum is "essentially the same" (SOS Oct 2025). Undo: not verified. | No "mute my part". Tempo is a separate setting: Project Settings > Smart Tempo, **"Set imported audio files to"** Keep / Adapt / Automatic ([Apple, Smart Tempo](https://support.apple.com/en-au/102165), official). The SOS author found the tempo by hand with the BPM Counter plug-in. |
| **Ableton Live 12.3** (Suite only; Sep 2025) | **"Separate Stems to New Audio Tracks"** in the context menu or the **Create** menu, on a browser file or on a clip in either view. **"Separate Stems for Time Selection"** in the Arrangement splits the clip at the selection edges first ([Live 12 manual, ch. 22](https://www.ableton.com/en/live-manual/12/stem-separation/), official). Suite only ([Ableton](https://www.ableton.com/en/stem-separation-in-ableton-live/), official). | Toggles: Vocals, Drums, Bass, Others. **"Merge to Single Track"** (only with 2 or 3 chosen). Quality: **High Speed / High Quality** (default not stated). Button: **Separate**. Starting it stops playback (manual). | Not documented: progress display, cancel, working meanwhile. High Speed "may still take several minutes on older system configurations"; Apple silicon uses the GPU, Intel and Windows the CPU; 16 GB RAM recommended for High Quality (Ableton FAQ, from search excerpt; the page refused my fetch). | A **Group Track** with one track per stem. Stems take the toggles' colours, the group the source track's colour. The source track's effects move to the group; automation is copied. The source clip is **deactivated** (press 0 to bring it back). One stem: no group. Files go to `Samples/Processed/Stems` at **44.1 kHz**; stems not chosen are saved there but not added (manual). Undo: not documented. | No "mute my part". In an **empty Set**, the Set's tempo is taken from the song (manual). Long samples are auto-warped on import by default, "Auto-Warp Long Samples" ([manual, ch. 9](https://www.ableton.com/en/live-manual/12/audio-clips-tempo-and-warping/), official). |
| **FL Studio** (online manual; version not stated) | Audio Clip menu > **"Extract stems from sample"**. Also **Tools > "Remix a song"**, also on the Welcome window: an import and split in one ([FL manual](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/playlist_stemseparation.htm), official). | Model: 4 Stems (Producer Edition) or 6 Stems (All Plugins Edition: adds Guitar, Piano). Stems to extract. **"When done": Mute source clip / Mute source track / Do nothing**; the manual advises muting. "Group playlist tracks", "Assign to new mixer tracks", **"Limit CPU usage"** ("takes longer, but your computer stays responsive"), "Safe mode". The model is downloaded on first use. | "FL Studio will be unresponsive" during extraction, which takes "minutes" for a whole song (manual). The Remix window shows its steps: Browse, "Detecting tempo...", "Splitting your track". | Each stem on a child Playlist track under the source track. Clips in Stretch mode, so tempo changes keep the pitch (manual). | **Remix a song** detects the tempo and sets the project tempo; "detection can make mistakes" (manual). The Remix window says songs may be remixed for personal use, not published without permission (manual). |
| **Studio One Pro 7 / Fender Studio Pro 8.x** | Right-click the event > **Audio** > **Separate Stems** ([SOS, Studio One Pro 7 review](https://www.soundonsound.com/reviews/presonus-studio-one-pro-7), press; the official manual page would not load). | Four stems in 7 (Vocals, Drums, Bass, Other); Guitar and Piano added in 8.2 ([Production Expert, 2026-11-25](https://www.production-expert.com/production-expert-1/7-of-the-best-new-features-in-fender-studio-pro-82), press). A "Consolidate" option is mentioned in one caption (press, unverified). | Not verified. | A **Folder Track** of stem tracks, original event muted: from a vendor blog only ([stemsplit.io](https://stemsplit.io/blog/studio-one-stem-separation)), **unverified**. | 8.1 also embeds **Moises** in the Browser: cloud and a Moises account, 10 separations a month free, up to 20 instruments ([Moises](https://www.moises.ai/products/integrations/fender-studio-pro/), vendor; [SOS 8.1 review, Aug 2026](https://www.soundonsound.com/reviews/fender-studio-pro-8-1)). Out of bounds for Live Room (accounts, cloud), but it shows the split: a quick local path and a cloud path for quality. |
| **Cubase Pro 15 / 16** (+ SpectraLayers) | **Audio** menu > **Separate Stems** ([SOS, Cubase 15](https://www.soundonsound.com/techniques/cubase-15-rebalance-remix-and-resample-made-easy), press). Pro edition only (press). No steinberg.help page found. | Cubase 15: four stems. Cubase 16 (Nov 2026): six, adding piano and guitar ([Production Expert, 2026-11-04](https://www.production-expert.com/production-expert-1/steinberg-cubase-16-adds-instrument-stacks-six-stem-separation-and-omnivocal-basic), press). Quality modes: none exposed, unlike SpectraLayers (users, [Steinberg forum](https://forums.steinberg.net/t/what-is-the-relationship-between-the-new-stem-separation-feature-and-spectralayers/1013529)). | "Runs quickly" (SOS). | Stems on their own tracks in a **new Folder directly beneath the original clip** (SOS). Original's fate: not verified. | Nothing found. |
| **Pro Tools 2026.11** (all tiers, including free Intro; Nov 2026) | **Extensions** menu > **Stem Separator**, a panel you **drag audio into**; works with no session open ([Production Expert](https://www.production-expert.com/production-expert-1/pro-tools-2026-11-adds-extensions-built-in-stem-separation-and-mpe); [audioXpress, 2026-11-06](https://audioxpress.com/news/avid-expands-pro-tools-with-new-extensions-framework-local-ai-stem-separation-and-mpe-support); press; no Avid manual found). | A menu sets how many stems, up to six: vocals, drums, bass, guitar, keys, other (press). | Not documented. Local, "requires no Internet connection" (audioXpress). | **Preview the separated parts first**, then drag the ones you want into the session or have them written to new tracks (press). The only product found that previews before committing. | Nothing found. |
| **GarageBand** (Mac 10.4.x, iOS) | **None found.** No Apple source mentions stem splitting in GarageBand; a third-party guide says none through 10.4.15 ([AppleWorld.Today, Dec 2026](https://appleworld.today/2026/12/how-to-get-separate-drums-bass-and-vocals-from-a-song-on-a-mac/)). | | | | |
| **Serato DJ Pro / Lite 3+** | Stems on a deck; no menu command. Analysis starts when a Stems function is first used, or on load with the preference **"Analyze Stems on song load"**; tracks can be prepared ahead in a Stems crate ([Serato support](https://support.serato.com/hc/en-us/articles/5700968326927-Stems-Overview), official). | Four fixed stems: vocals, melody, bass, drums. | Real time on the deck; preparing ahead costs less at play time (support). | No tracks. The top four pads turn each stem **on and off**; the bottom row adds effects (support). | Live toggles are the whole interface. A review found vocals lingering in "melody" ([Okayplayer](https://www.okayplayer.com/originals/serato-stems-review.html)). |
| **djay Pro (Neural Mix)** | On the deck, real time, on device. | The app picks the quality the device can run ([Algoriddim help](https://help.algoriddim.com/hc/en-us/articles/11640778952220), official). | Real time. | Sliders per part. | |
| **Moises** (iOS, Android, web, desktop) | Upload a song ("New" on web; help pages refused my fetch). | Stems by plan: Free vocals, drums, bass; Premium adds lead/rhythm and acoustic/electric guitar, lead/backing vocals; Pro adds drum pieces and "Hi-Fi" models ([App Store](https://apps.apple.com/us/app/id1515796612), official). | Cloud: "cannot be used offline" ([Moises help](https://help.moises.ai/hc/en-us/articles/9173509988124-Is-it-possible-to-use-Moises-offline), official; page title from search, undated). | A player with a mixer: volume and mute per stem; export mixes or stems, including the click (App Store). | **The practice set:** "Smart metronome" click synced to the song's beat; **count-in** up to 16 clicks (4 on Free); speed change with BPM detection; key change with key detection; chords; song sections detected for looping; setlists (App Store). **Complaints** (App Store reviews): uploading your own songs moved behind a paywall (Nov 2024); key and chords sometimes wrong; horns, keys and guitar lumped into "other". |
| **Moises Live** (Mac, Windows) | Runs over whatever the computer plays. | | "Runs entirely on-device", "works offline" ([Moises Live](https://moises.ai/products/live/), vendor). | No files; "mute any instrument and jam" in real time; no stem export. | |
| **StemWave** (iPad, Mac) | Add a song. | Six stems: vocals, drums, bass, guitar, piano, other. | On device, "works fully offline", "no account to create" ([App Store](https://apps.apple.com/us/app/stemwave/id6790423917), official listing). | Mute or solo any part, volume and EQ per stem; **recorded play-along takes become mixable stems** (listing). | A-B loop, slow down without pitch change, change key. One-time $9.99 after 2 free songs. The closest thing found to Live Room's idea in a practice app, but for one player. |

Also seen, not studied in depth: SpectraLayers (a separate spectral editor), Capo and Anytune (isolate by frequency and stereo position, not separate stems: [Anytune listing](https://apps.apple.com/us/app/anytune-practice-perfected/id722444976?mt=12)), and offline separators with no account (Pure Spleeter, TrackSplit, Trama, StemDeck; store or blog pages only).

### C.2 Backing tracks for a band: headphones, recording, export

| Product | How backing tracks reach ears, recording and export |
|---|---|
| **MultiTracks Playback** (worship bands, the largest band backing-track app found) | **Click and Guide are kept apart from the music by default** ([MultiTracks help](https://helpcenter.multitracks.com/en/articles/5224107-how-to-route-click-guide-to-separate-busses-in-playback), official). The accepted practice is click and guide on their own outputs, so they are heard "in your in-ears only and not in the house"; stems on separate outputs so the engineer can mix them; and "**mute the instruments you already have onstage**" ([Sweetwater](https://www.sweetwater.com/insync/start-using-tracks-in-live-worship/), via search excerpt). A "reference track" mode mutes all instrument tracks at once ([help](https://helpcenter.multitracks.com/en/articles/12734272-reference-track-in-the-playback-app), official). |
| **Fender Studio Pro, Show page** | A **Backing Track Player** plays mono or stereo files, stems included; **each stem needs its own Player**; each Player has its own outputs, Mute and Solo; dropping a file at the end of the timeline makes a new Player and a new setlist item named after the file ([Fender manual: Players](https://fenderstudiopromanual.fender.com/en/Content/Show_Topics/Show_Players.htm), official). |
| **MainStage** | The **Playback** plug-in. Sync off: the file plays at its own tempo. Sync on: it follows the concert tempo, which "can affect audio quality" ([Apple MainStage guide](https://support.apple.com/guide/mainstage/tips-for-using-the-mainstage-playback-plug-in-mstg8865d1ff/3.5/mac), official). |
| **Recording DAWs** (Logic, Live, FL, Cubase, Studio One, Pro Tools) | Stems are ordinary tracks. New recordings go on new tracks; the stems are never inside them. Assessment (general DAW behaviour, not looked up per product): every unmuted track plays in the monitor mix and goes into the exported mix; there is no "backing" kind, no per-player choice and no default that keeps them out of an export. |
| **Legal note** | FL's Remix window says remixed songs are for personal use, not to be published without permission (FL manual). Assessment: an exported mix containing an original recording's stems carries that recording. |

### C.3 Import conventions

- **Logic Pro:** drag a file into the Tracks area, or File > Import > Audio File. Shift-Command-I is the shortcut as I know it; I did not find a source to confirm it. Tempo on import is governed by the Smart Tempo setting (C.1). Apple's advice for a song with a varying tempo is to set Adapt, drag the files in, then switch back to Keep ([Apple, Importing stems with Smart Tempo](https://artists.apple.com/support/1465-importing-stems-into-logic-pro-with-smart-tempo), official).
- **Pro Tools:** an Import Audio dialog. Files that need conversion show "Required" and must be copied or converted. The **Apply SRC** options set the sample-rate conversion, which Pro Tools usually picks correctly ([Packt excerpt](https://subscription.packtpub.com/book/business-and-other/9781803248431/2/ch02lvl1sec13/importing-audio-into-a-session-with-the-import-audio-window); [UT wiki](https://cloud.wikis.utexas.edu/wiki/x/ngv_AQ); secondary sources).
- **Ableton Live:** drag from the browser or the Finder. Long files are analysed, then auto-warped to the Set's tempo by default; an empty Set takes the song's tempo when stems are separated (C.1).
- **REAPER:** Insert > Media File opens a file chooser ([Cockos wiki](https://www.cockos.com/wiki/index.php/Insert_Menu_Bar)). Media can be gathered with "Copy all media into project directory" on Save As ([Cockos wiki](https://www.cockos.com/wiki/index.php/File_Menu_Bar)). Its sample-rate handling was not verified.
- **FL Studio:** "Remix a song" on the Welcome window is the only one-step "open a song, get stems, tempo set" flow found in a DAW.

### C.4 What the products agree on (assessment)

1. **The command lives on the clip:** a right-click or Functions or Audio menu on a selected clip. Ableton also accepts a browser file. Pro Tools and FL also take a file directly (the extension panel, "Remix a song").
2. **One question:** which stems, as tick boxes, usually all ticked. Only Ableton (High Speed / High Quality) and FL (CPU limit, Safe mode) ask about speed. Nobody asks about tempo in the split dialog.
3. **The result is the same everywhere:** new tracks directly under the source, grouped (Logic's stack, Ableton's Group, Cubase's and Studio One's Folder, FL's child tracks), named after the stem, with the **original kept and muted**, never deleted. Live Room should match this exactly.
4. **Progress is the weak spot.** FL freezes; Ableton stops playback; nobody documents cancel. Pro Tools alone previews before committing.
5. **Tempo from the song** only in FL's Remix and Ableton's empty Set. Logic leaves it to Smart Tempo settings, and the SOS writer measured it by hand.
6. **"Mute my part" exists only in practice and live apps** (Moises, StemWave, Moises Live, MultiTracks, Serato's pads), always as a manual per-stem switch. **No product knows who is in the room.** No DAW has count-in, a click locked to the song, or slow-down tied to stems as one flow; Moises does, for one player, in the cloud.

### C.5 What Live Room should inherit, and what it should do differently

**Inherit (follow the conventions):**
- **I1. Two doors, one flow.** File menu "Import Audio File..." (Shift-Cmd-I, as Logic) and dragging a file onto the timeline or an empty song. Then, on any audio clip: right-click **Split into stems...**, with the same item in the Clip (or Edit) menu, since every right-click item needs a visible home. After an import, offer the split once in the help line or an empty-screen hint, never as a forced question. ux-designer sets the words with the glossary: "Import" is banned for amp sounds but is the word a Logic or Pro Tools user expects here.
- **I2. One sheet, one question.** Tick boxes for the stems the model gives, all ticked. No quality choice at first (assessment: Ableton's is the only one, and it confuses the "which is better" question).
- **I3. The result everyone expects.** A Folder named after the song, directly under the source track; one track per stem, named "Drums", "Bass" and so on, each with its own colour. The original is kept and muted inside the folder; the whole split is **one undo step**. Files are copied into the song's folder, converted to the band's sample rate on import without asking. Note that Ableton writes stems at 44.1 kHz while the band's device may run at 48 kHz.
- **I4. Tempo from the song into an empty song** (FL, Ableton). Detect the tempo and bar 1. Never time-stretch the backing by default (MainStage warns that following tempo costs quality). If the song already has takes, keep its tempo and say so in one line.

**Do differently (band-first):**
- **D1. The room pre-mutes the band's parts.** Live Room knows each player's instrument. After a split, stems the band plays live are muted, with one line: "Muted because the band plays them: Drums (Mason), Bass (John), Vocals (Yash)". Each stem track's header shows whose part it stands in for. Assessment: no product found can do this, because no other product knows who is in the room. This is MultiTracks' "mute the instruments you already have onstage", done for you.
- **D2. "Hear the original" on each phone.** One switch per player for the stem matching their instrument: off while they play it, on to learn it. It is a mute for everyone (it changes the band's arrangement), so companion-sync must decide who may flip another player's part. Practice-app parity (count-in, loop a section, slower) comes later. Slowing down needs time-stretch, which is new engine work.
- **D3. Per-player balance of stems is an engine decision.** Today the song is one channel in each player's mix (C.0). The simple first step keeps that: the Song strip carries all unmuted stems. Later, a drummer wanting more bass stem than the singer needs stems as their own sends, against the 24-slot mixer and the 8-mix limit. That is for architect.
- **D4. Splitting must never hurt the live sound.** This is a risk unique to Live Room: competitors split while nobody is playing through them, but Live Room's band monitors through the same computer at small buffers. Run the split as a low-priority background job, with progress on the folder's lane and in the shared strip, Cancel, and the rest of the app usable (better than FL's freeze and Ableton's playback stop). Pause the job, or keep it from starting, while Record take runs. audio-engine and qa-tester must measure dropouts at the band's buffer size with a split running.
- **D5. Count-in and click from the detected tempo**, with a quick check of bar 1 ("Is this the first beat?" plus a nudge). Songs not played to a click drift off the grid (SOS Oct 2025). For those, offer no click and a count-in taken from the song's own opening.
- **D6. Recommendation on the Main mix, takes and exports:**
  - **Takes: never include backing.** Already true (C.0). It keeps every take re-usable without the original, and it protects "every take kept wet, dry and as MIDI".
  - **Speakers: backing plays in headphones only by default** while recording (the existing "The song plays only in headphones" state), so open mics (vocals, acoustic guitar) do not pick it up.
  - **Exported mix: include unmuted backing by default, said plainly.** The export sheet shows a line such as "Includes 2 backing tracks from 'song.mp3'", a one-click **Leave out backing tracks**, and a short note that they are parts of someone else's recording. Exported stems include them as separately named files. Reasons: what you hear is what you export (every DAW works this way, C.2), and a band without a keyboard player that keeps the keys stem expects to hear it in the export. Leaving them out silently would make the export sound wrong with no explanation. **Muted** stems (the parts the band played) are never exported.

**Risks and gaps (assessment unless sourced):**
- **Four-stem models leave a guitar band without a guitar stem.** Ableton 12.3 and Cubase 15 offer only four; Logic 11.2, FL (6 Stems), Cubase 16, Studio Pro 8.2 and Pro Tools added guitar and piano. Moises splits lead from rhythm guitar only in paid plans. With two guitarists (Yash and John) one stem holds both parts, so "mute my part" for one of them is impossible: offer a level there, not a mute. Backing vocals stay mixed with the lead vocal for the same reason. This bears on the model choice the caller is researching.
- **Ghosts.** Bleed means a muted part is still faintly heard in "Other" (SOS: vocal details landed in Other; users on Cubase: "a huge amount of bleed"). Say so once; do not promise silence.
- **Disk.** Assessment: six stereo stems of a 3-minute song at 48 kHz in 32-bit float come to about 415 MB.
- **A promise not backed today:** the "drag a song file onto it" help text (C.0) should wait for import, under "do not draw a control the engine cannot back".
- **Vision check:** nothing here challenges `docs/product-direction.md`. It extends "the band is the unit" (D1) and "a phone per player" (D2). It touches "one tempo" (I4) and needs a new track kind with no player (the existing **No input** track fits).

**Owners:**
- architect: the background job and its priority against the audio thread; the "backing" track kind and its data; the per-player stem-sends decision (D3).
- audio-engine: sample-rate conversion on import; tempo and bar-1 detection; count-in; pausing the job during takes.
- studio-features: import, the Folder, muting the original, one undo step, the export option.
- ux-designer: the menu words, the sheet, progress and the "Muted because the band plays them" line, with the glossary.
- companion-sync and mobile-app: "Hear the original" on the phone, and who may change another player's part.
- beginner-advocate: review.
- qa-tester: a dropout benchmark during a split; an export with and without backing.

**Not verified:**
- Logic: the exact Apple wording, progress and cancel, undo (the Apple pages would not load).
- Ableton: progress, cancel, working during a split, undo.
- Studio One / Studio Pro: whether the original is muted, the folder, the dialog.
- Cubase: what happens to the original.
- Pro Tools: progress, names, placement (press only; no Avid manual found).
- Moises help pages (refused my fetch).
- The Logic and Pro Tools import shortcuts; REAPER's sample-rate handling.
- No product was run; all of this is from documents, reviews and forums.
