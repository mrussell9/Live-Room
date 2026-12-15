# The phone's controls for any plugin

By companion-sync, 2026-12-14, at the owner's request: the best way for a player's phone to control **whatever** amp or effect plugin they have, not only the five with screens made for them. The technical side only; the product-researcher is surveying other products and which plugins are popular, separately (`docs/competitive-research.md` when it lands). Nothing is built. Nothing on the audio thread changes.

## 1. Where things stand

**What the phone gets today** (`Source/Remote.cpp` `describePlugin`, `Source/PluginParameters.h` `shownParameters`; `docs/protocol.md` sections 4, 6, 7):

- `/params` lists every automatable parameter except JUCE's "MIDI CC" ones: index `i`, `name` (`getName (80)`), `group` (the plugin's own parameter groups joined with " / "), `unit` (`getLabel`), `kind` (switch, choice of 3 to 64, otherwise knob), `default`, and either `reads` (the text at 0, 0.5, 1) or `options`. Plus `programs` (up to 512 names when the plugin has more than one), the Neural DSP preset files (`presets`, from `Source/Presets.*`) and Superior Drummer's kit presets.
- `/values` gives every value and its text, polled 4 to 8 times a second while the screen is open.
- `param` sets one value (`setValueNotifyingHost`, message thread); `preset` loads a preset file; `program` calls `setCurrentProgram`.

**What the page does with it** (`Assets/remote.html`):

- **The generic screen** (`arrange`, `control`, about line 1776 and 1871): finds `Preset Previous`, `Preset Next` and `Bypass` by name; files the rest by the plugin's groups into tabs and cards (a group path's first part is the tab, its last the card; a long flat list headed by "... Section Active" switches is folded under them; a plugin with no groups gets pages of twenty); a card's first "Active" switch goes in its heading; common first words are cut from the names inside a card. Controls are an On/Off button, a segmented choice (up to 4), a menu, or a full-width slider. Every parameter is reachable; nothing is chosen for the player.
- **The `programs` list is not used by the page at all.** The `program` command exists, but a plugin whose presets are VST3 programs (TONE3000, below) shows no preset bar. Only the Neural DSP preset files and Superior Drummer kits get one.
- **The five screens** (`SCREENS`, line 5302): each is a JavaScript function that looks parameters up by exact name (`P('Rhythm Channel Volume')`) and draws them with a shared set of parts: `knob` (looks: plain arc, `chicken` pointer, `dome`, `bar`), `slide`, `flip`, `stepper`, `labelled`, `panel`, `stomp`, `sectionHead`, `treadle`, `equaliser`, `micPad`, `knobRow`, the big read-out while dragging, the felt ticks (`turn`). Anything a screen does not draw goes to a **More** card on the tab its group belongs to (`leftovers`), so nothing is ever out of reach. Sizes: Tone King about 140 lines, Darkglass about 270, Nolly about 200, Mantra about 640, Superior Drummer about 1,500 (mostly its kit, read from its settings text, not from parameters).

**What the shared parts already prove:** the hand-built screens are, for the most part, a list of *which parameter, which part, what label, which tab, in what order*, plus a few rules (Nolly shows only the chosen amp's knobs; Tone King dims the channel not chosen and the delay times not in use). That is data. What is not data: Mantra's EQ curve where a point and a bar move the same parameter, its harmony voice pairs, its scale keyboard, and all of Superior Drummer.

### 1.1 What the plugins on this Mac report (checked 2026-12-14)

A test copy built in `build-drums`, its own data folder in the scratchpad, a made-up band (no band data read), output muted, run once through the lock (`runwhenfree.sh`), stopped by its PID; afterwards no `Live Room` process was running. It scanned this Mac's plugins itself and loaded each on a player with no input. Counts are what `/params` lists:

| Plugin | Listed | Knobs / switches / choices | Groups | Presets the phone can reach |
|---|---|---|---|---|
| Archetype Nolly X | 161 | 111 / 37 / 13 | 23, flat ("Clean Amp", "Crunch Amp", ...; "Clean EQ" ...) | 239 preset files |
| Tone King Imperial MKII X | 100 | 65 / 29 / 6 | 18, nested ("Amp Section / ToneKing Imperial MKII Amp") | 128 preset files |
| Darkglass Ultimate | 98 | 61 / 25 / 12 | 16, nested | 141 preset files |
| Mantra | 202 | 128 / 52 / 22 | 30, nested three deep, one starts with a version ("1.1.0 / Correction / Sculpt") | 244 preset files |
| TONE3000 | 42 | 23 / 19 / 0 | **none** | 128 programs, of which 8 are named and 120 read "(empty)"; **none reachable from the page** |
| Neural Amp Modeler (built in) | 17 | 12 / 4 / 1 | 4 ("Levels", "Pedals / Boost", "Amp", "Cab") | none |

What that says about a plugin nobody wrote a screen for:

- **Names can be code.** TONE3000 names its parameters `toneBass`, `gateThreshold`, `spreadWobbleEnabled`, gives no groups and no units on most of them, and several read raw `0.0000` to `1.0000`. The generic screen shows them as two pages of twenty with those names. Splitting the words (`tone Bass`) is enough to recognise most of them.
- **One plugin can hold several amps.** Nolly has four amps of six to nine knobs each, and a choice `Amp Type` whose options (Clean, Crunch, Rhythm, Lead) match its groups' names ("Clean Amp", ...). Tone King has two channels whose knobs begin "Rhythm Channel" and "Lead Channel", and a choice `Amp Channel Select` reading Rhythm, Lead. Words alone would find four Gain knobs; the choice's options tell which one sounds.
- **Amps do not agree on words.** Tone King has no knob called Gain (its channel Volume is the gain); Darkglass has Drive, Blend, Master, Level and a second "Unlinked" set of tone knobs; TONE3000 has no gain at all (a capture's gain is fixed). Recognition by word is right often, not always.
- **Presets differ in kind.** Neural DSP keeps files Live Room reads itself; TONE3000 uses VST3 programs (named "(empty)" when unused); others keep `.vstpreset` files in `/Library/Audio/Presets/<maker>/<plugin>` or `~/Library/Audio/Presets/...` (on this Mac only the Neural DSP folders exist), or keep presets only inside their own window.

### 1.2 What JUCE can tell a host about a hosted plugin

Checked in `third_party/JUCE` (the `juce_audio_processors_headless` module):

| Wanted | Available | Notes |
|---|---|---|
| Groups | `getParameterTree()`: VST3 units, AU clumps | Already used. Many plugins give none (TONE3000) |
| A stable key for a parameter | `HostedAudioProcessorParameter::getParameterID()`: the VST3 `ParamID` as a string; the AU parameter id | VST3 requires a plugin to keep a parameter's ID across versions (saved automation depends on it), so an ID survives a rename or a reordering where a name or index may not. The built-in amp's parameters have their own IDs (`AudioProcessorParameterWithID`). `AudioPluginInstance::getParameterID (int)` is deprecated; cast the parameter |
| Name, unit, kind, value text | `getName`, `getLabel`, `getNumSteps`, `isDiscrete`, `isBoolean`, `getText`, `getValueForText` | Already used. VST3's `shortTitle` is not passed through by JUCE (`getName` returns the title whatever the length asked for) |
| Bypass | `getBypassParameter()` (VST3 `kIsBypass`) | Better than finding "Bypass" by name |
| Programs | `getNumPrograms`, `getProgramName`, `setCurrentProgram` (VST3 program lists, `kIsProgramChange`; AU factory presets) | Already in `/params`; unused by the page |
| Preset files | `getVST3Client()->setPreset (MemoryBlock)` / `getPreset()` load and make `.vstpreset` data | AU: `.aupreset` is a property list of the state (members use VST3 only, `docs/architecture.md` 6) |
| What a parameter *is* | Nothing: no "this is the gain" in either format. `getCategory()` only says gain meter, input/output gain, and so on, and few plugins set it | So any "main knobs" page is either guessed from words or written down by someone |

## 2. The choices compared

| | (a) Automatic screen | (b) Profiles as data files | (c) Presets first | (d) The combination recommended |
|---|---|---|---|---|
| What it is | The Mac recognises amp words in names and groups, builds a short main page, the rest behind | One file per plugin says which parameters, which pages, which labels and which shared drawing parts | The phone's first view is the preset list; knobs secondary | Presets on top for every plugin; a profile if there is one; otherwise the automatic page; always the full list behind |
| Any plugin, day one | Yes | No: only those with a file | Yes, if the plugin exposes presets a host can reach (TONE3000's programs yes; a plugin with presets only in its own window no) | Yes |
| How good for a known plugin | Fair: right words most of the time, wrong labels some of the time (1.1) | As good as today's hand-built screens | Good for changing sound between songs, nothing for "a bit more gain" | As (b) where there is a file, as (a) elsewhere |
| Supporting one more popular plugin | Nothing to do | A file, written with the plugin loaded; no code, no app release if read from the data folder | Nothing | A file |
| Effort (agent-days, rough) | 3 to 5 | 6 to 10, most of it converting three screens and proving they did not get worse | 2 to 4 (programs: 1; `.vstpreset` files: 2 to 3) | 12 to 18 in all, in steps that each stand alone (section 7) |
| Main risk | A knob labelled Gain that is not the gain; trust lost | Plugin updates rename things; a file goes stale | Many plugins' presets are not reachable | The sum, but each part degrades to the next (profile out of date: automatic; nothing recognised: the full list) |

**Pinning knobs by hand** (the option the owner is not sold on) is not recommended as a feature of its own. It returns below as one thing a profile can do (a band's own file in the data folder, section 4.4), with no new phone screen and no new command, so it costs nothing to keep open.

## 3. Recommendation

Do (d), in this order of what the phone shows for one player's plugin:

1. **The preset bar for every plugin that has presets a host can reach.** Neural DSP files as today; VST3 programs (named ones only, "(empty)" and blank names left out) through `program`; `.vstpreset` files in the standard folders through a new loader on the Mac. Changing preset between songs is the most common thing a player does with an amp on stage; it should not depend on anyone having written anything.
2. **A main page**, "Amp" for a guitar or bass and the plugin's own word otherwise, with at most eight controls: from the plugin's **profile** if Live Room ships one or the band's data folder holds one and it matches the plugin as loaded; otherwise **built automatically** on the Mac (section 5); otherwise none (the phone opens on the full list, as today, and says nothing apologetic).
3. **All controls**, always: today's generic screen, unchanged in what it reaches, plus a search field for plugins with more than about forty controls. This is the guarantee that nothing is ever out of reach, the same promise `leftovers` makes today.

Why this order and not one of the others alone:

- (a) alone guesses for plugins we know perfectly well. (b) alone leaves every unknown plugin with today's list. (c) alone gives no "a little more gain" and fails for plugins that keep presets to themselves.
- The automatic page and the profiles produce the **same thing**: a layout naming parameters, pages and parts. One renderer on the phone draws both; the automatic page is "a profile the Mac wrote itself". So the work is shared, the automatic page improves every time the renderer does, and a person writing a profile for a new plugin starts from what the Mac guessed (section 6).
- The Mac, not the phone, resolves profiles and guesses. The Mac is the source of truth, already holds the parameters, can check a profile against the plugin actually loaded, can be tested from Python against `/params`, and the same answer can later serve the Mac's own screens (a "main knobs" strip in Gear for a plugin with no screen of its own) without a second implementation.

## 4. Profiles: the data format

### 4.1 Where they live

| Folder | Who writes it | Read |
|---|---|---|
| `Assets/phone-controls/*.json`, compiled in (`juce_add_binary_data`) | Live Room's team: one file per supported plugin | Always |
| `<data folder>/Phone controls/*.json` | The owner or the band, by hand, or a later "Keep this layout" on the Mac | If present; a file here wins over a shipped file for the same plugin |

A test copy has its own data folder, so it sees only shipped profiles unless a test puts one in. Read on the message thread when a plugin is assigned (files are a few kilobytes; nothing is read per request), and again when the folder's files change (checked on the existing 10 Hz timer by modification time, no file watcher).

### 4.2 What a profile says

```json
{
  "profile": 1,
  "match": { "name": "Tone King Imperial MKII X", "maker": "Neural DSP", "versions": ">=1.0" },
  "pages": [
    { "id": "amp", "title": "Amp", "main": true,
      "show": [
        { "part": "slide", "param": "Amp Channel Select" },
        { "part": "panel", "title": "Rhythm channel", "dimUnless": { "param": "Amp Channel Select", "is": ["Rhythm"] },
          "row": [ { "part": "knob", "look": "pointer", "param": "Rhythm Channel Volume", "label": "Volume", "say": "Rhythm volume" },
                   { "part": "knob", "look": "pointer", "param": "Rhythm Channel Treble", "label": "Treble" },
                   { "part": "knob", "look": "pointer", "param": "Rhythm Channel Bass",   "label": "Bass" } ] }
      ] },
    { "id": "pedals", "title": "Pedals", "from": ["Wah Section", "Pre FX"] }
  ],
  "home": "amp"
}
```

- **`param`** is the parameter's name as the plugin gives it. The Mac also records each one's `id` (1.2) the first time the profile resolves on a real plugin; the shipped file carries both (`"param": "Rhythm Channel Volume", "pid": "1234"`) once written with the plugin loaded. The ID is looked up first and the name is checked against it; a name alone is accepted for hand-written files.
- **`part`** is one of a fixed list, the parts the five screens already share: `knob` (looks `plain`, `pointer`, `dome`, `bar`; `bi` lights from the middle), `slide`, `flip`, `stepper`, `buttons`, `menu`, `fader`, `eq` (a list of bands), `micpad` (per mic: across, back, on), `treadle`; containers `panel`, `pedal` (today's `stomp`), `section` (today's `sectionHead`, with its whole-row switch); and `row`. Nothing else: a profile cannot draw what the shared parts cannot.
- **Rules** a profile may give, the ones the five screens use: `showUnless`/`dimUnless` on a choice's option or a switch (Nolly's chosen amp, Tone King's channel, the delay's times against its note lengths), `upsideDown` for a switch that means on by its low value (Nolly's amp/cab link), and `label` and `say` (the big read-out's words) in plain language (`docs/glossary.md`).
- **`from`** fills a page with whole groups of the plugin, drawn by the generic cards. Every parameter a profile does not place goes to **More** on the page its group belongs to, then to All controls, exactly as `leftovers` does now.
- **`main: true`** marks the page that opens first and whose controls are the player's "main" ones.
- **No colours, logos, badges or pictures.** A `pedal` takes one of Live Room's own neutral tints by number, never a maker's colour (section 4.3).
- **`custom`**: a page may name one of a short list of drawings that live in `remote.html` because data cannot express them (`mantraEq`, `mantraHarmonies`, `mantraScale`). Superior Drummer is not a profile at all.

### 4.3 Trademark care

Plugin names, maker names and parameter names in a data file are fine: they say what the file is for (as `pluginsFor` and `Source/Presets.*` already name them). A maker's trade dress is not to ship: no makers' colours, logos, lettering or pictures in a shipped profile or in the parts it uses (`docs/amp-looks-plan.md` sections 11.5 and 16). Today the phone page draws the three Neural DSP screens in their makers' colours (`TONEKING_SKIN`, the `.nolly` and `.dgu` styles, the "Imperial MK II" badge, `/art/toneking_*.png`). When those screens become profiles, those looks are **not** carried into `Assets/phone-controls/`. If the owner wants them on his own Mac, they go into the local Looks pack (`<data folder>/Looks/phone/`, amp-looks Phase 2) as an optional skin the page applies when present; a release has none. That is the owner's point 4 below.

### 4.4 Pins, if ever wanted

A band's own file in `<data folder>/Phone controls/` can say no more than `{ "match": {...}, "base": "auto", "main": ["Delay Mix", "Reverb Mix"] }`: the automatic page with those controls added to it. That is pinning, written as a file. If the owner later wants it from the phone, it is one Mac command that writes such a file; the protocol and the page stay as they are. Not planned now.

### 4.5 When a profile does not fit the plugin loaded

On assignment the Mac resolves every `param`. A control whose parameter is missing is left out (the rest of its row and panel stays). If the main page loses more than a third of its controls, or `match.versions` does not cover the plugin's `PluginDescription::version`, the profile is not used: the automatic page stands in, `/log` gets one line ("Phone controls: tone-king.json does not fit Tone King Imperial MKII X 1.1.0: 4 of 11 missing"), and `/params` says `layout.from: "auto"` with `layout.note` for tests. A player never sees a half-broken screen and never sees an error for this.

## 5. The automatic page (built on the Mac)

`Source/PluginControls.{h,cpp}` (new, plugin-host), message thread, worked out once when a plugin is assigned and kept with the instrument until it changes:

1. **Clean the names.** Split `camelCase`, `snake_case` and hyphens (`toneBass` to "Tone Bass", "Overdrive-1" to "Overdrive 1"); drop group parts that are version numbers ("1.1.0"); drop a first word every parameter in a group shares when showing inside it (as the page already does).
2. **Find the section switches.** A switch named "... Active", "Active ...", "... On", "... Enabled", or the plugin's bypass (`getBypassParameter`).
3. **Find the alternatives.** A choice whose options match the names of groups (Nolly's "Amp Type": Clean, Crunch, Rhythm, Lead against "Clean Amp" ...) or the first words of parameters in one group (Tone King's "Amp Channel Select": Rhythm, Lead against "Rhythm Channel ..."). The main page then shows that choice and only the chosen alternative's knobs (`showUnless`), as the hand-built Nolly screen does.
4. **Give roles by words**, preferring the group that looks like the amp ("Amp", "Preamp", "Amp Section", a group holding three or more of bass, middle and treble), over pedal and effect groups: `gain` (gain, drive, overdrive), `bass`, `middle` (mid, middle, low-mids, high-mids), `treble`, `presence`, `volume` (master, volume), `level` (output, output level), `input` (input, input gain), `gate` (threshold, with its switch), `reverb` and `delay` (their mix or amount, with their switch), `bypass`. One parameter, one role; the first in the plugin's order wins.
5. **Build the page** only if at least three of gain, bass, middle, treble, presence and volume were found: those knobs in that order, then input and output level, then gate, reverb and delay as a switch with one knob each. At most eight controls. Labels are the cleaned names, not the role's word, so a guess that is wrong still says what the plugin calls it ("Volume", not "Gain").
6. **Otherwise no main page.** The phone opens on presets and All controls.

Applied by hand to the dumps in 1.1: TONE3000 gives Input, Bass, Mid, Treble, Output and Gate (no gain: correct for a capture); Nolly gives the Amp Type choice and the chosen amp's Gain, Bass, Mid, Treble, Presence, Master; Tone King gives the channel choice and the chosen channel's Volume, Treble, Bass (no gain, correctly labelled Volume); Darkglass gives Drive, Bass, Low-Mids, High-Mids, Treble, Master and Level, and cannot tell its "Unlinked" set from the other (a profile can). This was worked through on paper against the dumped lists, not run.

## 6. Protocol changes (`docs/protocol.md` to be updated when built)

All additive; a page that does not know a field ignores it, and an old page goes on working.

| Where | Field or command | Meaning |
|---|---|---|
| `/params`, each `params[]` | `pid` | The parameter's ID (1.2), a string. `""` where the format gives none |
| `/params`, each `params[]` | `label` | The cleaned name (5.1). `name` stays the plugin's own |
| `/params` | `layout` | `{ from: "profile" \| "auto" \| "none", file, note, home, pages: [{ id, title, main, show: [...] }] }`, the profile or the automatic page resolved to indices: every `param` in it is replaced by `i`. The page draws `layout` and puts every parameter not in it into More and All controls |
| `/params` | `programs` | Unchanged in shape; names that are empty or "(empty)" come as `""` so the page can leave them out and still send the right `n` |
| `/params` | `presets` for any VST3 plugin | `.vstpreset` files found for it (name, group from the folder), as Neural DSP's are listed now |
| `/values` | `layoutStamp` | Goes up when the layout would read differently (a profile file changed, another plugin, a plugin reloaded). The page asks `/params` again, as it does for the built-in amp's `shape` |
| `param` | optional `pid` | When given and the parameter at `i` has another ID, nothing is done (a plugin reloaded or replaced under an open phone screen). Without it, as today |
| `preset` | for any VST3 plugin with files | Loads a `.vstpreset` through `getVST3Client()->setPreset`, on the message thread, with the existing rules: settings that would be lost are kept first (`Engine::keepEdited`), and an amp's or effect's preset may load during a take (`Engine::presetLoadAllowed`) |

**Ownership and conflicts: unchanged.** A profile is a way of drawing; it adds no command that the plain list does not already have. Every write is still a whole value through `param`, `preset` or `program`; the last to arrive stays; every phone and the Mac read it on their next poll (`docs/protocol.md` 7). Two controls on one screen for one parameter (Mantra's EQ point and bar) share the page's hold key, as now. A player's phone changes their own plugin by the page's convention only (section 3 of the protocol; still not enforced, unchanged). Profiles and the automatic page are worked out and served on the message thread through `askMessageThread`, as `/params` is now; the audio thread is not touched; values still go to the plugin through `setValueNotifyingHost` as today.

**Reconnects:** a phone back from sleep asks `/values`; a `layoutStamp` different from the one it drew asks `/params` again. Nothing is replayed.

## 7. Steps

Each step stands alone and is worth having if the next never comes.

| Step | What | Owners | Done when |
|---|---|---|---|
| **P0** | Presets for every plugin that has them: the page shows a preset bar from `programs` (named ones only) through `program`; Bypass from `getBypassParameter` | mobile-app (page), companion-sync (empty names, bypass field), ux-designer (one look for the bar), beginner-advocate | TONE3000's eight programs can be chosen from a phone; Neural DSP's bar unchanged |
| **P1** | `.vstpreset` files: listed and loaded for any VST3 plugin, with keep-edited and take rules | plugin-host (loader, "edited" if the plugin's state can be compared, else say nothing), companion-sync (protocol), qa-tester | A made-up `.vstpreset` for a plugin on this Mac loads from a phone in a test copy |
| **P2** | `pid`, `label`, `layout` with `from: "none"`; the page draws its existing generic screen from it unchanged; search in All controls | companion-sync, mobile-app | Every test that drives a plugin screen passes unchanged |
| **P3** | The automatic main page (section 5) on the Mac; the page's main tab; its look | plugin-host (classifier), ux-designer (the main page and where the plugin's own name shows), mobile-app, beginner-advocate, architect (a read: message thread only, nothing kept per request) | TONE3000 and the built-in amp get an Amp page; Mantra, which has no amp words, gets none |
| **P4** | The profile format, loader, validator and the page's renderer for every part in 4.2; the skeleton tool (below) | plugin-host (loader), companion-sync (format and protocol docs), mobile-app (renderer), qa-tester | A profile written for TONE3000 (no hand-built screen to lose) draws, falls back when a name is changed in a copy of it, and is overridden by a data-folder file |
| **P5** | Tone King, Darkglass, Nolly become profiles; their JavaScript and maker colours leave `remote.html` once each profile's screens match (4.3) | mobile-app, ux-designer, beginner-advocate (before and after), qa-tester | Side-by-side phone pictures of every tab before and after, looked at; every control of the old screen is on the new one; owner's look |
| **P6** | Mantra: the plain pages as a profile, its curve, harmonies and scale as `custom` parts. Superior Drummer stays code | mobile-app | As P5 |
| **P7** | Profiles for the plugins the product-researcher's list says are popular, one file each, **only for plugins someone can load on a Mac we have** | plugin-host writes, ux-designer labels, beginner-advocate reads | Each file resolves fully on the plugin loaded (`Tests/phone_profiles.py`) |

**How a popular plugin gets supported (P7 onwards):** load it on a player in a test copy; run `Tests/phone_profile_skeleton.py <instrument id>`, which writes the Mac's automatic layout for it as a starting profile with every `param` and `pid` filled in; a person (ux-designer) moves controls into pages and gives plain labels; `Tests/phone_profiles.py` checks it resolves; the file goes into `Assets/phone-controls/`. Without the plugin installed, names come only from a manual and the IDs are unknown: such a file is not shipped. It can be handed to a band that has the plugin as a data-folder file, and the validator (4.5) keeps a wrong guess from doing harm.

## 8. Tests (`Tests/`, each starts its own test copy through `lr.py`)

- **`Tests/phone_controls.py`** (P2, P3): for each plugin installed, `/params` lists `pid` for every parameter, IDs are unique and the same after the copy restarts; `label` splits TONE3000's names; the automatic page's controls for TONE3000, the built-in amp, Nolly (the chosen amp only) and Tone King (the chosen channel only) are the ones section 5 says; Mantra has none; every listed parameter is in the layout or in All controls, none twice. Without a plugin installed, its part is skipped and said so.
- **`Tests/phone_profiles.py`** (P4 to P7): every shipped profile resolves fully on its plugin, where installed; a copy with one name changed falls back to `auto` with the `/log` line; a data-folder file wins over the shipped one; a file changed while a phone screen is open moves `layoutStamp`.
- **Reconnects and dropped messages:** a phone screen left open while the plugin is replaced, or reloaded with `loadAgain`: a `param` carrying the old `pid` does nothing; `/values` after a gap gives the whole state and a new `layoutStamp`; a cut-short body changes nothing.
- **Simultaneous changes:** two clients turn the same profile control and the same parameter in All controls at once, 70 ms apart, from both ends: the last value stays and both read it; a `preset` from one and a `param` from another in the same 100 ms end in a defined state (the later wins, as now).
- **No audio-thread work:** the qa-tester's thread sanitizer run at the next milestone covers `PluginControls` (it only runs on the message thread; nothing is shared with the audio callback but what `setValueNotifyingHost` already touches).
- **Pictures** (P5, P6): `Tests/page.py`-style phone screenshots of each converted plugin, every tab, before and after, looked at by a person.

## 9. For the owner

1. **The recommendation**: presets on top for every plugin, then a main page from a profile or worked out by the Mac, with every control always behind it. Yes or not?
2. **Popular plugins one by one**: yes, as data files, but only for plugins someone can load here (7, P7). Which to buy or borrow follows the product-researcher's list.
3. **Pinning**: not built; kept possible as a file (4.4). Agree?
4. **The three Neural DSP screens' makers' colours and badges** (4.3): when they become profiles, drop them, or keep them on your Mac only through the Looks pack?
5. **The automatic page's name**: "Amp" for a guitar or bass. For an effect plugin on a microphone, the plugin's own name?

## 10. What was checked and what was not

Checked: the code paths named in section 1 (`Source/Remote.cpp` `describePlugin`, `apply`'s `param`; `Source/PluginParameters.h`; `Source/Presets.h`; `Assets/remote.html` `arrange`, `control`, the shared parts, `SCREENS`, `drawToneKing`, the starts of `drawNolly`, `drawMantra`, `drawSuperior`); `docs/protocol.md`, `docs/architecture.md` section 6, `docs/product-direction.md`, `Design/04-mixer-and-phone.md` part 2, `docs/amp-looks-plan.md` sections 9, 11.5 and 16; the JUCE calls in 1.2 by reading the headers and the VST3 and AU hosting code. The six plugins' parameter lists from one test-copy run (1.1); the copy was stopped by its PID and no Live Room process was running afterwards.

Not checked: that VST3 `ParamID`s stay the same across a plugin update (the VST3 rule says they must; not seen with two versions); whether any of these plugins sets `getCategory`; `.vstpreset` loading with any plugin (no such files on this Mac); the automatic page's choices were worked out on paper against the dumps, not run; nothing was drawn on a phone; Superior Drummer was not loaded in this run; Audio Units were not looked at beyond the headers (members use VST3 only). No code in `Source/`, `Assets/` or `Tests/` changed.
