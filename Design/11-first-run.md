# 11. First-run guide ("Set up the band")

Status: **approved by the owner, 2026-12-23** ("Approve, build it": the design as in Revision A, with the recommended answers to the plan's section 7 and a new band given one bar of count-in, spec 10.6). Being built. Plan: `docs/first-run-plan.md` (architect, 2026-12-23); this spec designs within it and says plainly where it differs (section 10). Mock-up: `Design/mockups/first-run.html` (self-contained apart from `tokens-tabs.css` beside it; the states stacked, each a 1440 x 900 window, one at 1240 x 660). Binding: `.claude/CLAUDE.md`, `docs/product-direction.md`, `docs/glossary.md`, `Design/02-direction.md`, `Design/10-player-tabs.md`.

The owner (2026-12-23): "A big thing that I want is a walkthrough the first time the app is open."

Designed with the plan's recommended answers to its section 7: (1) a strip over the real screens; (2) quitting half way brings it back at the next launch; (3) a plain interface list in Audio settings (E1); (4) the first run picks the one connected interface by itself (E2); (5) "Yes, I hear it", no test tone, headphones checked with the click; (6) on a device with one pair of outputs "No headphones chosen" stops being a warning; (7) **Help › Set up the band...**; (8) the phone app as a last, optional step.

**Revision B (2026-12-24): approved by the owner, 2026-12-24 ("Approve, build it", with the light caption); being built.** Captions at the controls; the strip becomes a 30 pt rail. Mock-up `Design/mockups/first-run-b.html`. Where Revision B and the sections below disagree, Revision B wins; the sections below describe Revision A as first built.

## Revision B (2026-12-24, approved): captions at the controls

The owner opened a fresh copy and did not see the guide: it was the strip above the footer, and his eye never went there. Once he found it (2026-12-24): "We should be putting captions pointing to the actual places where these things are done, that way users know where to do them in the future."

### B1. The idea

Each step's words leave the bottom strip and appear in a **caption**: a small light panel with an arrow, beside the real control where that thing is done, with the white ring on the control. The caption appears by itself when the step opens; nobody has to press Show me to find out where to look. When the control is on another screen, the caption sits on the thing to click to get there (the player's tab, then the INPUT block, then the socket), so the person follows a trail they can walk again next week without the guide. The strip shrinks to a 30 pt **rail** (the steps, Back, Skip setup, Next). The guide still sets nothing: every button the person needs is the real control, ringed.

### B2. The caption

- **Look.** A light panel, `#ececec` with `#161616` text, 6 pt corners, the shadow of a floating thing (02-direction 3.3: only what floats over the window has a shadow), and a 14 pt arrow on the side facing the control. It is the only light panel in the app, so on the dark Stage it is the brightest thing in the window: the eye goes to it, and it reads as belonging with the white ring (white = next). A blocked step adds a 4 pt amber left edge (`--pt-warn`), as the strip's blocked edge did.
- **Size.** 320 pt wide (340 for the headphones line, 360 for the Not yet list), as tall as its words. Up to four lines of 13 pt; longer than that means the words must be cut, not the caption made bigger.
- **Parts, top to bottom.** A small 10.5 pt label in one format everywhere, with no total (a band's step count grows as players are added): "SETTING UP · STEP 2 · BAND", "SETTING UP · STEP 3 · MIKE · PLUG IN" (review 5); the title, 14 pt 600 (the step's title as today); the line, 13 pt; a grey note for the second sentence (INST, 48V, "More players than headphone sockets?"), 12 pt; for a step on another screen, the **trail** ("MIKE'S TAB › INPUT › THE SOCKET", where it is now in bold); the caption's buttons; a small × at the top right.
- **Buttons in the caption: only answers the person alone can give.** When the expected action is the ringed control itself, every caption button is outlined, so the ringed control stays the thing to press; only **Yes, I hear it**, **Fix** and **Done** are ever filled (review 7). The list: Yes, I hear it · Not yet · That's everyone · Give them a name... · Carry on without one · Not now · Next (on a part that may be left as it is) · Fix · Done · Open Microphone settings (U2) · Load it again. Never a copy of the ringed control: there is no "Add player", "Choose the interface", "Show the code" or "Open the Studio" in a caption, because the ringed control does exactly that and is the thing to learn. **Show me** is a text link in the caption, only while the caption is on a hop of a trail (B4).
- **Readings point, they do not copy.** The caption sits beside the live reading instead of repeating it: the interface's name is the footer read-out it points at, the song is the field beside Record take, the clock is the top bar's, the phone count is the footer's, the input meter is the INPUT window's own. The one reading that moves into the caption is **Hear yourself's three lights**, stacked, because nothing on the Stage shows the three together.
- **×** hides the caption and the ring until the next step. While hidden, the rail's current entry is painted light (`#ececec`, dark text), the same light as the caption, so it is plain where it went; a click on that entry shows them again. Hover help on ×: "Hide this for now. Click *MIKE* under Setting up, at the bottom of the window, to show it again." (review 2). The words "caption" and "rail" never appear on screen.
- **Motion.** Fades in over 180 ms when it appears or moves; the ring pulses twice as today. No flying between places: the eye should land on the control, not follow an animation.
- **Ticked.** When a part ticks, the caption's label gains a green "✓ coming in" (or the step's own word) for the 1.2 s before the guide moves on, in the place the person is already looking.

### B3. Where the caption sits

- **One caption, one ring, always together.** The ring stays exactly as built (2 pt white, 4 pt out, two pulses; amber is never used for the ring). The caption's arrow touches a point 10 pt outside the ring.
- **Each target has a preferred order of sides** (table B8). The first side that passes these checks is used: the whole caption lies inside the window with 8 pt to spare; the arrow can stay on the control (at least 16 pt from the caption's corners); and the caption covers neither the ring nor any **keep-clear area**.
- **Keep-clear areas** are the readings that matter at that moment: the ringed control's own readings (a socket's level light and its plate, the INPUT window's meter and drawing of the interface's input, the pair plates of the output strip, the clock beside Stop, the song beside Record take); the chain's blocks on a player's tab (the map the trail teaches); and the players' tabs' status lines ("No input chosen"). Anything else may be covered for a moment, as a menu covers it. On the Not yet list, the INPUT meter may be covered, because COMING IN is in the caption; AIM and CLIP stay clear. With a plugin live in the Stage, its sizing hint line above it stays clear, and the chain's blocks under the ringed one may be covered (the caption goes below the ringed block, arrow up at it; fix round, 2026-12-24).
- **Near an edge** the caption slides along its side to stay 8 pt inside the window and the arrow slides with it, staying on the control (Record take, + Add player, the footer read-out: all at the right edge). If no side passes, the first side is used and pulled inside the window; the mock-up shows none of the 20 states needing that.
- **The help line** does not compete with the caption: while a caption is shown, the footer's help line says the same thing in one short sentence or nothing (c1: "Click Add player: then choose what the first person plays.", review 4); hovering a control still gives that control's help.
- **Smallest window, 1240 x 660:** checked in the mock-up for the headphones step (the tallest caption with the longest line); the caption fits below the output strip. The rail is the same 30 pt at every size, so the compact strip, its "3 OF 8" dots and the help-line overflow of the second sentence all go.
- **Re-placed** when the window is resized, the target moves (a tab scrolls), or the caption's words change.

### B4. Show me and the trail

- Each step names its **target** (the control where the thing is done) and the **hops** to reach it from anywhere on the Stage: e.g. plug in = *player's tab* › *INPUT block* › *input sockets*; headphones = *player's tab* › *OUTPUT block* › *output sockets*; the kit's sound = *player's tab* › *plugin block* › *plugin list*.
- The caption always sits on **the first hop not yet reached from where the person is**: on the Band page, Mike's tab; on Mike's tab showing OUTPUT, the INPUT block; on INPUT, the lit socket. Click the ringed thing and the caption moves on. If the person wanders (clicks Sam's tab), the caption goes back to the hop that leads on from there; nothing is undone.
- On a hop the caption's line is the hop's own short instruction ("Start on Mike's tab: click it." / "Click INPUT: it shows the interface's inputs."), under the step's title, with the trail line. Only at the target does it carry the step's full words.
- **Show me** (a text link, on hops only) does the remaining clicks at once, as today (`showTab`, `showPage`...), and the caption arrives at the target. It is for someone who is lost; the trail is the way that teaches.
- **A new step no longer opens its screen by itself** (decided, architect's question): today `guideStepShown()` opens the step's screen (OUTPUT for headphones and hearing, the Band tab for Record). In Revision B it does not: the caption appears on the first hop from where the person is, so they make the clicks themselves. Only Show me does them.
- **Advanced is a pop-up menu,** which cannot carry a ring: a trail into it ends at **Advanced**, and the caption's line names the item to choose ("Click Advanced, then Kit module's own sound.").
- "Your turn: click the ringed ..." (A17) is no longer needed: the caption is at the ringed thing and says "Click it." It is removed.
- Show me on the strip is gone with the strip's body.
- On the Studio tab: no step caption and no ring (the guide is a Stage guide). The rail stays. A step's first hop from the Studio is the **Stage** pill in the top bar. Arriving in the Studio from the Play back caption (Click Studio) shows one caption on the Stage pill: "Take 1 is kept here, one row per instrument. Click Stage to go back to the band." (review 8).

### B5. What the strip becomes: the rail, 30 pt

```
| SETTING UP  ✓ INTERFACE  ✓ BAND · 3  ● MIKE · plug in  ○ SAM  ○ MASON  ○ RECORD  ○ PLAY BACK  ○ PHONE APP optional     BACK  SKIP SETUP  NEXT › |
```

- One row, **30 pt**, docked above the footer, full width, as the strip was (it still takes its own rectangle; the Stage gets 46 pt back at 1440 x 900, and the compact 56 pt form at 1240 x 660 goes too).
- The current entry carries its part in sentence case ("● MIKE · plug in"), so the rail alone says where the guide is.
- Right end: **Back** · **Skip setup** · **Next ›** (only where a step may be left undone, or once it has ticked). The step's other buttons live in the caption.
- **Keyboard home.** The caption is never focusable. The rail stays the guide's keyboard home: Tab reaches it after the Stage's controls, and **Return on the rail presses the caption's main button** (or its only button).
- **Skip setup** asks in the rail itself: "Skip setup? Help › Set up the band... brings it back any time." **Keep going** · **Skip**; while it asks, the caption and ring are hidden. Escape means Keep going.
- The **fold** (⌄ and the 26 pt line) is removed: the rail is already as small as the folded line was. To clear the screen for a plugin, × on the caption.
- The **slide-in** (250 ms, first launch only) stays, on the rail.
- Clicking any rail entry shows that step: its caption appears at its first hop from where the person is.

### B6. Impossible to miss at the first launch

- With E2 (the interface found), the first caption is on the Band page's big **Add player**, in the middle of the empty page, directly where the eye already is. A light panel on a dark screen, plus the ring's two pulses, plus the rail sliding in: three things moving or bright in the first second, all pointing at one button.
- The label says "SETTING UP · STEP 2 · BAND", so it is plainly a guide with steps, not a one-off tip.
- When the interface was found and ticked without being seen (E2), this first caption carries a grey note: "Your *UMC1820* is connected: its name is at the bottom right." (the device's real name; review 6).
- While the caption is on Add player, the footer's help line reads "Click Add player: then choose what the first person plays." (review 4).
- The empty Band page's pointer line ("The setup guide below takes you through it ↓", A18) is removed: there is nothing below to look for.
- **With no interface** (what the owner saw on 2026-12-24; review 1): the first caption appears **centred on the empty Band page for about 0.6 s**, where the eye is, then **settles onto the footer's device read-out** at the bottom right (a 300 ms move: here the movement is the point, it shows where the device's name lives), amber-edged. While this step is blocked, the empty page's **ADD PLAYER is drawn outlined, not filled white** (still clickable), so the caption is the brightest thing on screen; Add player is not ringed (one ring).
- **Plugging the interface in while this caption shows ticks the step by itself**: the guide watches the device list (`watchDevice`, `Engine::deviceRunning()`, read four times a second as every tick is), so the caption moves on to Band with no click (review 12). The page's ADD PLAYER fills white again at that moment.

### B7. Windows, popovers and plugins

- **A plugin drawn in the Stage** (Superior Drummer 3, an amp plugin) is a native view: the ring cannot be painted over it, but no target is ever inside it (the targets are the chain's blocks, the tabs, the footer, the top bar). The **caption may float over the plugin's edge**, as a menu or popover does.
- **One component, two homes (architect, 2026-12-24).** The caption is one `GuideCaption` component. By default it lives **in the window** (a child of the main component, painted like everything else). Only **while a plugin is showing live in the Stage** does it move into **a child window of its own**, associated with the main window, which ignores key presses and is never focusable; that is what can sit above the plugin's native view. Build order: the in-window home and the fallback first (placed only over the Stage's own drawing; where nothing fits, it stands on the rail, as the finished line does), then the child-window home; the finished version has both.
- **When it hides.** Not when Live Room goes to the back (a child window cannot sit over other apps anyway). It does hide when the guide closes, the Studio shows (but for B4's one Stage-pill caption), × is pressed, the Skip question is asked, or a modal window (Audio settings) is open.
- **A plugin in its own window** may cover the target. The guide does not move other windows; the caption stays with the main window (under the plugin window if that is in front). The rail's entry still says where the guide is. Nothing to build.
- **Audio settings** is a modal window of Live Room's own drawing, so it **draws its own ring and caption inside itself**, on its plain list (E1): the interface's row if it is listed, else the list. The caption is placed **below the list, inside the dialog**, arrow up (the dialog is not resizable; the page gains about 90 pt of height while the guide is open, enough for a three-line caption at the dialog's width; if the More part is open the caption goes beside the rows instead, inside the dialog). While it is open, the main window's caption is hidden; when it closes, the caption returns to the footer read-out.
- **Room and phones** (a call-out) likewise draws its own ring and caption inside itself, under the QR code (the mock-up shows the caption beside the call-out for clarity; built, it is inside).
- **Steps with nothing in the window to point at** (the finished line; the microphone refused, whose fix is in macOS): the caption stands on the step's own rail entry, arrow down.

### B8. Every step: where the caption goes and what it says

Words are Revision A's, cut to caption size; *italic* names are the band's. "Sides" is the order tried (B3).

| Step, state | Hops › target | Title | Caption line (note) | Caption buttons | Sides |
|---|---|---|---|---|---|
| Interface, found (only shown when its rail entry is clicked) | footer device read-out | "Your audio interface" | "*UMC1820* connected. Everyone's instruments and headphones plug into it. To choose another, click the name below." | Next | above, left |
| Interface, none | footer device read-out | "No audio interface found" | "Sound is going through *MacBook Pro Speakers*. Plug the interface into this Mac by USB and switch it on: this goes on by itself. Or click the name below to choose it." (first shown centred for 0.6 s, B6) | Carry on without one | above, left |
| Interface, two devices (as built) | footer device read-out | "Sound comes in and goes out through two devices" | "Click the name below, then More, to choose one for both." | – | above, left |
| Audio settings open | its plain list: the interface's row, else the list | "Choose the interface" | "Click its name. Not listed? Check its USB cable and that it is switched on." | – | right, below |
| Microphone refused | its rail entry | "The Mac is not letting Live Room hear the inputs" | A8 and as built ("macOS calls every input 'the microphone', guitars too. Open System Settings › Privacy & Security › Microphone and turn on Live Room. Then quit Live Room and open it again.") | Open Microphone settings (U2, if built) | above |
| Band, no players | Band page's **Add player** (or + Add player tab off the Band page) | "Add everyone who is playing" | "Click Add player, then what the first person plays. One at a time: you can add more later." | – | below, right |
| Band, Add player page open | its tiles | same | "Click what this person plays. Their tab opens, ready to plug in." | – | right, below |
| Band, one or more | **+ Add player** tab | "*Guitarist* is in the band. Anyone else?" | "Click + Add player for the next person, or carry on if that is everyone." | Give them a name... · That's everyone | below, left |
| Plug in, no input | tab › INPUT block › the lit socket (U1; the strip while none lights) | "*Mike*: plug in the *electric guitar*" | "Everyone else, stop playing for a moment. Mike, play: the socket that lights up is yours. Click it." (guitar, bass: "A guitar or bass goes in an input with an INST button: press it in.") Hops: "Click Mike's tab." / "Click INPUT: it shows the interface's inputs." | Show me (hops) | below, right, above, left |
| Plug in, chosen, nothing yet | the INPUT window's meter | same | "Play something: the bar should move." | – | above, right |
| Plug in, too loud | **CLIP** in the drawing of the input | "Too loud" | "Turn input *3*'s GAIN knob down a little, then click CLIP to clear it. If it lights again, turn down a little more." (the Mac's own microphone: the built words, pointing at the meter) | Next | above, right, left |
| Plug in, too quiet | the meter's **AIM** | "Too quiet" | "Turn input *3*'s GAIN knob up until your hardest playing reaches AIM." | Next | above, below |
| Plug in, vocals, 10 s silent | the meter | same | note: "A microphone often needs 48V switched on at the interface (a button marked 48V or Phantom)." | – | above |
| Before the first plug-in, without an interface | as the plug-in part | same | note: "Put headphones on the Mac first: a microphone into the Mac's speakers howls." | – | – |
| Kit over MIDI | tab › INPUT block › **Played from** | "*Mason*: connect the kit" | "Connect the kit's module to this Mac by USB, or with a MIDI cable from the module's MIDI OUT to the interface's MIDI IN. Then hit a pad." (the INPUT block's "Notes arriving" is the reading) | Show me (hops) | right, below |
| Kit's sound | tab › plugin block › plugin list | "*Mason*: choose the kit's sound" | "The kit makes no sound until a drum plugin plays it. Click one." ("Loading Superior Drummer 3...", "Looking for plugins..." are the block's own) | Show me (hops) | right, below |
| Kit, no drum plugin | tab › **Advanced** (a pop-up menu: the trail ends here) | same, amber | "No drum plugin is on this Mac. Click Advanced, then Kit module's own sound, and plug the module's outputs into two inputs side by side." | – | below, left |
| Plugin failed | plugin block | the existing words | "*Superior Drummer 3* could not be loaded." | Load it again | right |
| Headphones | tab › OUTPUT block › output sockets strip | "*Mike*: headphones" | "Find the headphone socket Mike will use: the interface's PHONES socket, or a headphone amp plugged into its outputs. Then click the outputs that socket plays." (three or more players: "More players than headphone sockets? A headphone amp plugged into free outputs gives each player their own.") | Show me (hops) | below, above, right, left |
| Headphones, fewer outputs, shared, ninth player | the output strip | same | the A words of 4.3b, unchanged | Next (sharing is a fine answer) | below, above |
| Headphones, one pair of outputs | – (the part is –, no caption) | | | | |
| Hear yourself | tab › OUTPUT block | "*Mike*: can you hear yourself?" | "Put the headphones on and play. Turn the headphone knob up slowly." + the three lights (as built, including TO THE SPEAKERS on one pair and red TOO LOUD) | Not yet · Yes, I hear it | right, above |
| Hear yourself, too loud | as plug in, too loud (trail via INPUT to CLIP) | "Too loud" | as above | Show me · Yes, I hear it | |
| Not yet | the OUTPUT block; the caption grows into the list | "Not hearing it? Check these" | the three lights, then the causes as A (seen ones with an amber dot and Show me; then the ones it cannot see; K and Space as key caps). A cause's Show me moves the caption to that control (the mute node, the mix's M, the mix fader, the plugin block) with "‹ Back to the list". The mix level cause reads "**Mix level at the bottom:** Mike's mix is turned all the way down." (review 9) | Close the list · Yes, I hear it | right, above |
| Record | **Record take** | "Record a take" | count-in 1-4: "When everyone is ready, press Record take (or R). You hear 1 bar of clicks first, then play. Press Stop when the song ends." (click off: note "The click stops after the count-in: press K to keep it going."); count-in 0: "...Recording starts at once: start playing after the press, and press Stop when the song ends." | – | below, left |
| Record, some left out | the orange sign beside Record take | "Record a take" | "A take now would leave out *Mason's vocals* (no input chosen). Record anyway, or fix it first." | Fix | below, left |
| Record, refused | the orange sign | "Nothing can be recorded yet" (amber) | `nothingToRecord()`'s words, without the repeated title | Fix | below, left |
| Recording | **■ Stop** (the Play button while recording: `Ring::play`) | "Recording take 1" | "Play the song. Press Stop when you are done (or Space)." | – | below, left |
| Play back | **▶ Play** | "Play it back" | "Take 1 kept. Press Play to hear it (or Space)." | – | below |
| Play back, ticked | the **Studio** tab | "Take 1 is playing" | "Every take is kept in the Studio, to edit and mix later. Click Studio to see it, or carry on." | Next | below, right |
| In the Studio, from that caption | the **Stage** pill | "Take 1 is kept here" | "Take 1 is kept here, one row per instrument. Click Stage to go back to the band." | – | below, right |
| Phone app | footer **phones** read-out | "Control it from your phone" | "Each player can set their own headphone mix and sound from their phone. For the code, click 'No phones connected' below." | Not now | above |
| Phone app, code shown | the QR code in Room and phones | "Scan this with your phone" | "Put your phone on the same Wi-Fi as this Mac, then point its camera at the code." | Not now | right, left |
| Finished | its rail label | "The band is set up." | "Press Record take whenever you want to record. Help › Set up the band... brings this guide back." (steps left: "...except *Sam's headphones*.") | Done | above |

### B9. What stays as built

The steps, their order, what ticks them and when (`firstrun::steps`), Memory, the flag and the launch rule, Help › Set up the band..., one player at a time, moves on by itself after 1.2 s (unless the pointer is on the caption or the rail), no global keys, the help line's hover texts (8), "Not while recording", the ring itself, every engine reading. Nothing new is asked of the engine.

### B10. What the build changes (for the architect's plan; UI only)

- `firstrun::Step` gains the **hops**: an ordered list of `Ring` values ending in the target, and one short line per hop. The current `ring` becomes the target. `ringAlways` goes: every step's caption appears by itself.
- One **`GuideCaption`** component (B2) with two homes (B7), placed by `MainComponent` from `guideRingArea()` plus the keep-clear areas the Stage reports for the shown target (`StageTabs::keepClear (ring)`, new beside `ringArea`). Audio settings and Room and phones draw their own ring and caption inside their windows.
- New ring targets, each something already drawn: `meter`, `clip`, `aim` (the INPUT window); `tiles` (the Add player page); `pluginList` (the plugin list); `mixMute` and `mixFader` (a player's mix: the M and the fader, whose areas `MixerPanel` reports); `fixSign`; `studioTab`, `stageTab`; `phonesCode`; `audioList`; and `railEntry` (the guide's own rail entry, for steps with nothing to point at). Stop is the Play button while recording (`Ring::play`), not a new target.
- `guideStepShown()` no longer opens the step's screen (B4).
- The empty Band page's ADD PLAYER is drawn outlined while the Interface step is blocked (B6).
- `FirstRunGuide` loses its body, compact form and fold; keeps the rail at 30 pt, Back, Skip setup and its confirm, Next.
- The empty Band page's pointer line goes.
- Keyboard: the caption is never focusable; the rail is the guide's keyboard home and Return on it presses the caption's main button (B5). VoiceOver announces the step when its caption appears ("Setting up, step 3. Mike: plug in the electric guitar. Everyone else, ..."); no separate announcement for the ring.

### B11. Words (proposed for `docs/glossary.md`, once approved)

| Use | Means | Do not use |
|---|---|---|
| **Setup guide** | The captions that point at each control in turn, and the rail above the footer that lists the steps | Wizard, onboarding, tutorial, tour, walkthrough |
| **Caption**, **rail** (designers' words; never shown on screen, not even in help) | The light panel with an arrow beside the ringed control | Tooltip, coach mark, bubble, callout |
| **Show me** | On a caption that is still on the way to its control: does the remaining clicks for you | Highlight, Take me there |
| **Your turn: click the ringed ...** | Retired: the caption is at the control and says "Click it." | |
| **Hide this for now** | The ×: hides the step's words until the next step; the step's entry under Setting up brings them back | Dismiss, Close |
| **Close the list** | Closes Not yet's list | Back |

### B12. For the beginner-advocate

Reviewed 2026-12-24: its must-fix items 1-4 and should-fix items 5-12 are applied above (marked "review *n*"). Its first-pass questions were:

1. Is the trail ("Start on Mike's tab: click it." then "Click INPUT...") clear enough that nobody reaches for Show me, and is the trail line (MIKE'S TAB › INPUT › THE SOCKET) helpful or noise?
2. Does a light caption on the dark Stage read as part of Live Room, or as a web pop-up?
3. Moving the answer buttons (Yes, I hear it) into the caption, beside what is being judged: better than at the bottom?
4. With no interface the first caption is at the bottom right (B6): found at once?

### B13. Open question for the owner

1. **The caption is light (near-white) on the dark app.** Recommended: yes, light. It is what made the difference in the mock-up: the eye goes to it first, and it reads with the white ring. The alternative is a dark grey panel like a menu, which matches the app but is easy to miss, the very problem this revision fixes.


## Revision A (2026-12-23): the beginner-advocate's review

Decided by the coordinator: the strip stays at the bottom, **with** a pointer line on the empty Band page and a one-time slide-in; the menu item is **Help › Set up the band...**; one player at a time. Where the sections below disagree with an earlier copy, this revision is built into them.

| # | Change | Checked against the engine |
|---|---|---|
| A1 | Headphones part: "Find the headphone socket Mike will use: the interface's PHONES socket, or a headphone amp plugged into its outputs. Then click the outputs that socket plays." Plus, when players outnumber headphone sockets: "More players than headphone sockets? A headphone amp plugged into free outputs gives each player their own." | No pair number is named for the PHONES sockets: Live Room cannot read which outputs a PHONES socket plays (on the UMC1820 that is fixed by the hardware and not reported to the Mac; not verified here which pair each one follows). "Headphone sockets" are counted only as words; the engine does not know how many there are, so the second line shows when the band has more than two players (a guess the words do not claim as a fact; see 4.3b) |
| A2 | Rail word **Phone app**; title "Control it from your phone (optional)" | - |
| A3 | "Put your phone on the same Wi-Fi as this Mac, then scan the code with its camera." | The code is today's (`showPhones`, `RemotePanel`) |
| A4 | "Everyone else, stop playing for a moment. Mike, play: the socket that lights up is yours. Click it." | Needs U1 (socket lights) |
| A5 | Too loud: "Too loud: turn that input's GAIN knob down a little, then click CLIP to clear it. If it lights again, turn down a little more." Too quiet: "Too quiet: turn that input's GAIN knob up until your hardest playing reaches AIM." | AIM, CLIP and GAIN are the words the built INPUT window shows (the meter's AIM bracket, the CLIP light that a click puts out, the front-panel drawing's GAIN). "Too quiet" is read as: the loudest in the last 30 s stayed below the AIM band (`Member::inputLevel`'s held peak, the same reading the window's Loudest uses) |
| A6 | Guitar and bass: "A guitar or bass goes in an input with an INST button: press it in." | Words only: nothing detects the INST switch. The built window already draws INST |
| A7 | "Song: Untitled", never "Into" | - |
| A8 | Microphone refused adds "macOS calls every input 'the microphone', guitars too." | The question cannot be explained before it appears: it shows when the inputs are opened at launch (plan 4.2, not verified), before the window and the strip exist. So the sentence is said when B1 reads `refused` or `notAsked`, and nowhere earlier |
| A9 | Hear-yourself lights are **green** when sound has passed (glossary: green = sound coming in); the third reads **TO MIKE'S HEADPHONES**; the middle one is named after what the chain holds (THROUGH THE AMP, AS IT COMES IN, THROUGH THE EFFECTS, THROUGH SUPERIOR DRUMMER 3) | `inputLevel`, `sendLevel`, `mixMeter` |
| A10 | The interface reading is "UMC1820 connected." only (no rate, latency or input count: those stay in the footer and Audio settings) | `deviceRunning`, the device's name |
| A11 | With E2, a first launch that finds the interface opens **on Band**, with Interface already ✓ on the rail | - |
| A12 | Band line: "Click what each person plays, one at a time." Button **Give them a name...** (outlined; the tab menu's existing Rename) | - |
| A13 | MIDI kit: "Connect the kit's module to this Mac by USB, or with a MIDI cable from the module's MIDI OUT to the interface's MIDI IN. Then hit a pad." No drum plugin: "plug the module's outputs into two inputs side by side." | Two inputs side by side: `setModuleSound` takes a stereo pair of neighbouring inputs |
| A14 | Click test: "Press K, then Space: you should hear a click. Press Space again to stop." | `setClick`, `setPlaying`; heard in every mix with Hears the click on (`mixClick`) |
| A15 | Record: what happens at the press, checked: **the count-in is 1 bar for a new band; whatever the band saved otherwise** (`Studio::countInBars`, saved, 0-4; set in the Studio's transport; owner, 2026-12-23, 10.6). With 0, recording starts at the press and there are no clicks first; with 1-4 bars the click plays that many bars first, always heard (`Engine.cpp`: "a count-in is always heard"), then stops if the click is off (K) or carries on if it is on. The words follow the setting (4.6) | **Departs from the plan**, which says "The count-in is always heard": true only when one is set |
| A16 | "Then quit Live Room and open it again." only if a restart turns out to be needed: open check, plan G10 | - |
| A17 | After **Show me**, the line becomes "Your turn: click the ringed ..." (naming it) until the step ticks | - |
| A18 | Pointer line on the empty Band page, and a one-time slide-in of the strip (2.3) | - |

---

## 1. What it is, in one paragraph

A **setup strip** docked at the bottom of the main window, above the footer, while the band is being set up. It says one thing to do at a time, in a drummer's words. Its main button is **Show me**: it opens the screen where that setting lives (the Add player tab, a player's INPUT block, their OUTPUT block, Audio settings, Record take) and the Stage draws a **white ring** round the exact control; the strip's line then says "Your turn: click the ringed ...". The person changes the real control; the strip sees the band change and ticks the step. The strip itself sets nothing, so every setting keeps its one home and the person learns where it is for next week.

## 2. Where it sits and its size

```
+------------------------------------------------------------------------------+
| top bar 52        LIVE ROOM  Stage|Studio   scene     ▶ PLAY  Song  ● Record take |
| tab row 64        BAND  MAIN MIX  MIKE  SAM  ...                  + ADD PLAYER |
| page row / content (the real Stage, never covered, never dimmed)             |
|                                                                              |
+------------------------------------------------------------------------------+
| SETUP STRIP 76     rail: ✓ Interface  ✓ Band  ● Mike  ○ Sam  ○ Record  ○ Play back  ○ Phone app |
|                    [title + one or two sentences] [reading]  Back  Skip setup  [SHOW ME] |
+------------------------------------------------------------------------------+
| footer 28         CLICK · TAP 120.0 BPM · 4/4 · phones · help line · audio · ⚙ |
+------------------------------------------------------------------------------+
```

- **Docked, full width, at the bottom, directly above the footer.** It takes its own rectangle; the Stage above it shrinks by its height. It never floats and never covers anything (a plugin window is a native view nothing can be drawn over: plan section 3).
- **Why the bottom:** explanation already lives at the bottom (the help line); the top bar holds Record take and the tabs, which the rings must point at without the strip pushing them about. Decided (Revision A), with the pointer line and slide-in of 2.3 so a newcomer's eye finds it.
- **Height 76 pt** at 1440 x 900: a 22 pt **rail** (the steps) over a 54 pt **body** (a 14 pt title and up to two lines of 13 pt). Below 760 tall the strip is **compact, 56 pt**: the rail folds into the body's left end as "3 OF 8" and a dot per step (the count grows with the band: three players make eight steps).
- **Collapse.** A small ⌄ at the strip's right end folds it to a **26 pt line** ("SETTING UP · 3 of 8 · Mike: plug in the electric · Show ⌃"), for someone who wants the whole height for a plugin window. The ring stays. A click anywhere on the line opens it again. Folded or not is remembered only while the app is open.
- **Look.** `--pt-bg-3` panel on the `--pt-bg-2` body, 1 px `--pt-line` above it, no corner (docked, like the footer), no shadow. Text white on charcoal. The only colours: the green tick of a done step and the green Hear-yourself lights (`--pt-ok`), the amber left edge and dot of a blocked step (`--pt-warn`), the red dot on the Record step while recording (`--pt-rec`), the player's identity colour as a 2 px line under a player's name in the rail. Type as `tokens-tabs.css`: rail labels 11 pt 600 uppercase +0.04 em; title 14 pt 600 (sentence case: it is a sentence, not a label); line 13 pt `--pt-text-2`; buttons `.btn` 30 pt.
- **The Stage is not dimmed.** Dimming could not reach a plugin window, so it would look broken on exactly the screens with a plugin; and the person should see the whole Stage they will use next week. The ring alone points.

### 2.1 The strip's parts, left to right

| Part | What it shows | Backed by |
|---|---|---|
| **Rail** (top 22 pt) | Each step as a word, with a state mark before it: **✓** green (done), **●** white (this one), **○** grey (to do), **●** amber (blocked), **–** grey (not needed). Before any player exists the rail holds one entry, **Players**, which becomes one entry per player as they are added, each in the player's name with a 2 px identity-colour line under it. A click on any entry shows that step (no step is forced). Scrolls sideways with ‹ › if it does not fit (about 10 players at 1440) | `firstrun::steps (Engine&)` (plan section 3): `state` per step |
| **Count** (compact form only) | "3 OF 8" and dots | same |
| **Title and line** | One short title in sentence case, one or two sentences | section 4 |
| **Reading** (some steps) | A live reading from the engine: "UMC1820 connected.", the input meter, the three Hear-yourself lights, "Song: Untitled", the recording clock | section 4 |
| **Buttons** (right, in this order) | **Back** (text button) · **Skip setup** (text button) · the step's own buttons (outlined) · its main button (filled white, dark text: the strip's default) | section 4 |
| **⌄** | Fold | 2 |

**Back** shows the previous step (it undoes nothing). **Next** appears only on steps the person may leave undone (headphones on a shared pair, the phone app) or when a step is done. When a step ticks, the strip moves on by itself after **1.2 s**, the tick shown on the rail, unless the pointer is over the strip (then it waits and the main button reads **Next**). No step is forced: a click on a later rail entry always works, and an undone step stays ○.

### 2.2 The ring and "Your turn"

- Drawn by the Stage in its own paint (`StageView::pointAt (target)`, plan section 3): a **2 pt white ring** 4 pt outside the control's bounds, corner radius matching the control's plus 4, with a 10 pt soft white glow at 25 %. It **pulses twice** (opacity 100 → 40 → 100 %, 0.8 s each) when it first appears, then stays still: a ring that keeps pulsing is a nuisance while someone plays.
- White, not amber: amber means "something is wrong", and the ringed control is not wrong, it is next. Selection is a 1 px edge with no glow, so the two are not confused.
- **After Show me** the strip's line is replaced, until the step ticks, by "Your turn: click the ringed *socket*." (the ringed thing named: "the ringed socket", "the ringed outputs", "Record take, ringed at the top right", "Play, ringed at the top"), followed by the step's next hint where there is one ("Too quiet: ..."). Back to the step's own line if the person leaves that screen, with "Show me" again.
- One ring at a time. It goes when the step ticks, when the person leaves the screen it is on, or when the strip is closed.
- Targets (each a thing the Stage already draws): the **+ Add player** tab or the Band page's **Add player**; a player's **tab**; the **INPUT** block, and in its window the **input sockets** strip; the **AMP** / plugin block, or the plugin list; the *NAME*'S **OUTPUT** block, and in its window the **output sockets** strip; the footer's **CLICK**; **Record take**; **■ Stop**; **▶ Play**; the footer's **phones**. In Audio settings (a window of its own) there is no ring: the list's first row is selected instead (E1).

### 2.3 Finding the strip the first time

- **Slide-in, once.** On the first launch the strip rises from behind the footer, 250 ms, ease-out, after the window has drawn. Only the first time it ever opens (`firstRun` absent); never on reopening from Help, never after a step.
- **Pointer line on the empty Band page.** While the guide is open and the band is empty, the Band page's empty state reads: "**No players yet.** Add the first player: say what they play, then plug them in." then, under **Add player**, in `--pt-text-3`: "The setup guide below takes you through it." with a small down arrow ↓. Without the guide (skipped or finished) that line is not there.

## 3. The steps in order

| # | Rail word | Title |
|---|---|---|
| 1 | Interface | Plug in the audio interface |
| 2 | Band | Add everyone who is playing |
| 3..n | *Mike*, *Sam*, *Mason* (one per player) | *Mike*: plug in · headphones · hear yourself (three parts) |
| n+1 | Record | Record a take |
| n+2 | Play back | Play it back |
| n+3 | Phone app (optional) | Control it from your phone (optional) |
| – | (none) | The finished line |

**Each player is one step with three parts** (plug in, headphones, hear yourself), in that order, then the next player (decided, Revision A). The part shown is named in the title ("Mike: headphones"); the rail entry ticks when all three are done. A player with two live instruments plus a microphone has one plug-in part per live instrument; standby instruments are not asked about.

**With E2 the first launch opens on step 2** (Band) when the interface was found and opened: Interface is ✓ on the rail and the person never sees step 1 unless they click it or something is wrong.

## 4. Each step

Words in "quotes" are what the strip says. *Italic* names are the band's. **Bold** names are buttons. "Ticks when" is read from the engine four times a second (plan section 2). "Points at" is the ring. Engine functions are the plan's; **[B1]**, **[B2]**, **[B3]**, **[U1]**, **[E1]**, **[E2]**, **[U2]** mark work to be built first (U2 is this spec's).

### 4.1 Interface

| | |
|---|---|
| Title | "Plug in the audio interface" |
| Line | "Plug it into this Mac by USB and switch it on. Everyone's instruments and headphones plug into it." |
| Reading | Green dot, "UMC1820 connected." (the device's name; rate, latency and channel counts stay in the footer and Audio settings) |
| Buttons | **Choose the interface** (`MainComponent::showAudioSettings`, with the plain list at its top **[E1]**) · main: **Next** once ticked |
| Ticks when | `Engine::deviceRunning()` and `needs::isInterface (name)`, and `platform::microphoneAccess() != refused` **[B1]** |
| Points at | The footer's audio read-out (where the interface's name lives every day after) |

Shown on a first launch only when E2 did not find exactly one interface, or when clicked on the rail.

**Blocked forms:**

- **No interface (the Mac's own speakers and microphone).** Amber edge. Title "No audio interface found". Line: "Sound is going through the MacBook Pro Speakers. Plug in the interface, or carry on without one: it works, with more delay." (the device's own name). Buttons: **Choose the interface** · **Carry on without one**. Carrying on marks the step – for this run and adds, before the first plug-in part: "Put headphones on the Mac first: a microphone into the Mac's speakers howls." The engine cannot tell headphones from speakers, so it never says they are plugged in.
- **The interface was there and is gone** (unplugged during the guide, `watchDevice`). Step 1 goes back to ○ and the rail's entry turns amber; the strip does not jump back. The help line already says "the audio interface is not connected. Sound comes back by itself when it is connected."
- **Microphone access refused [B1].** Amber edge. Title "The Mac is not letting Live Room hear the inputs". Line: "macOS calls every input 'the microphone', guitars too. Open System Settings › Privacy & Security › Microphone and turn on Live Room." and, **only if G10 finds a restart is needed**, "Then quit Live Room and open it again." Button: **Open Microphone settings** **[U2]**. Stays blocked until B1 reads `allowed`. If B1 reads `notAsked`: "The Mac will ask whether Live Room may use the microphone. macOS calls every input 'the microphone', guitars too: choose Allow." **Not verified:** when the macOS question appears (plan 4.2) and whether a restart is needed: plan G10, by hand.
- **Windows.** Line when the device is not ASIO: "Choose the interface's own driver in Audio settings (its name ends in ASIO). Windows Audio works too, with more delay." The Firewall is never mentioned by the strip.

### 4.2 Band

| | |
|---|---|
| Title (no players) | "Add everyone who is playing" |
| Line | "Click what each person plays, one at a time. You can add more later." |
| Buttons | main: **Add player** (`StageView::showAddSheet`: the + Add player tab and its six tiles) |
| Title (one or more) | "*Guitarist* is in the band. Anyone else?" |
| Line | "Click what the next person plays, or carry on if that is everyone." |
| Buttons | **Give them a name...** (outlined; the tab menu's existing Rename, for the newest player) · **Add another player** · main: **That's everyone** |
| Ticks when | `engine.playerCount() > 0` and **That's everyone** pressed (or a later step shown). The rail reads "Band · 3" |
| Points at | The Band page's **Add player** while empty, then the **+ Add player** tab |

Choosing a tile opens the new tab on INPUT (`StageTabs::added`); the strip stays on "Anyone else?" so a whole band can be added in a row. **That's everyone** moves to the first player and opens their tab. Default names are job words ("Guitarist", "Drummer": `defaultMemberName`), hence **Give them a name...**.

### 4.3 One player: three parts

"Show me" always opens their tab first (`StageView::showTab`).

#### a. Plug in (one per live instrument)

**Guitar, bass, vocals, audio source (an interface input):**

| | |
|---|---|
| Title | "*Mike*: plug in the electric" (the instrument's name, as on its chip) |
| Line (no input chosen) | "Everyone else, stop playing for a moment. Mike, play: the socket that lights up is yours. Click it." For a guitar or bass the line adds "A guitar or bass goes in an input with an INST button: press it in." |
| After Show me | "Your turn: click the ringed socket." |
| Line (chosen, nothing yet) | "Play something: the bar should move." (glossary) |
| Line (clipping, `inputClipped`) | "Too loud: turn that input's GAIN knob down a little, then click CLIP to clear it. If it lights again, turn down a little more." |
| Line (too quiet: the held loudest of the last 30 s below the AIM band) | "Too quiet: turn that input's GAIN knob up until your hardest playing reaches AIM." |
| Reading | A 200 pt input meter with the AIM band and the CLIP light, from `Member::inputLevel`, `inputClipped` (before a choice: `Studio::inputLevel` of the lit socket, labelled "IN 3") |
| Buttons | main: **Show me** (`StageView::showPage` on INPUT) |
| Ticks when | `Studio::notChosen (member)` is empty and the level has once gone above -50 dB (too quiet or too loud does not stop the tick: they stay as hints while the part is shown) |
| Points at | The INPUT block; once its window is open, the **input sockets** strip with a level light on each socket **[U1]**, the ring on the lit one |

Without U1 the line falls back to "Click the input number the cable is plugged into", which is worse: the numbers on the front of an interface are small and the room is dark. U1 is the one piece of new drawing this guide most needs.

**Vocals extra:** after 10 s with an input chosen and no sound: "A microphone often needs 48V switched on at the interface (a button marked 48V or Phantom)." Words only; nothing knows about phantom power.

**Keys or a drum kit over MIDI:**

| | |
|---|---|
| Title | "*Mason*: connect the kit" |
| Line | "Connect the kit's module to this Mac by USB, or with a MIDI cable from the module's MIDI OUT to the interface's MIDI IN. Then hit a pad." |
| Reading | "Notes arriving" with the last-hit light (`drumHits`) |
| Buttons | main: **Show me** (INPUT block, **Played from**: `setMidiInput`) |
| Then | "*Mason*: choose the kit's sound" · "The kit makes no sound until a drum plugin plays it." · reading: the plugin's name, "Loading Superior Drummer 3..." (`needs::Why::loading`), or "Looking for plugins..." while `Engine::isScanning()` · **Show me** (the plugin block and list: `Engine::choosePlugin`, `pluginChoices (drums)`) |
| Ticks when | `notChosen` empty (Played from chosen and a plugin loaded, or the kit module's own sound) and a note seen once |
| Blocked: no drum plugin | Amber. "No drum plugin is on this Mac. Use the kit module's own sound instead: plug the module's outputs into two inputs side by side." · **Show me** (Advanced › **Kit module's own sound**, `setModuleSound`); it then has the meter as above |
| Blocked: the plugin failed | The existing words ("Superior Drummer 3 could not be loaded", "... is not on this Mac") and **Load it again** |

Nothing is said about which pad sends which note: Drum pads... stays where it is.

#### b. Headphones

| | |
|---|---|
| Title | "*Mike*: headphones" |
| Line | "Find the headphone socket Mike will use: the interface's PHONES socket, or a headphone amp plugged into its outputs. Then click the outputs that socket plays." |
| Second line (band of three or more players, while some player still has no outputs; in the compact strip it goes to the help line, as two sentences do not fit in 56 pt at 1240 wide) | "More players than headphone sockets? A headphone amp plugged into free outputs gives each player their own." |
| After Show me | "Your turn: click the ringed outputs." |
| Reading | none (the OUTPUT window's socket strip shows who is on each pair) |
| Buttons | main: **Show me** (the *NAME*'S OUTPUT block, its sockets strip: `Engine::setMixOutput`) |
| Ticks when | `needs::ears (player) == fine` |
| Points at | The *NAME*'S OUTPUT block, then the output sockets strip |

No pair number is given for a PHONES socket: which outputs it plays is fixed by the interface's hardware and the Mac is not told. The second line's "three or more" is the trigger only; it says "More players than headphone sockets?" as a question because the engine cannot count sockets.

**Fewer outputs than players.** The line does the arithmetic (plan 4.3) from `outputChoices()`: "This interface has 4 outputs. The speakers use 1-2, so 3-4 is the last free pair. Mike and Sam can share it, or each take one output (the same sound in both ears)." A pair already someone's shows **ALSO SAM** (glossary); choosing it ticks the step, and the line says "Shared with Sam's mix: you both hear the same thing." **Next** is offered at once (sharing is a fine answer).

**One pair only (the Mac, a small interface).** Part b is – for every player: "Everyone hears the Main mix on Outputs 1-2. A bigger interface gives each player a mix of their own." (Owner's point 6: `needs::ears` then stops calling this "No headphones chosen".)

**A ninth player** (`maxMixes` = 8): "*Nina* has no mix of their own: the band already has eight. Nina can share someone's outputs."

#### c. Hear yourself

| | |
|---|---|
| Title | "*Mike*: can you hear yourself?" |
| Line | "Put the headphones on and play. Turn the headphone knob up slowly." |
| Reading | Three lights, each **green** while sound has passed it in the last two seconds, grey otherwise: **COMING IN** (`Member::inputLevel`) › the middle one, named after the chain: **THROUGH THE AMP** (an amp plugin), **PLAIN SOUND** (DI or Direct, e.g. most vocals; was AS IT COMES IN), **THROUGH THE EFFECTS** (Direct with effects, e.g. a voice with reverb), **THROUGH SUPERIOR DRUMMER 3** (an instrument plugin, by name) (`sendLevel`) › **TO MIKE'S HEADPHONES** (`mixMeter` of the player's mix) |
| Buttons | **Not yet** · main: **Yes, I hear it** |
| Ticks when | **Yes, I hear it** (kept in memory for this run only; the engine cannot know what reaches ears). Always pressable |
| Points at | The *NAME*'S OUTPUT block |

**Not yet** opens the strip to a short list. First the causes the engine can see, each with its existing words and **Show me**, only those that apply: "Muted for everyone" (the mute node) · "Muted in this mix" (the strip's M) · "Mix level at the bottom" (`mixLevelDb` below -40; the headphone fader) · "Outputs 3-4 not connected" · "*Plugin* could not be loaded" (**Load it again**). Then always the ones it cannot see: "The headphone knob may be turned down (on the interface or the headphone amp)." · "Check the headphones are in the socket that plays the outputs Mike chose (3-4)." · "Press K, then Space: you should hear a click. Press Space again to stop." (keys drawn as key caps; the strip presses nothing; `setClick`, `setPlaying`, heard in each mix with Hears the click on).

### 4.4 Record

| | |
|---|---|
| Title | "Record a take" |
| Line (count-in 0 bars, a band that set it so) | "When everyone is ready, press Record take. Recording starts at once: start playing after the press, and press Stop when the song ends." |
| Line (count-in 1-4 bars; a new band has 1) | "When everyone is ready, press Record take. You hear 1 bar of clicks first, then play. Press Stop when the song ends." (with "The click stops after the count-in: press K to keep it going." when the click is off) |
| After Show me | "Your turn: press Record take, ringed at the top right (or R)." |
| Reading | "Song: Untitled" |
| Buttons | main: **Show me** (rings Record take). The strip has no record button of its own |
| While recording | Red dot on the rail. Title "Recording take 1", line "Press Stop when you are done.", reading the clock. Ring on **■ Stop** |
| Ticks when | `Studio::bandTakeCount() > 0` **[B2]** and not recording |

Count-in facts (checked in the code, Revision A15): `Studio::countInBars()` is 1 bar for a new band; whatever the band saved otherwise; a count-in, when set, is always heard; after it the click plays only if it is on.

**Left out, some.** From `Studio::recordTarget().leftOut`: "A take now would leave out Mason's vocals (no input chosen)." in `notChosen`'s words; **Fix** (`goToFix`) · main **Show me** (recording without them is fine: the real Record take, ringed).

**Refused.** Amber. Title "Nothing can be recorded yet". Line: `Studio::nothingToRecord()`'s words unchanged, e.g. "Nothing can be recorded yet: Mason's drums (electronic kit not chosen), Yash's electric (no input chosen)." Main **Fix** (the first one's `goToFix`). Does not tick. After a press that failed otherwise (device, disk, rate): `Studio::message()` as the help line shows it, with its link.

### 4.5 Play back

| | |
|---|---|
| Title | "Play it back" |
| Line | "Take 1 kept. Press Play to hear it." |
| After Show me | "Your turn: press Play, ringed at the top (or Space)." |
| While playing | "Take 1 is playing." |
| Ticks when | `Studio::isPlaying()` for two seconds since a take exists |
| After | "Every take is kept in the Studio tab, to edit and mix later." · **Open the Studio** (`showStudio`) · main **Next** |

### 4.6 Phone app (optional)

| | |
|---|---|
| Title | "Control it from your phone (optional)" |
| Line | "Each player can set their own headphone mix and sound from their phone. Put your phone on the same Wi-Fi as this Mac, then scan the code with its camera." |
| Reading | "No phones connected" / "2 phones connected" (`StageTabs::phonesSeen`) |
| Buttons | **Not now** · main: **Show the code** (`MainComponent::showPhones`) |
| Ticks when | A phone has connected, or Not now |
| Points at | The footer's phones read-out |

### 4.7 The finished line

- Title "The band is set up."
- Line "Press Record take whenever you want to record. Help › Set up the band... brings this guide back."
- Main **Done** (writes `firstRun="finished"` **[B3]**, closes the strip).

With steps left (○): "The band is set up, except Sam's headphones." The ○ entries stay clickable; **Done** still closes.

## 5. Skip setup

**Skip setup** is on every step. It changes the strip's body, in place (no dialog), to: "Skip setup? Help › Set up the band... brings it back any time." **Keep going** · **Skip** (main). **Skip** writes `skipped` **[B3]**, closes the strip, and the help line says once "Help › Set up the band... brings the setup guide back." **Keep going** (or Escape here) restores the step. A confirm because a skipped guide never comes back by itself and Skip sits beside Back; in place because one extra click is enough.

## 6. Opening it again: Help › Set up the band...

- New command `cmdSetUpRoom` (plan section 1), labelled **Set up the band...**, under Keyboard shortcuts. Opens the strip on the Stage whatever the flag says (no slide-in); writes the flag only if absent.
- **On an existing band** it walks that band: every step on the rail, done ones ✓, opening at the first not done. All done: the finished line; each rail entry still shows where it lives.
- Hear yourself is not remembered between runs: on reopening it is ○ for every player until pressed again (the check that matters on a new day).
- **While a take is recorded:** the help line says "Not while recording: press Stop first." and nothing opens. If the strip is open when a take starts (from a phone), it shows Record's recording form and greys its other Show me buttons.

## 7. Keyboard and access

- **No global keys added.** Single letters belong to the Stage and Space plays.
- **Tab** reaches the strip after the Stage's own controls; **Return** presses the focused button, or the main button when the strip has focus.
- **Escape** never skips or closes the guide. On the Skip confirm it means Keep going; otherwise it gives focus back to the Stage.
- Optional: **⌘ ]** / **⌘ [** for Next and Back, listed in the Help menu (not used in `Design/02-direction.md` section 10; to be checked against the built key map).
- VoiceOver: the rail is a list ("Interface, done, 1 of 8"); a new step is announced by its title; the ring as "Next: Record take, top right".

## 8. The help line while the guide is open

Hovering: **Show me** "Opens the screen where this is set and rings the control. Nothing is changed for you." · **Skip setup** "Close the guide. Help › Set up the band... brings it back." · a rail entry "Mike: plug in ✓, headphones, hear yourself. Click to see it." · **Yes, I hear it** "Only you can tell: Live Room can see sound going out, not reaching your ears." The orange "to fix" line still shows: the guide and it name the same problem in the same words (`needs::`).

## 9. Words (proposed for `docs/glossary.md`)

| Use | Means | Do not use |
|---|---|---|
| **Set up the band...** (Help menu) | Opens the setup guide | Set up the room, Wizard, Onboarding, Tutorial |
| **Setup guide** (help line, pointer line) | The strip | Walkthrough, wizard, tour |
| **Show me** | Opens the screen where a step is done and rings its control | Go, Fix it, Take me there |
| **Your turn: click the ringed ...** | What the person does after Show me | Click here |
| **Skip setup**, **Keep going** | Close the guide for good / do not | Dismiss, Cancel |
| **That's everyone** | The band step is done | Done, Finish adding |
| **Give them a name...** | Renames the newest player (the tab menu's Rename) | Rename (here) |
| **Yes, I hear it**, **Not yet** | The person's own check | OK, Confirm, Test |
| **Carry on without one** | Use the Mac's own sound | Skip, Ignore |
| **Coming in**, **Through the amp** / **As it comes in** / **Through the effects** / **Through** *plugin*, **To** *Name*'s **headphones** | Hear yourself's three lights | Input, Insert, Send, Bus, Going out on |
| **Phone app** (rail) | The phone remote step | Companion, Remote |
| **Song:** *name* | The song a take goes into | Into |

## 10. Where this departs from the plan, or needs a choice

1. **One player at a time** (decided): each player's plug in, headphones and hear yourself together. The plan has three band-wide steps. Same functions and ticks; only the order of `firstrun::steps` differs.
2. **Moves on by itself** 1.2 s after a tick (unless the pointer is on the strip).
3. **Skip has a one-line confirm in place.** The plan closes at once.
4. **U2** "Open Microphone settings" (opens the macOS privacy page; message thread, beside B1). Not built: the words stay, the button goes.
5. **Give them a name...** calls the existing rename; a command, not a second home.
6. **The count-in.** The plan says "The count-in is always heard". In the code it is 0 bars by default (`countInBars`), so a first Record take starts at once with no clicks. The Record words follow the setting (4.4). **Resolved (owner, 2026-12-23):** a new band gets one bar of count-in (built in 26512c3); a band's own saved setting is kept. The words follow the setting.
7. **Words only, no detection:** the INST line, the 48V line, "Put headphones on the Mac first", "More players than headphone sockets?".
8. **Too quiet** uses the held loudest of the last 30 s against the AIM band (the reading the INPUT window already keeps); confirm with audio-engine that it is readable on the message thread as the window reads it.
9. **Identity colours:** `tokens-tabs.css` now holds the 2026-12-23 defaults (a40ff95: drums e8d24a, guitar f7a64f, bass 4fd3d9, keys b58cf2, vocals 5fd38d, other 8a94a6), changed with this design; the older mock-ups that link it now show the new colours.

## 11. Every element and what backs it

| Element | Backed by | Status |
|---|---|---|
| First launch only, slide-in once | `ui::hints` `firstRun`, launch rule | **[B3]** |
| Pointer line on the empty Band page | the Band page's empty state, shown while the guide is open | small, in G5 |
| Steps, states, words | `firstrun::steps (Engine&)` reading `needs::`, `Studio::notChosen`, `deviceRunning`, `playerCount`, `ears`, `recordTarget`, `bandTakeCount`, `isPlaying`, `phonesSeen`, `countInBars`, `clickOn` | new (G4); B2 for Record |
| Ring, "Your turn" | `StageView::pointAt (target)` | new (G5) |
| Show me | `StageView::showTab`, `showPage`, `goToFix`, `showAddSheet`; `MainComponent::showAudioSettings`, `showPhones`, `showStudio` | exist |
| "UMC1820 connected." | `deviceRunning`, the device's name, `needs::isInterface` | exist |
| Plain interface list | `Engine::listedDevices`, `useDevice` | **[E1]** |
| First run opens the one interface, guide opens on Band | device opening rule | **[E2]** |
| Microphone access | `platform::microphoneAccess()` | **[B1]**; **[U2]** for the button |
| Socket lights | `Studio::inputLevel (input)`, `inputClipped` on the Stage's sockets strip | **[U1]** (architect reviews the metering cost) |
| Input meter, too loud, too quiet | `Member::inputLevel`, `inputClipped`, the held loudest | exist (10.8) |
| Notes arriving | `drumHits` | exists |
| Hear yourself lights | `inputLevel`, `sendLevel`, `mixMeter`; the middle word from the chain (plugin kind, Direct, effects) | exist |
| Not yet causes | `muted`, `sends[..].muted`, `mixLevelDb`, `needs::ears`, `needs::Why` | exist |
| Record words | `countInBars`, `clickOn`, `isRecordingBand`, `recordTarget().leftOut`, `nothingToRecord()`, `message()` | exist |
| Take counted | `Studio::bandTakeCount()` | **[B2]** |
| Phones count | `StageTabs::phonesSeen` | exists (G6 to confirm) |

Not drawn because nothing backs it: a test tone, a "headphones plugged in" check, the number of headphone sockets, which outputs a PHONES socket plays, phantom power or INST state, the gain knob's position.

## 12. For the beginner-advocate (final pass)

1. Does "Your turn: click the ringed socket" make clear the person does it, not the guide?
2. The middle light's changing name (Through the amp / As it comes in / Through the effects): clear, or would one fixed word be better?
3. "More players than headphone sockets?" shown from three players up: helpful, or noise for a band that already has a headphone amp?
4. The Record line when there is no count-in ("start playing after the press"): enough, or should the owner's choice in 10.6 be made?

## As built (G4/G5, 2026-12-24)

What the build settled that the text above leaves open, or where it differs:
- **The flag** (`hints.xml`, per computer): besides `finished`, `skipped` and `notNeeded`, the value **`started`** is written when the guide opens at launch, so that quitting half way brings it back at the next launch even after players were added (the plan's rule alone would write `notNeeded` for a band with players). Help > Set up the band... opens it whatever the flag says.
- **Interface, two devices** (architect's second review): when sound comes in through one device and goes out through another, step 1 does not say "No audio interface found"; it says "Sound comes in and goes out through two devices" and its button is **Open Audio settings** (the More part, where both are chosen). "Is an interface" comes from the device list's row in use, as `Engine::currentDeviceIsInterface()`.
- **The refused microphone** keeps "Then quit Live Room and open it again." (G10, noticing the change without a restart, is not established).
- **One pair of outputs** (`needs::hearsMainMix`): a player's OUTPUT block and Band card no longer show an orange "Off"; they read **Main mix**, and the hover says "*Name* hears the Main mix with everyone: this audio device has one pair of outputs." The "No headphones chosen" warning is not given on such a device. In the chain the player's OUTPUT block then has a grey label (as SPEAKERS OUTPUT), no dot, the headphones icon not crossed out and the words **Main mix**; the Band card's OUTPUT reads the same, with More me dimmed (it acts on a mix of their own).
- **Hear yourself on one pair** (fix round, 2026-12-24): the third light reads **TO THE SPEAKERS** and follows the Main mix's meter (a player's own mix is not running then). The line reads "Everyone hears the Main mix through *MacBook Air Speakers*. Put the headphones on and play." with "An audio interface with more outputs gives each player a mix of their own." under it (the 4.3b sentence, split so neither row is cut, and without "Outputs 1-2"). Not yet says "Check the headphones are plugged into this Mac (or turn the Mac's volume up)."; on an interface with one pair, "...plugged into *UMC204HD*'s PHONES socket."
- **Middle light**: **PLAIN SOUND** (as DI's "plain electric") replaces AS IT COMES IN; THROUGH THE AMP, THROUGH THE EFFECTS and THROUGH *plugin* stay.
- **Too loud while green**: while the input's clip mark is on, Hear yourself's first light is red **TOO LOUD**, the line is the too-loud line, Show me (to the INPUT window) is the main button and Yes, I hear it plain; a plug-in part held while clipped offers Next plain and Show me main. The finished line, with a clip mark lit, reads "Almost: *Mike*'s *electric guitar* is too loud." and what to do.
- **The Mac's own microphone** (no interface): no GAIN or INST in words or in the INPUT window's drawing (the drawing is left out); too loud is "Too loud: play softer or move further from the Mac, then click CLIP to clear it."; the INST sentence is not said.
- **Titles** name the instrument as the tab does: "plug in the electric guitar".
- **Phone app, Not now**: "–" (not needed), not a tick; it ticks only when a phone connects.
- **Elsewhere**: "Leave the audio interface?" now starts "Everyone's headphones will go quiet: only this Mac's speakers will play." and its button is **Switch to the speakers**; Audio settings' More has "Leave these as they are unless someone who knows asks you to change them." above the panel; the help line's "Not while recording: press Stop first." clears at Stop.
- **Which input lights** (U1) is asked only for the plug-in part shown, with the strip on screen and unfolded (architect's narrowing (a), realtime-rules 3.17).
- **Before anyone is added** the rail shows one entry, **Players**, that becomes one entry per player; Record is not amber while the players before it are still to do.
- **Compact strip** (window under 760 tall): the second sentence moves to the help line; the INPUT window's front-panel drawing is left out when it would not fit above the strip.
- **The ring** goes when its screen is left (the plugin window cannot be drawn over: the ring is on the player's tab instead).
