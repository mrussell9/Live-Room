# Desktop-phone control protocol

Written from `Source/Remote.h`, `Source/Remote.cpp` and `Assets/remote.html` as they stood on 2026-12-07; pan, mute in my mix and the limiter (`sendPan`, `sendMute`, the new `mix` and `sends` fields) added 2026-12-08 (`docs/mixes-headroom-plan.md` 1.6, `Design/04-mixer-and-phone.md` 2.2 point 6). The page uses pan and mute in my mix since 2026-12-13 (a channel's name in My mix opens its pan and M); the rest of it is rebuilt in stage 5. `station` and `notInRoom` (read-only, section 5) added 2026-12-08 with places in the room (commit `e25343d`). The built-in amp's `shape`, `board` and `states`, and `param`'s `shape`, built 2026-12-13 (`docs/nam-plan.md` 5d step P5); the page's pan and M in My mix, and its Doubler line, the same day (5e step D6). Phones send control only, never audio. Where something is not confirmed by the code it says "not verified".

## 1. Finding the room

- **Server**: `class Remote` (owned by `MainComponent`). Plain HTTP/1.1 on a `StreamingSocket`, one request per connection (`Connection: close`, `Cache-Control: no-store`).
- **Port**: the first free of 8750..8759 (`firstPort`, `portsToTry`). A test copy (`LIVEROOM_DATA_DIR` set) starts at 8751 and listens on `127.0.0.1` only; the real app listens on all interfaces.
- **Address shown on the Mac**: `Remote::address()` picks a non-loopback, non-link-local IPv4 (prefers `192.168.*`); `RemotePanel` shows it with a QR code (`makeQrCode`).
- **Bonjour**: `Remote::announce` registers `_liveroom._tcp` with TXT `locked=0|1` and the room name, only for the real app and only when the room is listed (`isListed()`). `Companion/ios` (`RoomFinder.swift`) browses for it, then shows the page in a `WKWebView` (`RoomView.swift`).
- **Room-to-room list**: JUCE `NetworkServiceDiscovery` on UDP 8749, service `liveroom-room`, description `name<TAB>1|0`. A private (unlisted) room announces nothing.
- **Password**: optional, set on the Mac (`Remote::setPassword`). Stored in `<data>/room.xml` as `sha256(salt + ":" + password)`; a new salt each time, so every phone must unlock again.

## 2. Authentication

`POST /unlock` with `{"password": "..."}` returns `200 {"ok":true,"key":"<hex>"}` (key = `sha256("key:" + hash)`) or `401 {"ok":false}` after a 700 ms delay. The phone keeps the key in `localStorage` per room id and sends it as header `X-Room-Key` on every request (`api()` in remote.html), or as query `k=` where only a URL can be given (`/shot`).

Open without a key: `GET /`, `GET /index.html`, `GET /art/*`, `GET /room`, `POST /unlock`, and `POST /cmd` with `a: "trouble"`. Everything else in a locked room answers `401 {"locked":true}`. With no password every request is open. There is no TLS; the key travels in clear on the Wi-Fi.

## 3. Identity: how a phone knows its player

There is no server-side session. The page lists the people (`/state` -> `members`), the user picks one, and the page stores that member id as `liveroom.me.<roomId>` in `localStorage`. Commands then carry `owner: <member id>` (the person) and/or `id: <member id>` (one of their instruments). The server does not check which phone sent a command: any phone can act for any player. The only server rule (`Remote::apply`) is that `owner` must be a person (`ownerId == 0`), else it is ignored. "A phone changes only its own player" is a UI convention, not enforced.

## 4. HTTP routes

All responses are JSON unless noted. `id` is a member id. Requests are read with a 2.5 s deadline and a 64 KB limit; replies are written with a 15 s deadline.

| Method, path | Params | Response |
|---|---|---|
| `GET /`, `/index.html` | | The page: `BinaryData::remote_html`, or the file named by `LIVEROOM_REMOTE_PAGE` if set (any copy, not only test copies). |
| `GET /art/<name>.png` | | Built-in artwork by `BinaryData` name, cached 1 day. 404 if unknown. |
| `GET /room` | | `{id, name, locked, listed, others:[{name,url,locked}]}` |
| `POST /unlock` | body `{password}` | see section 2 |
| `GET /state` | | The band state (section 5). Served from a cached string, no message-thread wait. |
| `GET /params` | `id` | Full description of the member's plugin: `{id, plugin, params:[{i,name,group,unit,kind:"switch"|"choice"|"knob",default,reads|options}], programs, presets, presetCount, preset, presetEdited, kit..., v, t, count, windowOpen, program, shape}`, and for the built-in amp `board` (section 7). 503 `{}` on timeout. |
| `GET /values` | `id` | The same without the descriptions: `{id, plugin, v:[values 0..1], t:[texts], count, preset, presetEdited, page, windowOpen, program, shape, kit...}`, and for the built-in amp `board` and `states` (section 7). `page` (every plugin but Superior Drummer) is the number of the page the plugin's own window shows, which only the Neural DSP plugins say, and -1 otherwise; read only, and nothing on the phone page uses it yet (architecture section 6, "The plugin's page"). |
| `GET /shot` | `id`, `k` | JPEG of the plugin's own view on the Mac, in its own window or while it stands on the Stage (max 1400 px wide), 404 if it is showing in neither. |
| `GET /kitchoices` | `id`, `box` | Superior Drummer: `{label, box, choices:[{drum,name,maker,current}]}` |
| `GET /drummap` | `id` | Superior Drummer notes, curves, hi-hat pedal, the player's own kit, `result` of the last drum change (`{tag, ok, message, ms}`), recent `hits`. Test copies add `stateReads`, `stateWrites`. |
| `GET /drumstate` | `id` | text/plain: Superior Drummer's raw settings text (developer aid, not gated). |
| `GET /drumhits` | `after` | `{seq, hits:[[number,note,velocity,choke,pedal]], pedal, pedalSeq}` read lock-free from `DrumHits`. |
| `GET /hattrace` | | `{pedal, alone, withHit, hits, lowest, highest, verdict}` (developer aid, not gated). |
| `GET /log` | | text/plain: phones seen and the last 60 requests (diagnostics, not gated). |
| `POST /cmd` | JSON body | Always `200 {"ok":true}` at once; the command is queued to the message thread with `MessageManager::callAsync` (section 6). |
| anything else | | `404 Not found` |

`/params`, `/values`, `/shot`, `/kitchoices`, `/drumstate`, `/drummap` run on the message thread through `askMessageThread` and wait up to 8 s.

## 5. `/state` shape

Built by `Remote::describeBand` on the message thread 10 times a second (`Remote::timerCallback`):

```
{ saved:[{uid,name,summary}], inputs:[names], secondInput:{wanted,open,error,channels,rate,frames,resyncs,queueMs,peaks},
  outputs:[{code,name}], plugins:{Drums:[names], Guitar:[...], ...}   (a trailing "\t" marks "advanced" choices)
  members:[{ id, name, what, canAddMic, saved, station, notInRoom,
             rig:[{id,label,type,mic,source,live,db,muted,level,input,inputRight,moduleSound,midiInput,midiInputAway,
                   plugin,loading,outs,outBuses,outBusesOn,error,errorKind,ampKind,amp,kept,edited,editedName}],
             mix:{output,outputName,db,click,level,available,mono,hearsTwoSides,limiterDb,limiting,sharers:[names],
                  sends:[{id,who,label,mine,db,pan,mutedHere,stereo,doubled,level}]} }],
  band:{ song, songs, recording, recordingBand, countingIn, exporting, takeName, elapsed, playing, position, length,
         countInBars, takes:[{id,name,seconds,when,chosen}], canUndo, message, result:{tag,ok,message} },
  studio:{...}   (test copies only: Studio::Impl::describe) }
```

`mix.sends` lists every member's instruments; it does not include the Studio channel (`studioChannelId = -2`), so a phone cannot set its Studio level.

Where a player stands (2026-12-08; `docs/architecture.md` 4.1). Both are on the player, never on a `rig` row, and both are **read-only**: there is no phone command that sets them (Stands at is on the Mac only), and no command, mix, level or take depends on them. A page that does not know them ignores them.

| Field | Meaning | From |
|---|---|---|
| `station` | The id of the place in the room the player stands at: `d1` (the drum riser) or `l1` `l2` `l3` `r1` `r2` `r3` `r4` (the floor); `""` when they are not in the room. An id, not words: the names ("Front left") are the Mac's, and a page that shows a place needs the room's table, which is not in `/state` yet. The ids belong to the room in use (`woodroom-b`; until 2026-12-10 `woodroom-a`, with other ids) and may differ in another room. | `Member::station` |
| `notInRoom` | `true` when every place of the player's kind is taken, so they have no place in the picture. They play, hear and are recorded as normal, and every command works for them as for anyone. It is not an error and must not be shown as one. Always equal to `station == ""`. | `Engine::notInRoom` |

They change when the band changes (a player is added or removed, or takes or gives up an instrument that changes the kind of place they need), when a place comes free for someone who was not in the room, and when someone is moved on the Mac. Moving a player changes nothing else in `/state` (checked by `Tests/stage_places.py`).

The player's mix (2026-12-08):

| Field | Meaning | From |
|---|---|---|
| `mix.mono` | The mix plays from a single output: its pans are kept but not used (the engine uses the centre). False with no output (`output` -1). The page shows every pan as "off" and one line "One output: pan is off." | `Engine::mixIsMono` |
| `mix.hearsTwoSides` | The player hears two sides: their own mix plays from a pair of outputs; with no mix of their own, the Main mix does. Not the opposite of `mono` (false for a player with no output chosen). Read only. (The page's line under the Doubler row goes by `mono`, section 7) | `Engine::hearsTwoSides` |
| `mix.limiterDb` | How hard the mix's own limiter is holding it down now, in dB of reduction (0 = idle). Smoothed on the Mac's meter timer. | `Member::mixLimiterDb` |
| `mix.limiting` | "Too loud: lower Mix level" shows: the limiter holds the mix down by 3 dB or more, and for 3 s after. One rule for the Mixes tab and the phones, worked out on the Mac (`Engine::updateMeters`, `Member::mixTooLoud`, `tooLoudDb`, `tooLoudHoldMs`), so a phone never needs its own timer. | `Member::mixTooLoud` |
| `sends[].pan` | Where that instrument sits in this player's mix, -1 left .. +1 right, 0 centre. Each mix has its own. A 32-bit float: 0.3 reads 0.30000001. | `Engine::sendPan` |
| `sends[].mutedHere` | Silent in this player's mix only ("Muted in my mix"). Not `rig[].muted`, which is the mute for everyone; the two are separate values. A player's own channel with `mutedHere` is what the My sound card's "Muted in your mix" reads. | `Engine::sendMuted` |
| `sends[].stereo` | The instrument reaches the mixes as two sides that can differ, read from how it is wired: a stereo pair of inputs heard straight (an audio source on `inputPair`, drums on the module's own sound), or a plugin with two or more outputs. **Limit**: the engine cannot tell whether a plugin's two outputs really differ, so an amp sim on one input with no stereo effect also reads `true` (in the band as tested, Tone King, Darkglass and Superior Drummer all do). A plain input with no plugin is `false`. **The built-in amp is exact:** `true` only while its Doubler is on (`Tests/phone_pan.py`). | `givesTwoSides` in `Remote.cpp` |
| `sends[].doubled` | The channel is the built-in amp with its Doubler on: it plays on both sides and its `pan` is kept but not used, in every mix. Read only. The page shows that pan as off, reading "doubled", with "Doubled: plays on both sides. Turn off Yash's Doubler to pan it." under it ("your Doubler" on the player's own channel); `mono` wins over it. `sendPan` still stores a pan; it is used again when the Doubler is off | `Engine::isDoubled` (the amp's own switch, `amp::Processor::doubled()`) |
| `sends[].level` | That instrument's meter as the mixes are given it: before the Main mix volume and pan, after the mute for everyone, not affected by mute in this mix (the page dims it then). The same value in every mix. Before 2026-12-08 it was the Main mix meter (`rig[].level`, which is unchanged). | `Member::sendLevel` |

## 6. Commands (`POST /cmd`, field `a`)

Dispatched by `Remote::apply`. `owner` = a person's id, `id` = an instrument's id, `db` is clamped to -60..+12, `on` is a bool. An unknown or invalid command does nothing and nothing is reported, except where a result is listed.

**Mix and rig** (used by the page):
| `a` | Fields | Effect |
|---|---|---|
| `live` | `owner`, `id` (-1 = all off) | `Engine::setActive` (which instrument sounds) |
| `volume` | `id`, `db` | `setGainDb` (main-mix volume of that instrument) |
| `mute` | `id`, `on` | `setMuted` |
| `send` | `owner`, `id`, `db` | `setSendDb`: that instrument's level in the owner's monitor mix |
| `sendPan` | `owner`, `id`, `pan` (-1..1, clamped; not a number = 0) | `setSendPan`: where that instrument sits in the owner's mix only. Refused for the song (`id` -2, which is not a member anyway) |
| `sendMute` | `owner`, `id`, `on` (missing = off) | `setSendMuted`: that instrument silent in the owner's mix only ("mute in my mix") |
| `mixLevel` | `owner`, `db` | `setMixLevelDb` |
| `mixClick` | `owner`, `on` | `setMixClick` |
| `mixOutput` | `owner`, `code` | `setMixOutput` (must be in `outputChoices()` or -1) |
| `input` | `id`, `ch` | `setInput` (clamped to the input list; -1 none) |
| `inputPair` | `id`, `left`, `right` | `setInputPair` (sources and drums) |
| `drumSound` | `id`, `module` | `setModuleSound` |
| `rename` | `id`, `name` | `setInstrumentName` |
| `amp` | `id`, `choice` (-1 hide, 0-3 Tone King colour) | room picture only |

`send`, `sendPan` and `sendMute` share their rules: `owner` must be a person (an attached instrument as owner is ignored), `id` must be a member or attachment that exists (any player's, the owner's own included); otherwise nothing happens. Each changes its one value and no other (level, pan and mute of a channel are separate). They work while the band is recorded or a mix is exported: a player's own mix is not part of the take. There is no undo for any of them, as on the Mac (Undo copy on the Mixes tab is the only undo for a mix); the Studio's undo does not reach them. They are saved with the band (`Send` in `session.xml`, scenes, saved players); a pan between two people is also remembered in `levels.xml`, a mute is not. There is no phone command for the Main mix pan: it is set on the Mac only (the Main mix is leaving the phone in stage 5).

**Plugins**:
| `plugin` | `id`, `name` ("" clears) | must be one of `pluginChoices(type)`. Nothing happens while the band is recorded or counted in (`Engine::pluginChangesAllowed`), as with `live` (docs/architecture.md section 6); the page shows why from `recording` in `/state`. Decided 2026-12-10, plugin-host builds it: the instrument keeps the outgoing plugin's settings and gets back the ones it kept for the plugin chosen, exactly as on the Mac (`Engine::choosePlugin`); choosing the plugin it already has does nothing. `rig[].kept` lists the names of the plugins it holds settings for, most recent first (names only, never the settings; absent or empty: none). There is no command to start a plugin fresh or to discard kept settings |
| `loadAgain` | `id` | a plugin that is missing or failed to load (`errorKind` in the row: `"missing"` not on this Mac, `"failed"` there but would not load, `""` otherwise) is tried again, with the settings kept for it since the band was read; nothing happens for a plugin that is running or loading. Nor while the band is recorded or counted in. When the band's file for the plugin is not there, the same plugin (format and unique id) is looked for where this Mac's scan found it. Like `plugin`, the server does not check whose instrument it is (section 9, "Not enforced"); the page offers it on the player's own instruments only |
| `param` | `id`, `i`, `v` 0..1, `shape` (optional) | `setValueNotifyingHost`, automatable parameters only. For the built-in amp, a `shape` that is not the amp's `shape` now does nothing (section 7: the list it was drawn from is out of date). Without `shape` it works as it always has; other plugins ignore it |
| `preset` | `id`, `n` | Neural DSP preset file, or Superior Drummer kit preset. Settings that would be lost are kept first (`Engine::keepEdited`): those that match no preset, and a preset changed since it was loaded. The instrument's `rig` row then has `edited` true and `editedName`, the preset they were edited from ("" if they matched none), never the settings; the Mac's player screen offers to put them back (`Engine::putEditedBack`); there is no phone command for that yet. Settings still exactly as a newly chosen plugin arrived with are not kept (nobody changed them). During a take (`Engine::presetLoadAllowed`, decided 2026-12-11; docs/architecture.md section 6): an amp's or effect's preset is loaded as always (a guitarist changes preset between verse and chorus); a Superior Drummer kit preset does nothing while the band is recorded or counted in: the command gives no result, so the page greys the kit's preset arrows and name and each place's Change and drum list while `recording` or `countingIn` is set in `/state`, says "Not while recording: press Stop first." under them (the Mac's words for a kit's Preset then), and shows the same words if one is tapped anyway; the kit's levels and an amp's or effect's presets are not greyed |
| `program` | `id`, `n` | `setCurrentProgram`. Keeps nothing first: a plugin does not say whether its settings were changed since a program was chosen (docs/architecture.md section 6) |
| `window` / `windowClose` | `id` | opens/closes the plugin's own window on the Mac. A plugin has one editor (`Source/PluginEditors.h`): opening its own window takes it from the Stage, and it stays in that window until the window is closed. `windowOpen` in `/values` is that window only. `window` does nothing while the plugin is showing on the Stage (a phone does not rearrange the Mac's screen under the person at it; `/shot` and `click` reach the plugin where it shows), and opens the window as before when the plugin is not showing anywhere |
| `click` | `id`, `x`, `y` 0..1 | clicks inside the plugin's own view on the Mac: in its own window, or where it shows on the Stage |
| `analyse` | `id` | opens Mantra and presses its "Start analysis" button by pixel check |

**Band members**:
| `addMember` | `type` (Drums/Guitar/Bass/Keys/Vocals), `acoustic` | new person. Never refused because the room's places are full: the player is then `notInRoom` (section 5) |
| `attach` | `owner`, `type` or `"source"`, `acoustic` | extra instrument, microphone or audio source |
| `detach` | `id` | removes an attachment |
| `addSaved` | `uid` | brings a saved member back |
| `renameMember` | `owner`, `name` (max 40) | |
| `saveMember` | `owner` | |
| `removeMember` | `owner`, `save` | |

**Superior Drummer** (`id` must host it; result in `/drummap.result` matched by `tag`):
`kitLevel` (`box`, `db`), `kitDrum` (`box`, `drum`), `padNotes` (`box`, `pad`, `notes`, `take`), `padLearn` (`box`, `pad`, `note`, `choke`, `keep`), `padCurve` (`box`, `points:[[x,y]...]`), `padDefaults` (`box`, `what`: `curve` | `notes`), `padLevel` (`box`, `pad`+`db` or `pads`+`by`), `padHat` (`follow` | `at:[...]` | `reset`), `kitPad` (`add:{name,box,notes}` | `move`+`box` | `remove`). `padCurve` on another instrument plugin sets one curve for all notes (`Engine::setVelocityCurve`). `kitLevel`/`kitDrum`/`preset` give no result. `kitDrum` and a kit `preset` do nothing while the band is recorded or counted in (`Engine::presetLoadAllowed`: Superior Drummer would read samples from disk during the take); `kitLevel` is still applied.

**Record screen** (`bandCommand`; result in `/state.band.result` matched by `tag`):
`bandRecord` (`Studio::recordBand`; a second press within 1 s is ignored), `bandStop`, `bandPlay` (`id` optional), `bandChoose` (`id`), `bandRename` (`id`, `name`), `bandDelete` (`id`), `bandUndo` (`name`: only undoes "Delete <name>" if that is the last edit), `bandDismiss`, `song` (`name`: switch tab), `songNew` (`name`), `songRename` (`name`), `countIn` (`bars` 0..4). While recording, everything except record/stop/dismiss is refused with a message; while exporting, likewise. Names are cleaned by `typedName` (one line, max 60).

**Diagnostics**: `trouble` (`text`): page error, logged to `/log`; allowed without a key.

### Test aids: available only in a test copy (`LIVEROOM_DATA_DIR` set)

These are ignored by the real app. They also cannot be reached from another machine because test copies listen on 127.0.0.1.

| `a` | Fields | Effect |
|---|---|---|
| `studio` | `do`, ... | `Studio::Impl::command` (below) |
| `drumWriteFile` | `id`, `file` | replaces Superior Drummer's settings text from a file |
| `plainMember` | | adds a plugin-less vocals member |
| `scene` | `n` (-1 = add) | add or recall a scene. **Only in a test copy** (a developer aid in `Remote.cpp`; the installed app's phones have no scene command). In the code (`Engine::sceneRefusedNow`; a test copy also has `pretendTake` {`on`}, which makes the engine answer as during a take): while the band is recorded or counted in, a recall that would change a player's plugin, the players themselves, who is live or (decided 2026-12-11; built, `Tests/plugin_edited.py` part 7) Superior Drummer's kit is refused whole and `Engine::notice` says why; any other recall works as always (docs/architecture.md section 5). Adding a scene is always allowed |
| `drumHit` | `note`, `vel`, `choke`, `ms` | as if a kit note arrived (`DrumHits`, `HatTrace`) |
| `drumPedal` | `at`, `ms` | as if the hi-hat pedal moved |
| `midiInput` | `id`, `device` | `setMidiInput` ("" none, "*" all) |
| `ampAdd`, `pedalAdd` and the amp's other aids (`amp::testCommand`) | `file`, `name`, ... | Neural Amp Modeler's files and boards, for `Tests/amp_band.py`. The answers are read with `GET /amps` (a test copy only): `lastPedal` carries `replaced` (the band had the file already and its copy was written again), with `known` and `knownAs`; `lastAdd`, the amp sound's and cab's answer, carries it too; `reference` and `mac` are this Mac's reference cost and model, and each sound, each pedal and each answer has `timed` and `beside` beside its `cost` (the file's figure as measured and the reference's beside it; `cost` is what counts: `docs/nam-plan.md` 5d section 15c); each amp shows `doubler`, `doublerAttacks`, `doublerTurns` and `doublerDistanceMs` (the Doubler's switch, the struck notes and turns of Spread it has taken, and how far behind the second take stands, 0 while off: for the first guitar in the room), and each amp's `boardsPassed` counts boards handed back unplayed because a later one had been asked for |
| `midiFrom` | `device`, `note`, `vel` | `testMidiFrom` |
| `secondInput` | `device` or `file` | open a second device, or write `testSecondInput()` to a file |
| `deviceLost` | | `testLoseDevice` |

`studio` `do=` commands (`Studio.cpp`, `Impl::command`): `play`, `stop`, `record`, `locate {pos}`, `countIn {bars}`, `punch {from,to,on}`, `loop {from,to,on}`, `arm {member,on}`, `tracksFor {member}`, `new {name}`, `open {name}`, `save`, `undo`, `redo`, `undoRaw`, `resetCounters`, `bandPlay {on}`, `bandTempo {bpm}`, `click {on}`, `tempo {bpm,beats}`, `chooseTake {clip}`, `removeClip {clip}`, `removeTrack {track}`, `split {clip,at}`, `fades {clip,in,out}`, `set {track|clip,name,value}`, `addTrack {member,name,kind,source}`, `addClip {track,file,start,length,offset}`, `addMidiClip {track,start,length,notes}`, `automation {track,parameter,points}`, `addEffect {track,plugin}`, `removeEffect {effect}`, `moveEffect {effect,by}`, `bypassEffect {effect,on}`, `openEffect {effect}`, `addOutputs {track,pairs}`, `addBus {name,master}`, `output {track,bus}`, `send {track,bus,db,on}`, `addFolder {name}`, `removeFolder {track}`, `setParent {track,folder}`, `moveTrack {track,to}`, `colours {by,scheme}`, `export {folder,from,to,stems}`, `newSong`, `switchSong`, `renameSong`, `closeSongTab`, `moveSongTab {name,to}`, `recordBand`, `removeBandTake {take}`, `chooseBandTake {take}`, `audition {member,note,vel}`, `clearMessage`, `signal {member,mode,period,delay,level,frequency}`, `notes {member,delay,notes,messages}`, `midiLog {member,clear|file}`, `capture {seconds,always}` / `{file}`, `device {block}`, `deviceNudge`, `deviceClose`, `deviceOpen`.

## 7. Polling and update model

The page polls; there is no push. `poll()` in remote.html: every 200 ms (250 ms while a plugin screen is open, 120 ms while a knob is dragged, 1000 ms when the page is hidden). `/room` every 15th tick, `/state` every tick when no plugin screen is open (every 4th tick otherwise), `/values?id=` every tick on a plugin screen. The drum screen polls `/drumhits` every 180 ms. Slider commands are throttled to one per 70 ms per control (`postSoon`), and the page ignores the server's value for 1.2 s after a touch (`free`/`hold`) so it does not jump back. Because the server state is rebuilt only at 10 Hz, a change shows up on the phone 0-100 ms plus one poll later.

**Simultaneous changes.** The Mac is the source of truth and every command carries a whole value, not a step: the last command to arrive is what stays, whether it came from a phone or the Mac, and every phone reads it on its next `/state`. Commands from one phone run in the order they arrived (`callAsync` keeps order). A drag that loses commands on the Wi-Fi ends where its last command put it. A phone that slept or lost the Wi-Fi reads the whole current state on its first `/state` back; nothing is replayed. A body that is cut short or not JSON changes nothing. The page's own rules keep a dragging finger from fighting the server: one command per 70 ms per control and the server's value ignored for 1.2 s after a touch. The same rules hold for `sendPan` and `sendMute`: the page's pan bar and M (My mix, a channel's name tapped) send one command per 70 ms and ignore the server's pan for 1.2 s after a touch, as the faders do. Checked by `Tests/phone_pan.py`. For the built-in amp's pedals, see `shape` below: a turn from a list that is out of date is not done, so two phones and the Mac cannot land a knob on the wrong pedal; checked by `Tests/phone_pedals.py`.

**Planned (2026-12-09, `docs/stage-photoreal-plan.md` 9.5; not built): the Stage's pedal close-up.** On the Mac, a pedal's knobs and switches in the room will set the same plugin parameters that `param` sets, with the same call. No new command and no new field: a phone on that plugin's screen reads the change at its next `/values`, the Stage reads a phone's change at its own next read (a few times a second; 30 times a second for the pedal in close-up), and the last write stays, as above. The Stage will ignore what it reads back for a control while that control is being dragged, as the page does. The Stage's turns can be undone on the Mac (the last one only); a phone's cannot, as today. To be confirmed by a test when it is built (companion-sync).

**Transpose on Neural Amp Modeler (built 2026-12-12, `docs/nam-plan.md` 5c).** No new command and no new field. `/params` lists it last in the amp's Levels group as a `choice` of 25 (`options` "-12" to "+12" with "0" in the middle, `unit` "semitones"), and `param` sets it with `v = n / 24`, as any choice. A pick is one change; the page must not send the values in between. **Who may change it:** any phone through `param`, by convention the player's own (section 3); it is the player's setting, so loading a preset neither brings nor moves it, and a scene puts it back. It may be changed during a take. **A phone shows it before the Mac's own amp page has its control. That is accepted only while the build is not deployed** (`docs/nam-plan.md` 5c section 12): with the installed app, a guitar must never be lowered from a phone with nothing on the Mac saying why.

**Pedals of the band's own on Neural Amp Modeler (`docs/nam-plan.md` 5d).** The engine is built and reviewed (5d sections 15 and 15a); `shape`, `board`, `states`, `param`'s `shape` and the page's part below are built (2026-12-13, step P5; `describeBoard` in `Remote.cpp`, `Assets/remote.html`; `Tests/phone_pedals.py`). A player's amp has a board of up to four pedals: the Boost and up to three made from `.nam` files of real pedals. No new command:

- **The parameters.** The amp is made with parameters for three places (for each: On, Drive, Tone, Blend, Level). A place's parameters are in `/params` and `/values` only while a pedal stands in it, and only the knobs that pedal has; the rest are not automatable, so they are left out of both lists and `param` does nothing for them. The Boost's three (Boost, Drive, Tight) move from the group `Pedals` to `Pedals / Boost` and are left out while the Boost is off the board. A place's group is `Pedals / <the pedal's name>`, so the page as it is draws one card for each pedal under Pedals.
- **`shape`** (in `/params` and `/values`, every plugin): a number that changes whenever the names, the groups, which parameters are listed or the board's order change without the plugin changing (`amp::Processor::shape()`, which goes up on a change of order since P4a). 0 for every plugin but this one; absent only when the instrument has no plugin. **For this amp it is told above a base that is that amp's alone** (`shapeFor` in `Remote.cpp`: the graph node it plays in and the second the app started, times a million, plus the amp's own count): the amp's count starts again at 0 in every new amp (the app started again, another plugin and back), where the same board may give out its places in another order, and a phone that slept across that must never find the number it had. A whole number under 2^53; compare it for equality only. **The page asks for `/params` again when it changes**: a pedal swapped for another with as many knobs changes neither `plugin` nor `count`, and the old words would stand over the new pedal's values.
- **`board`** (in `/params` and `/values`, for this plugin only): the board in the order the sound passes through it, `[{boost, name, colour, state: "playing"|"loading"|"missing"|"unreadable"|"noRoom", on: <i>, knobs:[{kind: "drive"|"tone"|"blend"|"level"|"tight", i}]}]`. `colour` is the pedal's paint by its id in the art's table (`racing-green`), `""` for the Boost and for a pedal not on this Mac. `on` and `knobs` are the `i` of the pedal's switch and knobs, the same parameters `/params` lists under its card (`Pedals / <name>`), and are left out while those are hidden. The page draws the Pedals cards in `board`'s order (the list itself is in the places' order, the Boost first).
- **`i` names a place, never a pedal.** The amp's parameters are fixed when it is made, so `p1On` to `p3Level` keep their `i` whatever stands on the board. A pedal keeps its place only while it stays on the board in one sitting: moved, it keeps it; but settings that bring a board afresh (the app started, a band opened, a preset or a scene with other pedals) give out places in the board's order, so the same pedal can be in another place tomorrow. **A phone keeps nothing about a pedal by `i` or by place beyond the `shape` it read it under.** Which pedal a place holds is said by the group's name in the `/params` of that `shape`, and by `board`. The cards of `/params` come in the pool's order (the Boost, then places 1 to 3), which after a move or a load is not the board's order; only `board` is in the board's order.
- **On a `/values` whose `shape` is not the list's**, the page draws none of those values, asks for `/params`, and draws again.
- **`param` carries `shape`** (optional; the page sends it for this plugin): the `shape` the phone's list was read under. When it is given and is not the plugin's `shape` now, the desktop does nothing and says nothing; the phone's next `/values` does not fit its list, it reads the list again and the player turns the knob again. Without this a knob turned on a list a moment old lands on whichever pedal now stands in that place (a scene or a preset gives out places in the board's order); both sides are on the message thread, so the check is exact. A `param` without it works as before. **Accepted:** a turn sent in the moment between a change of the board and the phone's next read is lost, even for a pedal that kept its place; a phone reads `/values` four times a second on that screen.
- **What has no card, and what has a card that does nothing.** A pedal the band does not have (its file and its look are not on the Mac) has every parameter hidden: no card, and its settings are kept untouched in the band's file. A pedal the band has that is passed by (no room, or its file has gone) keeps its card, and its switch and knobs do nothing: `board`'s `state` is what lets the page say why and grey it. `board` leaves out `on` and `knobs` for an entry whose parameters are hidden.
- **A pedal's `state` can change with no change of `shape`: `/values` carries `states`** (for this plugin only; not in `/params`, whose `board` has each `state`). The `state` of each entry of `board`, in `board`'s order, as it is at that read. A file found again, a copy written again (below), room freed, a board that has finished loading: none of them changes a name or which parameters are listed, so `shape` stays and the page would never ask for `/params` again. The page greys or wakes a card by `states`; a `states` whose length is not `board`'s is treated as a `shape` that does not match.
- **What the page says** (`Assets/remote.html`, the glossary's "Not playing"; never red). Under a pedal's name: "Not playing: not on this computer" (`missing`), "Not playing: its file could not be read" (`unreadable`): only the name and the reason, no knobs, as the Mac draws no knobs for it; "Not playing: computer at its limit" (`noRoom`): its switch and knobs dimmed and still working, as on the Mac (Design/07 A17.9). `loading` and `playing` say nothing. A pedal the band does not have keeps a card in its place on the board with its name and "Not playing: not on this computer". Under the last card: "Adding and moving pedals is on the computer: Yash's gear, Neural Amp Modeler, Pedals, Edit pedals." (A17.10). The Mac's own words for the same states are longer and offer Find the file... and Try again, which a phone does not have.
- **For a moment `/values` is ahead of the sound.** While a new board is being built (tens of milliseconds, more when several are in the queue) the parameters are already the new board's and the sound is still the old one's: the audio thread holds the old board's switches and knobs until the dip.
- **Who may change what.** A pedal's switch and knobs: any phone through `param`, by convention the player's own (section 3). What is on a board and in what order, and making, changing, saving and deleting pedals: the Mac only. **Adding a file is the Mac's too, and no phone command reaches it.** A file the band already has, added again on the Mac, changes nothing a phone lists (the pedal keeps its name, look and knobs); if its copy in Live Room's folder was damaged or gone it is written again (`replaced` in the engine's answer to the Mac's page: `amp::PedalAdded`, and `amp::Added` for an amp sound or a cab) and every amp that has it reads it again in one dip: on a phone a card that did nothing works again, told by `states`, with no change of `shape`. A saved pedal deleted on the Mac is taken off every board that has it (5d 7.5): its card goes at the next `shape`. A preset holds its board, so `preset` may change a board; a pedal for which the band's computer has no room, or whose file is not on the Mac, is passed by and `board` says so.
- **Simultaneous changes** follow the rule above: the last write stays. The Mac's page reads a phone's change at its next read and a phone reads the Mac's at its next `/values`.

**The Doubler on Neural Amp Modeler (`docs/nam-plan.md` 5e). In the amp and the engine since 2026-12-13 (`457e041`, `93d28ab`): the two parameters are listed and the three `/state` fields below are sent. The page uses them since step D6 (2026-12-13): the pan in My mix and the line under the Doubler row. Nothing of it is deployed.** A second take of what the player plays, on the other side, as loud as the first (the owner, by ear: "Ours, equal loudness."). No new command:

- **The parameters.** `/params` lists two more in the amp's Levels group, after Transpose: "Doubler" (id `doubler`, a `switch`, off at the start) and "Doubler spread" (id `doublerSpread`, a `knob`, 5 to 20 ms, 6 at the start, its text in ms: how far behind the second take plays; a value below 5 is taken as 5). `param` sets them, as any parameter; nothing changes in `Remote.cpp` or the page for this. (Until 2026-12-12 Spread was planned as a placing, 0 to 10; the owner chose Neural DSP's way, where it is a time. The id, `doublerSpread`, is the same; nothing was ever written or listed with the old meaning.)
- **`sends[].doubled`** (read only, in every mix's row for that instrument; section 5): the channel is a doubled amp. It plays on both sides and its `pan` is kept but not used, in every mix. The page shows that pan disabled, its read-out "doubled", and under it "Doubled: plays on both sides. Turn off Yash's Doubler to pan it." (the glossary's words; "your Doubler" on the player's own channel). When the mix is on one output, `mono` wins: the read-out is "off" and the line is the mix's "One output: pan is off.". A touch on a pan that cannot act changes nothing and lights its read-out for 0.6 s. `sendPan` still stores a pan for it; it is used again when the Doubler is off.
- **`sends[].stereo`** is exact for this amp: true only while it is doubled, false while its Doubler is off (what a phone read before the amp had two outputs). For every other plugin it is still "has two outputs".
- **`mix.hearsTwoSides`** (new, read only, one for each player, beside `mix.mono`): the player hears two sides. True when the player's own mix plays from a pair of outputs; with no mix of their own, when the Main mix does (`Engine::hearsTwoSides`, the same answer the Mac's amp page uses). It is not the opposite of `mix.mono`, which is false for a player with no output chosen. The page's line under the Doubler row in the amp's Levels, "Not heard in your headphones: one output" (`Design/07-built-in-amp.md` A3b), shows while the Doubler is on and the player's own mix plays from one output, that is on **`mix.mono`**, not on `hearsTwoSides` alone: `hearsTwoSides` is false with no output chosen too, and then the Mac says nothing about the Doubler either (its amp page: "Yash can't hear the Doubler: one output"; its Mixes tab: "One output: pan is off and Yash can't hear the Doubler · choose a pair in Hears through"; D7, `f28f9f7`). The player it asks is the one whose instrument the amp is. A page that does not know it ignores it.
- **Proposed, for the owner (`docs/nam-plan.md` 5e, section 12):** the phone shows this amp's Levels group as "Before and after the amp". Only the shown name would change; the group's id stays `levels`, so nothing that finds the group by its id moves.
- **A mix on one output** (`mix.mono`): its owner hears the played take alone, the same guitar as with the Doubler off. The page has nothing to do for that; it may say so.
- **Who may change it:** any phone through `param`, by convention the player's own (section 3). It is the player's setting: a preset neither brings nor moves it, a scene puts it back. It may be changed during a take.
- **A phone will list it as soon as the engine has it.** As for Transpose, that is accepted only while the build is not deployed: no deploy before the Mac's amp page has the control and the engine has its rules for a mix on one output.

Results: `/cmd` returns before the command runs. Commands that need an answer carry a `tag`; the phone watches `band.result.tag` (`/state`) or `result.tag` (`/drummap`).

## 8. Errors and reconnect

- Network errors are caught; the page keeps polling on the same timer. After 4 s without a `/state` it shows "Cannot reach Live Room from this phone yet (...). Still trying..."; once a band is shown, a "lost" bar appears after 2.5 s without contact (8 s while a Superior Drummer change is pending).
- `401` on `/state` switches to the password screen and polls every second.
- A different room id at the same address resets the page's memory (`memoryOf`).
- Page script errors before the first state replace the screen and are reported with `a: "trouble"`.
- Server: `SIGPIPE` is ignored and `SO_NOSIGPIPE`/3 s send timeout are set per connection, so a phone that drops cannot crash or stall the app. A message-thread query that takes over 8 s returns `503 {}`.
- Inside the iOS app, the page can call `window.webkit.messageHandlers.liveroom.postMessage({do: "haptic"|"tick"|"bump"|"rooms"})`.

## 9. Phone versus desktop

A phone can change: which instrument is live, each instrument's volume, mute, input, plugin, plugin parameters, presets and programs, the player's monitor mix (sends: level, pan and mute in that mix; mix level, click, output), adding/removing/saving/renaming members and attachments, Superior Drummer kit and pads, recording the whole band and managing band takes and songs (tabs), the count-in.

Desktop only (no phone command): master volume, the Main mix pan, where a player stands in the room (Stands at and its undo; a phone only reads `station` and `notInRoom`), main output, audio device settings, tempo and click on/off for the band (`setBpm`, `setClick` are test-only via `studio`), scenes and the setlist (test-only via `scene`), the Studio's per-track recording, editing, effects, buses and export, the old direct-to-WAV recorder, plugin scanning and the advanced plugin option, the room's name, listing and password, the Studio channel's level in a monitor mix. Planned (section 7): what is on Neural Amp Modeler's pedal board, and making, saving and deleting pedals, are the desktop's; a pedal's switch and knobs are ordinary plugin parameters.

Not enforced: any phone can send commands for any player (section 3), and in a room without a password anyone on the network can.
