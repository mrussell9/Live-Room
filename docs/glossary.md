# Glossary

One word per thing. Use these in everything a person reads: labels, menus, help text, messages, the phone page. The design source is `Design/02-direction.md` section 9.

## Words on screen

| Use | Means | Do not use |
|---|---|---|
| **Player** | A person in the band | Member, musician. The button is "Add player" |
| **Instrument** | One sound source a player has (kit, guitar, microphone) | Rig, attachment |
| **Channel** | An instrument's strip in a mix | |
| **Live / Standby** | Whether an instrument is sounding. One rule, everywhere (the owner's word, 2026-12-11): choosing an instrument (its piece in the equipment room, its row in Gear, its row on the card, the phone) makes it the player's live one, and their others go to standby. A microphone or audio source is always live. Nothing changes while a take is recorded ("Not while recording: press Stop first."). Standby only mutes: no mix level changes. The live room draws everything a player has live, their microphone beside their instrument, and nothing on standby; the equipment room draws standby instruments faded | Off, Activate |
| **Scene** | A saved setup of the band (who is live, plugins, levels, mixes) | Preset (that word is for plugins) |
| **Setlist** | The ordered list of scenes | |
| **Song** | A Studio project: timeline, tracks, takes. Also the caption of Record take's song menu (Stage and Mixes toolbars): the song the take is recorded into; its help says "Record take records into this song", and New song... opens a field reading "New song's name" (owner's review, 2026-12-08) | Project; "Into" (the old caption: it did not say into what) |
| **Song** (group) | On the Mixes tab, in a player's mix: the group head over the Song strip, which sets how loud the song's playback is in their headphones (beginner-advocate, 2026-12-08; it was "Room") | Room, Playback group |
| **Take** | Everything recorded by one press of Record take | Pass |
| **Wet** | A track recorded as heard, after the player's plugin | "as it was recorded" |
| **Dry** | A track of the raw interface input; it plays raw and takes its own effects | |
| **MIDI** | A track of the notes played; it plays through the player's plugin | |
| **Output track** | A track recording one output pair of a drum plugin | |
| **Bus** | A track that other tracks output into or send to | Return, aux, group |
| **Song master** | The last track of a song; everything passes through it | Master, Main |
| **Main mix** | The live mix feeding the main outputs. A take records each player's own tracks, not this mix; recorded tracks play back at their player's Main mix level and pan (pan: 2026-12-08). An instrument's level in it is set only on the Mixes tab with the Main mix chosen, and never changes anyone's headphones. Its overall level is the Output master | Main, Mix level; "in every mix" for a level |
| *Name*'s **mix** | A player's headphone mix | Personal mix, monitor mix |
| **Mixes** | The tab with the Main mix and each player's mix (Cmd 2; View > Mixes): the one home of every level in them | "Mixer" or "Mixer tab" in visible text (code keeps `MixerPanel`, `cmdMixer`); the Studio's **Song mixer** is the only mixer |
| **Mix** (link) | The small headphones link in a player's marker header, on a player with a mix of their own: opens the Mixes tab on *Name*'s mix, changing nothing else. Its hover title is "*Name*'s mix". Always neutral grey: when the player has no headphones chosen, the orange line **No headphones chosen** under it is the one warning (one orange thing per problem) | Headphones (the word; the icon shows them) |
| **Output master** | The one level, meter and limiter in the shared strip | Master |
| **Output** | Where a mix or track plays | Plays from |
| **Click** | The metronome | Metronome |
| **Record take** | The one record action | Record Band |
| **Effects** | Plugins on a track or channel | FX, inserts |
| **Mix** (menu) | The Mixes toolbar's mix selector when the buttons cannot all show their whole names: one menu reading "Mix: *Name*'s mix", listing the Main mix and every player's mix | "Choose mix", a cut name ("Gui…") |
| **Headroom** (design word; not shown) | The space above a Mixes fader, in the strip's own colour to the top of the strip | |
| **Pan** | Where a channel sits between left and right in one mix: the bar above each fader on the Mixes tab, its own in the Main mix (the room's speakers, and where its takes play back) and in each player's mix (their headphones). Read-out **Centre**, **L30**, **R100** (C, L 30 and R 30 are accepted when typed); one small "Pan" caption names the row at the left of the first strip. Not on the Song strip. Reads **off** when the mix plays from one output (owner's request and the beginner-advocate's review, 2026-12-08) | Balance, panorama, "pan knob"; a bare "C" on the Mixes tab; "L 30" with a space on screen |
| **pan off** | A pan that cannot act because the mix plays from one output (same sound in both ears): each pan's read-out says **off** in dim grey, and the header band says once "One output: pan is off · choose a pair in Hears through" (Main mix: "... in Output"). The stored value is kept (2026-12-08) | mono (on the strip), Disabled, N/A |
| **Muted in this mix** | The Mixes tab's **M**, in a player's mix only: that player stops hearing the channel; nobody else's mix changes and its level is kept. Lit blue M, the words "Muted in this mix" in blue above the pan; help line "Muted in *Name*'s mix"; on the phone "Muted in my mix" (on one's own instrument "Muted in my mix: only you don't hear it"; with standby "standby · muted in my mix"). A player's own instrument muted in their own mix shows **Muted in your mix** on their Stage marker and their phone's My sound card. With muted for everyone as well, the strip reads "Muted for all / + this mix". The only bare M on the phone. Copied by Copy mix from (cleared when copying from the Main mix); kept in scenes; not kept for a player who leaves and returns (2026-12-08) | Mute (alone, for this), solo, "muted here" |
| **Muted for everyone** | The Stage marker's M: nobody hears the channel, in the room or in any headphones. On the Mixes tab it is shown, never set: "Muted for everyone ›" in mute blue with a link underline above the pan, and on the plate, both links to the Stage; the strip's own M stays unlit, and a click on it opens "Unmute for everyone (on the Stage)" / "Also mute in *Name*'s mix". On the phone the button reads **Mute for everyone** (card) or **Mute me** (dock), never a bare M | Muted (alone, on the Mixes tab) |
| **Too loud: lower Mix level** | The orange words on a player's pinned Mix strip while that mix's limiter holds it down 3 dB or more (and 3 s after), above its **Lim** light, which is the shell's Output master light for that mix; meanwhile an orange dot on that player's mix button, and the same words above My headphones on their phone (2026-12-08) | Limiting, clipping, gain reduction; "turn it down" (it did not say what to turn) |
| **More me** | One control that raises a player's own channels against the rest in their mix (Mixes toolbar) | |
| **Hears the click** | The tick in the Mixes toolbar, in a player's mix: whether that player hears the click when it is on. Dimmed while the band's click is off (nothing written after it; its help says to press K). When the toolbar is short it is drawn as its tick and a metronome, the name in its hover help. The Stage's **Click** turns the band's click on and off | Click (for this tick, so the two are not confused); "(click is off: K)" after it |
| **Marker** (design word; not shown) | A player's entry in the band strip under the room (since the photoreal Stage, 2026-12-08; before that a panel in a lane on the floor): their name, the Mix link, and per instrument a live light, M and a meter, with a warning line when something is missing | Name plate |
| **Band strip** (design word; not shown) | The one row of markers under the room picture on the Stage, in the order the players stand; it scrolls sideways when full (`Design/03-stage.md` P3). While a player's screen is open it is one thin row: name, warning dot, M, meter (S2) | Lane, marker lane |
| **Place** | One player's fixed place in the room (`Design/03-stage.md` Q1). The **Drum riser** takes a drummer; every floor place takes anyone who is not a drummer, so places have no kind on screen. There are eight places: the Drum riser, **Front left**, **Back left**, **Front middle left**, **Front middle right**, **Back right**, **Middle right** and **Front right** (2026-12-10). Names say where, never what for; left and right are as you see the band in the live room. "Middle", not "Centre" (the pan read-out). Code: `station`; its parts are `spot`s, never shown | Station, spot, position, slot; "guitar and bass place", "singer place", "Middle left" (read as the middle of the left side; gone 2026-12-09) |
| **Stands at** | (Gone from Gear, the owner's word, 2026-12-11.) A player's place is changed by dragging them in the live room onto a lit place; undo puts them back. Only the picture changes, never the sound | Position, Seat, Move to |
| **Not in the room** | A player with no place, because every floor place is taken or (a second drummer) the drum riser is: they play, hear and record as normal, with no gear or name tag in the room. Shown in grey, never orange: "Not in the room: every place is taken." / "Not in the room: the drum riser is taken." They take a place as soon as one comes free. An instrument a place has no spot for reads "Not shown in the live room" in Gear (2026-12-08; words 2026-12-09) | Hidden, overflow, not shown (for a player), "room full" |
| **Name tag** | The small label on the floor at a player's place in the room: identity stripe, name, and a dot when they have a warning. Click selects (and shows that player's place), drag moves (live room only). In the live room every player in the room has one; in a player's view only the other players in frame do (2026-12-09) | Label, badge |
| **Live room** | (The owner's word, 2026-12-11; it was "Whole room".) The Stage's home screen: the room the band plays in, a still picture of the whole band, head-on at the kit, with a name tag on every player. It shows whenever nobody is selected, and while Add player is open or a player is dragged. Also the button at the start of a player's screen that goes back to it; Escape and a click on the Stage tab do the same where the plugin lets the key through. VoiceOver: "The live room." (`Design/03-stage.md` revision S, 2026-12-10) | Home, overview, "all players" |
| **Direct** | The sound of an instrument with an input and no plugin: as it comes in, with no amp or effects. It shows where the plugin's name would be (the Sound card, the player card, the sidebar). Help: "Direct: the instrument as it comes in, with no amp or effects." Always with the grey line "As it comes in, no amp or effects" under it (U2) In the plugin list the no-plugin row is called Direct (for drums and keys, which need a plugin, "No plugin") (the owner's word, 2026-12-11) | Dry, bypass, no plugin, DI |
| **Keep a copy for later** | The link below Remove in Gear: "Keep a copy of Yash for later". Puts the player, with all their gear and sounds, in Add player's list, to add back later. Changes are kept by themselves: it is never needed to keep them (2026-12-11; it was "Save player") | Save player, export, back up |
| **Not shown in the equipment room** | The line at the foot of the equipment room for an instrument it has no place for: it has three places, so a fourth instrument is not drawn, and is chosen in the sidebar (2026-12-11) | Hidden |
| **A player's screen** (design word; not shown) | What slides in over the Stage when a player is clicked: the header, **Gear** (with the plugin beside the sidebar when it is opened), and the thin band strip (revisions S, T and U). On screen it is called by the player's name. Escape and the back button step back one level: the plugin, then Gear, then the live room; the back button names where it goes ("Yash's gear" whenever the plugin shows, else "Live room" or "Studio"), and the help line is built from it ("Click Yash's gear, top left, to go back to the equipment room, or press Escape"). While the plugin shows, the Sound card's button reads **Close** *plugin name* and does the same (U2). Beside a plugin too wide for the place beside it (Superior Drummer at 1440), Gear folds to a strip that reads **Yash's gear** sideways; a click brings it out over the plugin (U3) | Rig, close-up, *Name*'s place (as a view) |
| **Gear** | The view of one player in the equipment room, with the sidebar beside it where everything of theirs is chosen: instruments, plugin, input, headphones, name. Every instrument stands in a place of its own with its amp and pedals; the chosen one is outlined. A click on a player opens it. It replaces "Player settings" (revisions T and U) | Player settings, rig, setup, inspector |
| **Sound** | The heading of the plugin's card in Gear; the plugin itself opens beside the sidebar from the card, the room's amp or kit, or a double-click on a player in the live room. The thing itself is still "the plugin": **Open Archetype Nolly X** (**Open plugin** where the name does not fit), "Choose a plugin" (2026-12-10). The card beside it: **Gear**, when the strip has room for it on every card (2026-12-11). No Gear / Sound switch in the header any more (2026-12-11) | Plugin (as the name of the view), tone, editor |
| **The equipment room** | The picture behind Gear, the same for every player, with their own gear at the front. What is behind is "just scenery" and is never chosen from (2026-12-10) | Store, shop, gear room, backstage |
| **How it looks (picture only)** | The pictures an instrument can have in the rooms, inside its row in Gear. After a choice: "Only the picture changed. The sound is the same.", until the plugin, the preset or the amp changes (2026-12-10; 2026-12-11) | Model, skin, guitar (as if it were another instrument) |
| **Put *plugin* back** | On the Sound card: the plugin that was replaced last, with the settings it had. In the plugin list, any plugin whose settings are still there says "settings kept" (2026-12-11) | Undo, revert, restore |
| **The sound changed** | After a plugin is chosen, on the Sound card and at the top of the open plugin list: "The sound changed: Archetype Nolly X." with the way back under it, "Put Tone King Imperial MKII X back, with the settings it had" (2026-12-11) | Now plays through |
| **Put my edited *preset* back** | Under Preset in Gear and first in the preset menu, after a preset was loaded over one that had been changed. Until then the menu says "Your changes to Yikes are kept, to put back". Kept until the plugin changes or Live Room quits (2026-12-11) | Undo, restore, unsaved changes |
| **Finish later** | Leaves the adding of a player while something is missing. They stay in the band, and what is missing stays orange. When sound has come in it reads **Done** (2026-12-10) | Skip, close |
| **Play something: the bar should move.** | Said to a new player who has all they need, until sound comes in. Only then "Sam is ready to play." (2026-12-10) | Ready (before any sound) |
| **No amp or effects: the plain sound** | What **No plugin** means for a guitar, bass, microphone or audio source. Keys and drums: "No sound yet" (2026-12-10) | Bypass, dry, clean |
| **Own window**, **Open full size** | The header's button that opens a plugin in a window of its own. While the Stage draws the plugin smaller it reads **Open full size**, and its help line says by how much: "Superior Drummer 3 is drawn at 62 % here." A plugin shows in one of the two, never both: "Superior Drummer 3 is open in its own window. It is still playing." **Bring it to the front**, **Show it here** (2026-12-10) | Pop out, detach, editor |
| **Make live** | The underlined link at the right of a standby instrument's row in Gear, where "● Live" stands on a live one; a click anywhere on the row does the same. Its row says "standby" in grey under the name. On the live room card the standby light's help is titled "standby · Make live". After a switch the sidebar says "Yash now plays the acoustic. The electric is on standby. **Back to the electric**" until the next action (U2, 2026-12-11) | Activate, enable |
| **Pedals** | The pedalboard in front of a guitar or bass amp. In the room it is a picture; the real pedals are in the player's plugin (2026-12-10) | Effects (that word is for Studio plugins), stompbox |
| **Load it again** | Loads a plugin that failed once more, with the settings it had. "If it fails again, choose another." (2026-12-10) | Retry, reload, Choose it again |
| **Footswitch** | The switch on a pedal that is pressed with the foot. A word of the phone's; the desktop shows the plugin itself (2026-12-10) | Stomp, engage, bypass ("Bypass on" says the opposite of what it does) |
| **Band tempo** | The position of a delay pedal's Sync in which the echo follows the song's tempo in the toolbar. The plugins say Daw, DAW and App (2026-12-10; the phone is to follow) | Daw, App, host, host sync |
| *Name*'s *instrument* **is silent** | What is said when its plugin could not be loaded: first that it makes no sound, then why, then **Load it again**. During a take: "Press Stop, then load it again." Keys, drums and vocals "are silent" (2026-12-10) | Plugin error, failed to instantiate |
| **Squeeze** | A compressor pedal's main knob on the phone, on all three amp plugins: "Evens out loud and quiet notes." (2026-12-10) | Comp, Compression, ratio |
| **Toe**, **Heel** | The two ends of the wah pedal's travel (2026-12-10; as on the phone) | Up, down |
| **House gear** (design word; not shown) | The room's own kit, left on the drum riser when no drummer is in the band. Since 2026-12-09 it is the only house gear: free floor places show bare floor (the combos, empty keys stands and throne are gone) | |
| **No players yet** | The band strip's words while the band is empty, with "+ Add player" beside them; the room shows only its own gear (photoreal Stage, 2026-12-08) | Empty band, No members |
| **Add a drummer here** | The pill on the free drum riser; every free floor place has **Add a player here**. In the live room with nobody selected every free place shows its pill (quiet once two or more players are in, full when pointed at); its help line says "Anyone but a drummer can stand here." A click opens Add player with that place chosen, and the sheet says "Stands at: *Place* (the place you clicked)" (2026-12-08; 2026-12-09) | "Add a guitarist or bassist here", "Add a keyboard player here", "Add a singer here" (gone 2026-12-09) |
| **Not shown in the live room** | Gear's one grey line for an instrument the player's place has no spot for ("Not shown in the live room: it is on standby. Only what is live is shown there." (2026-12-11: only what is live is drawn); "... the drum riser shows only a kit and a microphone. ..."; "... a place shows a keyboard or a guitar with its amp, not both. ..."). One that is live adds "It plays and records as normal."; one on standby does not (2026-12-11). For a guitar or bass whose sound has no amp, **Amp shown** reads **None**, its help "This sound has no amp, so no amp stands at this place." (2026-12-09; "The room's amp" went with the house combos) | Hidden; "The room's amp" |
| **Add, then another** | The Add player sheet's second button (Shift Return): adds the player and keeps the sheet open for the next, the room staying on the whole band. Recommended, awaiting the owner (2026-12-09) | Add more, Add and new |
| **No mix of their own** | The grey line under a strip entry's header for a player past the eighth (Live Room carries eight player mixes). Help: "Live Room can carry eight player mixes, and they are all taken. *Name* hears another player's mix or the Main mix." No dot: how it is, not a fault (beginner-advocate, 2026-12-09) | No mix, Mix unavailable |
| **Credits** | The window (Live Room > Credits...) listing the free models and pictures the room is built from, their makers and licences | Attributions, Licences |
| **Hears through** | The headphone output a player's own mix plays from: the control in the Mixes toolbar when their mix is chosen (and, once, in the Add player sheet). Unset, it reads **No headphones chosen** (the same words in the toolbar, the header band and the Add player sheet), and the player's marker has the orange line **No headphones chosen** (its Mix link stays grey). Shown only in the Mixes toolbar (and the header band's warning): not in the header's facts, not under the Mix strip In the Add player sheet the same menu is called **Headphones** (2026-12-10) | Monitor output, Plays from; "Off" or "Nowhere yet" for an unset output |
| **own** (tag) | Marks a player's own channels on the Mixes tab, in their mix: the plate's player line reads only "own" there (the group head names the player), or "standby own" on standby (just "standby" if both do not fit). Never cut. Its help begins "<Name> hearing themselves: ..." | me (confused with More me) |
| **Electronic kit not chosen**, **Keyboard not chosen** | What drums or keys played over MIDI say when nothing is chosen to play them from; the link and the menu read **Choose your electronic kit**, **Choose your keyboard**. Any other instrument: "No MIDI device chosen" (2026-12-11) | No drum kit chosen (read as if the kit in the room, or Superior Drummer, were missing) |
| **Outputs 5-6 not connected** | The orange line on a player's card, and their Headphones row, when the audio device that plays now does not have the outputs chosen for them. The foot: "Yash hears nothing: MacBook Air Speakers has no outputs 5-6. Connect the audio interface, or **choose other headphones**". The choice stays, and works again when the interface is back (2026-12-11) | Unavailable, invalid output |
| **The take was kept** | First in the message when a recording stops by itself: "The take was kept. Recording stopped: the audio device changed." With nothing in it: "Nothing was recorded. Recording stopped: ..." (2026-12-11) | What was recorded has been kept |
| **No headphones chosen** | The orange line on a player's marker when their mix plays from no output (they hear nothing); a click opens their mix on the Mixes tab with the Hears through menu open. Worded like "No input chosen" | "Hears nothing: choose Hears through" |
| **Will not be recorded**, **Not being recorded** | A live instrument that Record take would leave out (no input, electronic kit or keyboard chosen), said in the help line before a take (Stage, Mixes) and during one (every tab), with the next step: "Priya's keys will not be recorded: no plugin chosen. Choose a plugin"; "... are not being recorded: no plugin chosen. Press Stop, then choose a plugin." It never stops a recording (`Design/03-stage.md` S3.1; both 2026-12-10) | Unarmed |
| **No sound: device not connected** | At the top of the window when the audio interface has gone. The foot says the rest, on every tab, after six seconds: "Nobody can hear anything: the audio interface is not connected. Sound comes back by itself when it is connected. **Pick another**" (opens Audio settings). Anything that is not an interface is called by its name: "MacBook Air Speakers is not connected." (2026-12-11) | Device error, no audio device selected |
| **1 left out**, **1 to fix** | The orange sign beside Record take, and beside the clock during a take. **Left out:** instruments the take does not record at all. **To fix:** the same sign when a plugin that failed or is missing is among the problems; that player is in the take, but silent: "Yash's electric will be silent in the take: the plugin failed to load." For drums and keys played over MIDI also "What they play is still kept."; not for the others until that is tested. A click opens the list **What needs fixing**. It never stops a recording (`Design/03-stage.md` S3.1, 2026-12-10) | Warning, not armed |
| **Back to saved** | Brings the band back to the current scene as it was saved | Revert |
| **Amp shown** | Which amp, with its pedalboard, stands in the room for an instrument ("Matches the plugin" when the plugin decides; Tone King's colours read "Red combo", "Cream combo" and so on; "No amp"). A place shows one amp: the live instrument's. The pedalboard follows the amp's plugin and no pedal is ever shown as on (2026-12-08; board 2026-12-09) | Amp in room |
| **Preset** (caption) | Beside the plugin, in the sidebar: the plugin's preset. The header's Sound and Preset menus are gone (2026-12-11) | Plugin (as a caption) |
| **Inspector** | The Studio's panel with the details of what is selected (I). The Stage and Mixes have none | Properties |
| **Neural Amp Modeler** (**NAM** only where a row is too narrow) | The amp built into Live Room (Design/07 A1). Offered first to guitars and basses. Plays amp sounds and cabs the band adds. Its plugin-list line: "Built in · plays .nam amp sounds" ("Built in · no amp sounds yet" while the band has none) (2026-12-12) | Live Room Amp, "Built-in amp" as a name, "our amp" |
| **Amp sound** | One `.nam` file: a recording of one real amp at one setting. The band's, chosen on the amp's Amp page: ‹ name ▾ ›. Empty: **No amp sound yet** (never orange) (07 A5, A6) | Model, capture, profile, tone |
| **Cab** | One `.wav` file: a recording of a speaker cabinet through a microphone, chosen on the Cab page. **Cab off**: the amp sound plays without one. The Cab page's help says "(other apps call these IRs)", once (07 A4) | IR, impulse response, cabinet sim |
| **Add amp sounds...**, **Add cabs...** | Adds files the player has, from a chooser or dropped on the page. Each is checked, named, given a look (**How it looks (picture only)**) and added with **Add N sounds**; Live Room keeps its own copy (07 A7) | Import, load, upload |
| **Pedals**, **Amp**, **Cab** (the amp's pages) | Neural Amp Modeler's three pages, a short chain in signal order (Pedals -> Amp -> Cab). A part that is off reads **Pedals off** / **Cab off**. Turning a page changes no sound (07 A3) | Tabs, sections, FX |
| **Boost** | The pedal on Neural Amp Modeler's Pedals page; knobs **Drive** and **Tight**, and a footswitch | Overdrive, TS |
| **Gain**, **Volume**, **Presence** | On Neural Amp Modeler: how hard the guitar hits the amp; how loud the amp is, with no change to the grit; the very top of the sound | Drive (that is the Boost's), Master |
| **Gate** | Silences hiss and hum between notes: a knob and a switch in the amp's strip, read in dB | Noise gate, threshold |
| **Input level**, **Output level** | The amp's strip: what arrives (a meter with its good zone, and a knob that makes the instrument louder or softer before the amp) and the last level, matching this amp to the player's other sounds. Shown in small capitals in the strip. Not **Input** (the sidebar's choice of the interface's input) nor **Output** (where a mix plays) | In, Out, calibration |
| **Find the file...** | For an amp sound or cab the band's file names but this computer does not have: the right file is known by its contents, whatever it is called (07 A9) | Relink, locate |
| **Save as a new preset...**, **Save changes to** *name* | For the band's shared amp presets (07 A8). Saving over a preset another player is on asks first, naming them: **Save for everyone** / **Save as a new preset** / **Cancel** | Overwrite, store |

Wet, Dry and MIDI are shown as plain text, never as chips that look like buttons.

## Words for things that no longer exist

Removed by the one-home revision (2026-12-07, `Design/02-direction.md` section 2). Do not use them in visible text; if one turns up, the thing it named is gone.

| Do not use | It was | Say instead, if anything |
|---|---|---|
| **Room** (the Mixes group head over the Song strip) | The head of the group that holds the song's playback in a player's mix, until 2026-12-08 (it read as the room's speakers) | **Song** |
| **Into** (Record take's caption) | The caption of Record take's song menu, until the owner's review of 2026-12-08 | **Song** |
| **Lane**, leader line (design words) | Where markers stood on the floor and the lines joining them to the gear, until the photoreal Stage (2026-12-08) | The band strip; name tags |
| **Perform**, **Edit** (as Stage modes), "Lock levels in Perform", "Locked while performing" | The Stage's two modes and the level lock | Nothing: there is one Stage |
| **Inspector** on the Stage or the Mixes tab | Their right-hand panels | **Gear** (Stage); nothing (Mixes) |
| **Output to mixes**, **Open Main mix**, "Level" section on the Stage | Level rows in the Stage inspector | The **Mix** link; the Mixes tab |
| **Send overview** | The Mixes tab's grid of every channel in every mix | The Mixes tab, one mix at a time |
| **Wide**, **Narrow** (strip width) | The Mixes tab's width switch | Nothing: the width is automatic |
| **Sends** (on Mixes strips) | Bars on Main mix strips for each player's mix | *Name*'s **mix** |
| **Back to Main mix** | A button in the Mixes header band | **Main mix** (the selector), key 0 |
| "Choose another output on the mix's strip" | Where a mix's output was | "Choose another in Hears through" / "Output" (Mixes toolbar) |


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
