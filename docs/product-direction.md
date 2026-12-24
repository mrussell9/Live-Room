# Product direction

What Live Room is for, what our research found, and how we use it. Read this before designing or building anything a person will see.

## What we are making

A band-first recording program. A whole band plays through one computer and one audio interface, each player hears their own headphone mix, and pressing one button records everyone. The same program then lets them edit and mix that recording to a professional standard.

Two goals, held together:

1. **A beginner can use it without a lesson.** A drummer who has never opened a recording program can add the band, hear themselves, record a take and play it back.
2. **It has a professional ceiling.** Someone who knows Pro Tools or Logic finds what they expect (tracks, takes, comping, buses, sends, effects, automation, a real mixer) and is not slowed down.

The owner's standing instruction: it must look and feel like professional audio software, not like a generic generated dashboard, and every part must be intuitive.

## Who uses it today

One band in one room. Mason plays an EFNOTE 3X electronic kit through Superior Drummer 3 and sings; Yash sings and plays electric and acoustic guitar; John plays bass and guitar. The interface is a Behringer UMC1820. Each player has a phone showing their own controls. Design for this band first.

## What the research found

Three reports are in `Design/research/`; the plain-language summary is `Design/01-findings.md`. In short:

### What every professional program shares

- **One window.** The timeline sits in the middle and never hides. Side and bottom panels (track details, browser, mixer, note editor) each open with one key.
- **One transport.** Stop, play and record together; Space plays; two counters (bars and time); loop as a bar in the ruler.
- **The same track controls everywhere.** Small lettered buttons: M mute, S solo, R record-ready, I hear the input. Every track has a colour used on its header, its clips and its mixer channel.
- **The same channel strip order.** Effects, sends, output, pan, buttons, fader beside its meter, name at the bottom.
- **Real meters.** A dB scale, a held peak, a red overload light that stays on until clicked. Every fader shows a number you can type.
- **A pointer that changes job by position** on a clip (move, trim, fade, gain), with explicit tools for experts.
- **A help line** that says what is under the pointer and what the modifier keys do.
- **A plain look.** Neutral grey, thin dividing lines, small tight controls, one typeface. Colour only where it means something.

Headphone-mix products add two habits musicians already know: **pick whose mix, then the faders are that mix**, and **one "more me" control**. Stage programs separate a calm surface for playing from a detailed one for setting up.

### What Live Room lacked

The audit (`Design/research/current-ui-audit.md`) found 50 problems. The ones that shaped the redesign:

- Three different record functions, two transports, three masters and two mixers.
- Global and per-tab things mixed together in the top bar.
- No menu bar; many Studio functions reachable only by right-click.
- Engine status shown but not judged (laptop speakers at 50 ms looked the same as a good setup).
- No scales, peak hold or overload lights on Studio meters.
- The Stage showed almost no live state.
- A generic look: blue-grey panels, one amber accent doing nine jobs, rounded floating cards, small spaced capitals, permanent explaining sentences.

## How we use the research

### Follow the conventions, so nothing has to be relearned

Where every professional program agrees, we agree. Layout, transport, lettered buttons, strip order, meters, state colours (red record, yellow solo, blue mute), keyboard habits and the smart pointer all follow the common practice. A person arriving from another program should recognise the Studio at once. Do not invent a new way to do something those programs already do the same way.

### Push the things that set us apart

These are ours. No traditional program has them, and they are why Live Room exists. Protect and extend them; do not sand them down to look like everyone else.

- **The band is the unit, not the track.** Players and their instruments are first-class. Adding a player sets up their input, sound, channels, headphone mix and recording tracks in one step.
- **The Stage is the band.** One tab per player, each showing that player's signal chain (input, amp or DI, effects, headphones) in the style of a dedicated amp-sim plugin, with the real plugin window filling the screen. It is the app's identity and its perform surface. (The rendered rooms were dropped: owner, 2026-12-18.)
- **Playing and recording are one program.** The live rig (amp sims, Superior Drummer, headphone mixes) and the recording program are the same thing, so there is no setup between rehearsing and recording.
- **One press records everyone.** Record take captures the whole band into the current song as a new take.
- **Every take is kept three ways.** As heard (wet), the raw input (dry) and the notes (MIDI), so a sound can be changed after the fact. Separate drum outputs can be recorded as their own tracks.
- **Every player has their own mix and their own phone.** Each controls their own headphones, tone and kit without touching the computer.
- **Plain language.** Words a musician uses. Explanations live in the help line and in empty screens, not as permanent labels.

### Beginner floor, professional ceiling

- Nothing is hidden behind a "simple mode". Panels open and close one at a time.
- Every empty screen offers the next step.
- Anything in a right-click menu also has a visible home.
- Everything is reachable from the keyboard, and the help line teaches the fast way.

## The redesign in one paragraph

A real menu bar. A slim shared strip with only global things (tabs, recording state, engine health, phones, one output level, settings). Each tab owns the rest: the Stage has one tab per player, where that player's chain, sounds and headphone output are set up (`Design/10-player-tabs.md`); the Mixes tab shows one mix at a time with "more me" and is the only place levels are set (every setting has exactly one home); the Studio is a classic recording layout with an inspector, a browser and a lower zone for the mixer, editor and effects. One channel strip, one record idea, one tempo, one output master. The full rules are in `Design/02-direction.md`; the screens are in `Design/mockups/`.

## Out of scope

The owner has parked or ruled these out. Do not propose or build them.

- Remote control from outside the room's Wi-Fi (parked until other phone features are done).
- Player accounts.
- More than one band on one computer, or one band spread over several rehearsal spaces or computers.
- Automatic tone setting ("dial in a song"). It was built, ruled out and removed.
- Recording each kit piece as its own MIDI track (judged not worth it).
- Splitting a song into its instruments (stem separation) and importing game charts (Clone Hero). Built 2026-12-21 and 22, ruled out and removed 2026-12-23. Importing a song to play along to, and Import MIDI file..., stay.
