# The built-in amp: design spec

Phase 3 of `docs/nam-plan.md`, with the owner's answers in its section 8a. Mockup: `Design/mockups/amp.html`, for layout and words only: its head, cab and pedal are flat stand-ins and must not be shown to the owner (the owner, 2026-12-12: "that amp looks terrible"). There are no still pictures until the rendered gear of A16 exists. Rules this follows: `Design/02-direction.md` (above all **one home per setting**), `Design/03-stage.md` revisions U, T and S (the equipment room, the sidebar, the plugin beside it), and the glossary. Its proposed new words are in A12.

**Status:** proposed on 2026-12-12 and reviewed by the beginner-advocate the same day (A15 lists what changed). Revised the same day after the owner saw the mockup: the amp has no name (A12, A14.1), and its pictures are photoreal renders (A16). The engine is being built by plugin-host now. **Nothing here may be drawn before the engine part behind it exists** (A13 lists what each part needs). **A17 (2026-12-12, proposed): pedals of the band's own** on the Pedals page, with its own mockup `Design/mockups/pedals.html`.

**Its name is Neural Amp Modeler**, the name of what it is (the owner, 2026-12-12: "Shouldn't the plugin list just say NAM or Neural Amp Modeler or something"). It is not given a Live Room product name. It is listed like every other plugin: its name, then a grey maker line, **"Built in · plays .nam amp sounds"**. The name also helps players recognise the `.nam` files they add. **NAM** is used only where space is tight (A12). In this spec, "the amp" means this built-in plugin, and "an amp sound" means one `.nam` file.

---

## A1. What it is, in one paragraph

To a player, the built-in amp is a plugin like Tone King or Archetype Nolly. It is first in the plugin list for guitars and basses, it opens beside the sidebar in Gear, and it is saved with the band, in scenes and in presets. It differs in three ways:
- **It is always installed.**
- **Its page is ours:** three pages, Pedals, Amp and Cab, under one strip, in the manner of the Neural DSP plugins.
- **Its sounds are files that players add themselves:** amp sounds (`.nam`) and cabs (`.wav`). The first release has no sounds of its own (8a). The empty state is therefore the first thing every player meets, and it has to teach them (A6).

## A2. Where it shows

Everything in `03-stage.md` U and T holds. The amp opens where every plugin opens: in Sound, to the left of the sidebar.

| Way in | Opens on |
|---|---|
| **Open Neural Amp Modeler** on the sidebar's Sound card, a double-click on the player in the live room, **Sound** on their card | The page the player last looked at in this run of the app, else **Amp** |
| In the equipment room, a click on the **head** | **Amp** |
| In the equipment room, a click on the **pedals** | **Pedals** |
| In the equipment room, a click on the **cab** | **Cab** (new: the cab is a piece of its own; plan 3.2) |
| In the live room, a double-click on the head, pedals or cab | The same pages. A single click opens Gear, as on every piece |
| A phone or a scene changes the amp | Nothing moves. The page in view follows the new values, and the room shows the new head with T4's outline |

- **Turning a page is silent and free.** It never marks anything edited, and it works during a take (plan 2.8). So unlike the Neural DSP plugins (U13), a click on the pedals goes straight to the Pedals page.
- **The fold rule (U3) never applies.** The amp's page can be resized, so the sidebar always stays beside it, down to the smallest window. At 1240 x 660 the space beside the sidebar is 920 x 498: the strip and the page row keep their size, and the pictures below them scale down, keeping their shape.
- **Own window** works as for any plugin (S5): the same view in a window of its own, 1120 x 740 at first, which can be resized. The page shows in one of the two places, never both.
- **Hover lines in the rooms**, two sentences as in U3:
  - "Yash's amp. Crunch, for their electric, the live one. · Click: their gear · Double-click: the amp"
  - "Yash's cab. 2 x 12, for their electric. · Click: their gear · Double-click: the cab"
  - "Yash's pedals. · Click: their gear · Double-click: the pedals"
  - In the equipment room, "Click: the amp" (and the cab, the pedals), as for the other plugins there.

## A3. The page's frame

At 1440 x 900 the place is 1120 x 738. From the top (rebuilt 2026-12-12 after the owner: "I really like the slimmer bar with white filling it until it clips and becomes red. I also think we should move the pedal, amp, cab selection up into the top bar with the preset under them. The arrows between them can go away."):

```
+------------------------------------------------------------------------------+
|| INPUT LEVEL  TRANSPOSE   GATE      [pedal] [head] [cab]   DOUBLER  OUTPUT LEVEL||
||    (o)      (-) 0 (+)    (o)        Pedals   Amp    Cab      (o)       (o)    ||
||   0.0 dB     as tuned  -70.0 dB      < Crunch        v >  6 ms · tight 0.0 dB  ||
||  Play something: the b... (on)                              (on)            ||
+------------------------------------------------------------------------------+
|                (the line under the strip: "... now plays through Crunch.")   |
|  THE PAGE: the picture with our knobs on it, now 84 pt taller                |
+------------------------------------------------------------------------------+
```

**The strip is 110 pt and holds everything above the picture.** The left group (the input meter, INPUT LEVEL, TRANSPOSE, GATE, in the order the sound goes) and the right group (OUTPUT LEVEL, the output meter) stay at the ends. **Between them, centred on the page's middle line** (the window's horizontal middle, the same line as the gear's middle: the owner, "needs to be centered"), stand the three pages, **Pedals, Amp, Cab**, with **no arrows** between them (the owner), and **directly under the three, the chooser** (‹ name ▾ ›), its middle on the same line, under Amp's middle; on the Cab page the Cab switch hangs at its right and does not move it. Checked to within 1 pt (`Tests/amp_page.py` 5c). The old chain row and chooser row are gone, so the picture gains 84 pt (it was 96 + 64 + 44 = 204 above the picture, now 110). Under the strip, on the Amp and Cab pages, a 22 pt line holds the sentences that used to stand under the chooser ("Yash's electric now plays through Crunch.", the one-time note, the Cab's position line); the picture starts under it. On the Pedals page the floor fills the page as before.

- **Fit (decided 2026-12-12, A14.7).** The left group is closed up so that the chain stands on the middle at every window size: its columns are **100 pt apart** (they were 140), INPUT LEVEL at 70 pt from the page's left edge, TRANSPOSE at 170, GATE at 270, and the Transpose stepper is 104 pt wide (it was 120). The left group then ends at about 310 pt (the Gate's read-out), and the right group starts about 115 pt from the right edge; **OUTPUT LEVEL stands 70 pt in from the right edge**, mirroring INPUT LEVEL. The three pages take 138 pt either side of the middle, so centring fits from a page **904 pt** wide, below the smallest window's 920 (1240 x 660): **centred at every window size**, checked within 1 pt on all three pages at 1440 x 900 and 1240 x 660 (`Tests/amp_page.py` 5c and 11). Only on a page narrower than 904 pt, which no window the app allows gives, do they fall back to the gap between the groups so nothing overlaps. The chooser's name is at most 300 pt at 1440 and about 220 pt at 1240 (its left half stays clear of the Gate; on the Cab page the switch hangs at its right, clear of OUTPUT LEVEL); below 160 pt of room it shortens its words.
  - The owner first chose to move Transpose to the right group, then changed their mind the same day: "having transpose on the right is a bit confusing because it happens before everything else". So the left group keeps the signal order and closes up instead.
  - **The right group's weight.** The owner asked for "stuff to the right to balance it", then chose "add a doubler" (A14.7). The right group becomes **DOUBLER, OUTPUT LEVEL, the output meter**, left to right, the order the sound goes (the Doubler is after the cab and before Output level: `docs/nam-plan.md` 5e section 3). DOUBLER's column is 100 pt in from OUTPUT LEVEL's (at the page's width less 170), as the left group's are; the right group then starts about 215 pt from the right edge. Nothing in the middle moves: at 920 wide (1240 x 660) the Cab page's switch still has 40 pt to spare.
- **The coaching line** ("Play something: the bar should move.", then "Play loud: the bar should reach the green.") moves **into the strip, at its bottom left, under INPUT LEVEL and TRANSPOSE**, next to the meter it talks about. It stops short of the Gate's switch and is wide enough for its longer sentence (checked).
- **"Preset"**: the owner's words were "the preset under them". On this page the thing under the three is the **chooser** (the amp sound on the Amp page, the cab on the Cab page). The band's **presets** stay in the sidebar's Preset row beside the page (one home per setting, 02 section 2); the owner to say if the preset row itself should move here instead (A14).

**One surface** (the owner, 2026-12-12: "this is not one warm surface"; rebuilt the same day). Each plate has **one ground colour**: its own wall just above the gear, in the middle (the median of the wall 8 to 32 px above the gear's top over its middle half; on the amp plates, where the head's handle reaches the plate's top, the wall in the plate's top 48 px). The whole page is filled with it, **flat**: behind the strip, the chain, the chooser and the gear. The plate's wall is taken away (the wall is what can be reached from the plate's top and sides through smooth pixels), so only the gear, its floor and its contact shadows are drawn, and their edges fade into exactly that colour over about 12 plate px; anything that reaches the plate's own edge (the floor, the cab under the head) fades over 24 pt there. **No light, glow, vignette or column** anywhere. The strip and the chain have no fill and no band; there is one hairline under the strip, a slightly darker shade of the ground. Dimmed (no sound, a missing one, Cab off), the gear fades toward the same ground, so the surface stays one. On the Pedals page the board is the gear, all of it; its colour along its top is the ground, and the board's top fades into it over 72 pt (a smooth step), so there is no edge where the flat ground meets the board's texture. Checked by numbers (Tests/amp_page.py 10b): the colour behind INPUT LEVEL, behind the chain, beside the chooser and 20 pt above the gear are within 3/255 on every plate. Overlays (the card, the list, the adding panel), pop-up menus and the sidebar stay app chrome (`--lr-bg-*`). Without the pictures (A13), plain `--lr-bg-1`.

**The strip** (96 pt), on every page. **Line work**, in the manner of the amp plugins players know (the owner liked the line style of both references), in our own drawing, no gradients and no 3D: each knob is a flat disc a shade darker than the ground with a 1.25 pt off-white outline, one off-white pointer line, a thin (1.6 pt) arc in the lit colour from the start to the value, and eleven small tick dots outside it. **Input level and Output level have 0 dB at 12 o'clock**, with a slightly larger tick there, and their arc grows from 0 dB up or down; each half of the travel is linear in dB (Input level: -12 to 0 to +12 dB, the same both sides; Output level: -24 to 0 on the left half, 0 to +12 on the right, so a step left is finer than a step right). Each column, centred on its knob: the label above in small capitals, the 40 pt knob, the live value under it, and **a knob's on/off switch under its value** (the Gate's; the owner, 2026-12-12: "under them so that the knob title can be centred above"). Every knob with a switch follows the same rule. Keyboard focus is a thin ring in the lit colour, never the system's blue, **and only for the keys** (the owner, 2026-12-17: "I don't like that we draw a circle around everything I click on the NAM plugin. Seems unnecessary"): on every page of the amp (the strip, the head's knobs and switch, the pedals and their knobs, Edit pedals) the ring is drawn once Tab has brought the keys to a control, and goes at the next press of the mouse anywhere on the page. A click still gives its control the keys (the arrows turn the knob just clicked) and draws no mark; pointing at a control draws no ring either (the head's switch shows a pointing hand and its help). **A slim meter at each outer edge** (the owner, 2026-12-12; the idea taken from another maker's plugin, not its drawing): **5 pt wide**, a thin off-white outline, **filled with off-white** (the page's line colour) from the bottom, a 1 pt peak line held 1.5 s; **red only at the top of the scale** (at -0.1 dBFS or more): the bar turns red and a small **red mark** above it lights, **held 3 s, and cleared at once by a click on the meter**. One bar each: the guitar comes in mono. The input's at the far left, measured before Input level, with its good zone as **two short green marks beside the bar** joined by a faint green line (so "reach the green" still has a green to reach); the output's at the far right, after everything. Ballistics unchanged (the peaks since the last frame, falling by 15 % a frame). Nothing else: no preset row (it is in the sidebar), no input-mode controls, no input or output processing sections. Transpose (A3a) and the Doubler (A3b) came later, each at the owner's request. **Coaching** under the input meter, in grey: "Play something: the bar should move." until sound arrives; then "Play loud: the bar should reach the green." until it does; then nothing.

| Control | What it does | Words |
|---|---|---|
| **INPUT LEVEL** meter (far left) | Slim, off-white, peak; the good zone two green marks beside it (built with -18 to -6 dBFS, provisional). Red only at the top, its mark held 3 s or until clicked. It reads before the knob | Help, titled with the input ("Input 1"): "How loud Input 1 arrives from your audio interface. Turn up Input 1 on the interface until loud playing reaches the green marks." Red: "Too loud: it reached the top. Turn down Input 1 on your audio interface. Click to clear the red mark." |
| **INPUT LEVEL** knob | Engine parameter `input`, -12 to +12 dB, 0 at the start: the instrument made louder or softer before the gate and the amp | Value "0.0 dB". If it is turned while the meter stays out of the green: "This knob does not move the meter. The meter shows Input 1 as your audio interface sends it: turn up Input 1 on the interface first." |
| **GATE** | A knob with its on/off switch under its value; the knob dims while the gate is off. Before the amp. Reads in dB, as the strip's other knobs do | Help: "Silences hiss and hum between notes. Turn it up until the hiss stops when you are not playing." Value "-70.0 dB"; at its lowest the line adds "· lets almost everything through: turn it up until the hiss stops." Double-click: -70 dB |
| **OUTPUT LEVEL** knob and meter (far right) | After everything. Its one job: matching this amp to the player's other sounds. The meter: slim, off-white, red only at the top (help: "It reached the top: turn down Output level. Click to clear the red mark.") | Help: "Sets this amp as loud as the other sounds Yash uses, so switching does not jump. To be heard more in the band, use In the Main mix, top right." Value "0.0 dB" |

**Transpose (A3a, 2026-12-12; the engine is `docs/nam-plan.md` 5c, built and reviewed).** It moves the instrument's pitch by whole half steps, -12 to +12, before the gate and the amp, so a player can play a song in a lower tuning without retuning.
- **Where:** in the strip, **between INPUT LEVEL and GATE**: the order the sound goes through them (5c section 1). The owner, 2026-12-12, after trying it at the right in the plan: "having transpose on the right is a bit confusing because it happens before everything else". The three columns are 100 pt apart (A3, Fit). Title **TRANSPOSE** centred above, in small capitals like the others.
- **What it is: a stepper, not a knob:** a line-work **minus** circle, the number, a line-work **plus** circle (104 x 40 pt, the knobs' height). Why:
  - a beginner reads "-2" at once, and "a knob at two ticks left of noon" not at all;
  - the engine wants a value picked, not swept (5c section 12): a dragged knob passes through every half step, and each one is heard as the held note moving. One click is one half step;
  - the value is a whole number with nothing between, which a knob suggests and a stepper does not.
- **The read-out:** the number in the middle ("0", "+2", and "−2" with a real minus sign), and under it, where the knobs show their value, the plain words: **as tuned**, **half step down**, **whole step down**, **5 half steps down**, **octave down** (and **up**).
- **Never a mystery:** whenever it is not 0, the number stands on a filled off-white plate with dark figures, the one filled thing in the strip. A guitar that is suddenly lower always shows why (5c section 12: this is the condition for deploying it).
- **Inputs:**
  - click minus or plus: one half step;
  - click the number: a list of all 25 values, each with its words ("−2 · whole step down"), the current one ticked;
  - double-click anywhere on it: back to 0;
  - scroll: one half step a notch;
  - with keyboard focus (Tab; a thin ring in the lit colour), Up and Down step, Return or Space opens the list, Delete or 0 puts it back to 0;
  - VoiceOver: "Transpose, minus 2, whole step down".
- **Help line** (name, then text):
  - at 0: **Transpose 0 · as tuned** "Moves your guitar up or down in half steps, before the amp: play in a lower tuning without retuning. At 0 it is off; otherwise it adds a few milliseconds. Click minus or plus, or the number for a list. Double-click: back to 0. It stays with Yash: presets do not change it."
  - not 0: **Transpose −2** "You hear a whole step lower. Tune lower without retuning your guitar. Adds a few milliseconds. It stays with Yash: presets do not change it. Double-click: back to 0." (Up: "You hear 2 half steps higher, as with a capo.")
  - "A few milliseconds" is honest for the attack (2.5 to 4.5 ms, 5c section 5); a low note that rings can lag up to about 25 ms. If players feel it, the help line says so.
- **It stays with the player** like Input level and Output level: presets do not change it and it never makes a preset read edited; scenes keep it. It can be changed during a take.
- **Phones:** a list of 25 in Levels, with the same numbers, from the parameter as built (5c section 2).
- **Later, not built:** the sidebar's Sound card could show "Transpose −2" after "Crunch · 2 x 12", so that it shows without the page open. That is the sidebar's code, not the page's.

**The Doubler (A3b, 2026-12-12; the engine is `docs/nam-plan.md` 5e, built in D3 and D4; the page's control, the one-output line and the Mixes tab's pan and line built at D7, 2026-12-13, `Tests/amp_page.py` 5d).** The owner: "add a doubler". It makes one guitar sound like two takes of the same part: what is played on the left, on time, and a copy a moment behind on the right, as if the part were recorded twice. (Changed after the beginner-advocate's review, 2026-12-12: the words quoted below are theirs.)
- **Where:** in the strip's right group, **before OUTPUT LEVEL** (A3, Fit): DOUBLER, OUTPUT LEVEL, the output meter, in the order the sound goes. Title **DOUBLER** centred above.
- **What it is: one column, like the Gate's**: the knob is **Spread** (`doublerSpread`), its read-out under it, and the Doubler's **switch** (`doubler`, off at the start) under the read-out (A3's rule: a knob's on/off switch under its value). While the Doubler is off the knob dims to 45 %, as the Gate's does; it can still be turned and keeps its value.
  - **Spread is a time** (changed 2026-12-12: the owner chose Neural DSP's way, `docs/nam-plan.md` 5e): **how far behind the second guitar plays, 5 to 20 ms, starting at 6 ms** (the start is settled by the owner's ear at D2b). Low is tight, like two players locked together; high is loose, more like two separate takes, and on fast playing it can sound like each note is played twice. Three words for where it is: **tight** (5 to 8 ms), **medium** (9 to 14), **loose** (15 to 20). Each struck note's copy comes Spread plus a little more by chance (up to 10 ms), as a second player would be; that is not a control.
  - The two guitars are **always fully apart**: the played take on the left, the copy on the right at the same level. No other control: no placing, no level for the copy, no mix of the two (5e section 6). (Until 2026-12-12 Spread was a placing, 0 to 10; nothing was built with that meaning.)
  - Why one column and not a switch beside a knob: the strip already has the pattern (GATE), so a player who knows one knows the other, and it keeps the right group two columns, balancing the left group's three.
  - Why the knob is not called DOUBLER SPREAD on the page: the column's title says Doubler; the read-out says **Spread**. The phone's list has no column, so there the knob's name is **Doubler spread** (below).
- **The read-out:** **6 ms · tight**, the time and its word (it fits the 100-pt column: the longest, "20 ms · loose", is about 80 pt): whole milliseconds at rest, one decimal (**7.5 ms · tight**) only while it is being turned (advocate N1). The knob's name, Spread, is in the help line and VoiceOver.
- **Inputs:** as every strip knob (drag, Shift-drag fine, scroll, keys with focus, double-click: back to **6 ms**) and as the Gate's switch (click, Space with focus). **Turned while the Doubler is off**, the switch under it lights its outline in the lit colour for 1 s, so the reason nothing changes is in view (advocate N2). VoiceOver: "Doubler, on" / "Doubler spread, 6 milliseconds, tight".
- **The output meter stays one bar** (decided for plugin-host before D3): it shows the **louder side**, as `readOutputPeak` gives it now and as every two-sided channel's meter in the Mixes tab does. Why:
  - the one thing the meter asks of a player is "turn down Output level when it goes red", and that is the same for either side;
  - the right side is the played take's own samples, later, at the same level (5e section 6), so it is never louder than the left, the played take, which the meter already measures;
  - it stays the mirror of the input's one bar, and 5 pt bars in pairs would be two things to read where one does the job;
  - no second peak to build. If the owner later wants to see the two sides, that is a new request, not this one.
- **When the player cannot hear it** (`Engine::hearsTwoSides (player)` false while the Doubler is on: the player's own mix plays from one output, or, with no mix of their own, the Main mix does). The strip's **bottom right**, mirroring the coaching line at its bottom left: **Yash can't hear the Doubler: one output**, right-aligned, ending at the output meter, starting no further left than the right group (about 185 pt), in the coaching line's grey, at 93 pt (under the switch, which ends at 90). Too wide for a long name: drawn up to 15 % narrower, then the short form **Doubler not heard: one output**. It is not orange: nothing is broken, the player hears the plain guitar. **It is a link** (the beginner-advocate's D7 pass): underlined while pointed at, and a click opens the Mixes tab on that player's mix with Hears through's menu open (with no mix of their own: the Main mix, Output open), as "No headphones chosen" on a Stage marker does. Where the chooser's row leaves room (it may reach up to 90 pt left of the right group, 12 pt clear of the chooser) it ends **· see Hears through** (**· see Output**). Pointed at, the help line gives the whole reason (below) and ends "Click: Yash's mix, with Hears through open." It shows only while the Doubler is on. (Advocate M1: "hears one guitar" read as a fault and did not name the Doubler.)
  - The Main mix on one output (the room hears the plain guitar) is not said on the page: the page is about this player's ears. The switch's help line says it, so it is never a mystery.
- **It stays with the player**, like Input level, Output level and Transpose: presets neither hold nor move it, it never makes a preset read edited, and scenes keep it ("a doubled chorus is a scene"). It can be changed during a take.
- **A doubled guitar cannot be panned** (5e 5.3). Shown in two places, the only places a pan is set:
  - **Mixes tab**, in every mix, that channel's strip: the pan drawn disabled exactly as for one output (`Design/04` 1.4.1: no thumb, no fill, the centre mark kept), and its read-out **doubled** in `text-off` instead of "off". It is said on the strip and not in the header band, because it is one channel, not the whole mix. Its help line: **Pan (doubled).** "Electric is doubled: it plays on both sides, the played take left and the copy right, so it can't be panned. Its pan, L30, is kept. To pan it again, turn off the Doubler on Yash's amp page." Dragging, scrolling and typing do nothing; a click puts that in the help line. If the mix also plays from one output, the mix's "off" wins (it says why once for every strip, and that player hears the plain guitar anyway).
  - **Mixes tab, the header band** (D7): when the mix shown plays from one output and a channel in it is doubled, the band's one-output line names the Doubler, since that listener hears the plain guitar: **One output: pan is off and Yash can't hear the Doubler · choose Outputs 1-2 in Hears through**, naming the first pair of outputs no other mix plays from, or **choose a pair** when none is free (the Main mix: **... and the room can't hear the Doubler · choose Outputs 3-4 in Output**). The help names the same pair. Its help adds: "Yash can't hear the Doubler. Yash's mix plays from one output, so a doubled guitar is heard plain, as with the Doubler off. To hear it, Yash's headphones must be plugged into two outputs, left and right: then choose that pair in Hears through." (the Main mix: the room's speakers, Output). The same fact as the phone's **Not heard in your headphones: one output** under the player's own Doubler row, in the Mac's third person.
  - **Phone**, a channel row's pan in My mix (`sends[].doubled`): the same disabled bar, the read-out **doubled**, and under the bar one line: "Doubled: plays on both sides. Turn off Yash's Doubler to pan it." (where it does not fit: "Doubled: turn off Yash's Doubler to pan."). `mix.mono` wins over it, as on the Mac. (The phone's pan is drawn in stage 5; this is its rule when it is.)
  - **A drag on a doubled pan** (Mac or phone) changes nothing and **flashes the read-out** "doubled" in `text-1` for 0.6 s, then back to `text-off`; the Mac also puts the help line up (advocate S3).
  - **Phone, the player's own Doubler row** (the amp's list): while the Doubler is on and the player's mix plays from one output, a line under the row: **Not heard in your headphones: one output** (advocate S4). It needs a read-only flag the phone does not have: **`hearsTwoSides`** for the player (from `Engine::hearsTwoSides`), beside `sends[].doubled`. Not in `docs/protocol.md` yet: the architect's to add (5e sections 6 and 8), companion-sync's to build at D6.
- **Help lines** (name, then text; "Yash" and "guitar" are the player and instrument, as everywhere on this page):
  - Switch off: **Doubler off** "Makes your guitar sound like two guitarists playing the same part, one on each side, as if you recorded it twice. What you play stays on time on the left; the copy on the right is a moment behind. Click to turn it on. It stays with Yash: presets do not change it." (Advocate S2: "a moment later" alone read as delay.)
  - Switch on: **Doubler on** "What you play is on the left, on time; a copy a moment behind is on the right. Its pan is not used while it is doubled. Click to turn it off. A doubled guitar can seem a little quieter because it is spread out. That is normal." With the Main mix on one output, it adds: "The Main mix plays from one output, so the room hears the plain guitar." (Advocate S1: no "turn up Output level", which would push the mix toward red.)
  - The knob: **Doubler spread 6 ms · tight** (5 to 8 ms "· tight", 9 to 14 "· medium", 15 to 20 "· loose") "How far behind the copy plays: 5 ms is tight, like two players locked together; 20 ms is loose, like two separate takes. Set high, fast playing can sound like each note is played twice: turn it down if it does. The two guitars stay fully apart, one on each side. Double-click: 6 ms. It stays with Yash: presets do not change it." While the Doubler is off it adds first: "The Doubler is off: turn it on with the switch under this knob." (The beginner-advocate's words, 2026-12-12.)
  - The one-output line: **Yash can't hear the Doubler: one output** "Yash can't hear the Doubler. Yash's mix plays from one output, so Yash hears the plain guitar, as with the Doubler off. Bandmates whose mix plays from a pair of outputs (left and right) hear both guitars. To hear it yourself, your headphones must be plugged into two outputs, left and right: then choose that pair in Hears through on the Mixes tab." With no mix of their own: "Yash can't hear the Doubler. The Main mix plays from one output, so it plays the plain guitar, as with the Doubler off. To hear it, the room's speakers must be plugged into two outputs: then choose that pair in Output on the Mixes tab." (Advocate M2: say what must be plugged in before pointing at a menu.)
- **Phones:** the two parameters in the amp's Levels list after Transpose, as the plan says, with display names **Doubler** (the switch) and **Doubler spread** (the knob; plugin-host gives it this name at D3, because "Spread" alone in the list says nothing). No new screen.
- **What it does not show:** that a recorded doubled take is two-sided (5e section 4): the take is a normal stereo take in the Studio, and the dry take is beside it. Nothing to act on, so nothing drawn on this page. **For studio-features** (advocate N4): a doubled wet take's help line in the Studio gains one sentence, shown only when the Studio plays from one output: "Recorded with the Doubler: through one output both guitars play together and sound thicker."

**Settled 2026-12-12 (ux-designer, after the architect's review):** the words are **Input level** and **Output level** everywhere: the strip (as INPUT LEVEL, OUTPUT LEVEL), the help line, and the phones' list of the amp's knobs, which takes the parameters' display names (plugin-host renames "Input" and "Output" to them; the ids `input` and `output` stay). The labels read INPUT LEVEL and OUTPUT LEVEL, not INPUT and OUTPUT, because the sidebar beside the page has a row called Input (the interface's input, "Input 1"): the glossary keeps Input for the sidebar's choice of the interface's input and Output for where a mix plays (A12). The small capitals are the owner's direction for this strip and an exception to 02's sentence case; the amp's knob names on the plate are printed the same way.

**Presets are not in the strip.** The plan puts them there, but the sidebar's Preset row already stands beside this page at every window size (it never folds, A2), and one setting gets one home (02 section 2). So **Save as a new preset...** goes in the sidebar's preset menu (A8), and the sidebar's Preset row gains ‹ › to step through presets (A8). When the amp is in its own window, the Stage behind it still shows the sidebar.

**Three loudness controls, three jobs.** Volume (on the head) is the amp's own loudness as you play it; Output level matches this amp to the player's other sounds; **In the Main mix** (top right, as built) is how loud the player is in the band. Each help line points to the next. A double-click puts each back to a value that sounds the same as before it was turned (engine: A13). If plugin-host cannot keep Volume and Output level both meaning something different, Output level's knob goes and its meter stays.

**The chain** (in the strip since 2026-12-12; it was a 64 pt row): the three pages in signal order, **Pedals, Amp, Cab**, with no arrows, as **line art** (the owner, 2026-12-12: "I preferred the cartoon line work"): our own clean single-weight (1.4 pt) outline drawings of a pedal, a head and a cab (with as many speakers as this cab's look), about 56 x 40, in warm off-white on the surface, in a flat style, with our full words under them. The gear on the plates stays photoreal. The page in view is full strength with a 2 pt line under its word. A tile whose part is off is dimmed and says so: the Pedals tile still reads **Pedals** while no pedal is on (the owner, 2026-12-14), **Cab**, dimmed, while a cab is there and switched off (the owner, 2026-12-14: no "Cab off" on the tile), **No cab** while there is none. Every word and drawing is held to 4.5:1 against the surface behind it, on every plate (the app steps the colour lighter or darker until it is).

**The chooser** (32 pt, in the strip under the three pages) is filled solid dark warm (`#1d1711` at 70 %, 80 % under the pointer), with the name, arrows and caret in full warm off-white, so it reads on the brightest head. A click turns the page; with the page focused, Left and Right turn pages, and so do 1, 2 and 3. Turning a page changes no sound.

## A4. The three pages

Only what the engine backs (plan 3.1). The knobs are drawn by the app on the stage-artist's pictures, at the places given in their table.

### Pedals

- One pedal, seen from above in the middle of a board: the **Boost**.
- **Drive**: "How hard the Boost pushes the amp. More gives the amp more grit."
- **Tight**: "Takes the boom out before the amp, for a tighter sound with lots of gain."
- **The footswitch** turns the Boost on and off. Its light is green when on and fully dark when off. Help: "Boost on" / "Boost off · Click to turn it on". Under the pedal, always: "Boost on", or "Boost off · click the footswitch to turn it on".
- The pedal's name is printed on it in our words, "Boost". No maker.
- Nothing else is on the board. No empty slots and no "coming soon": delay and reverb are a later phase (8a), and nothing is drawn that does not play.
- **Pedals of the band's own (A17, proposed 2026-12-12)** replace this once the engine and the art for them exist: a board of up to four pedals, the Boost one of them, and **Edit pedals**. Until then the page is as above.

### Amp

- At the top: **the chooser:** ‹ **Crunch** ▾ ›. The arrows step through the amp sounds, and a click on the name opens the list (A5).
- Below: the head, front on, large. Under it the top of its cab, cut off by the page's foot, so that it reads as an amp standing on a cab.
- Six knobs on the head's panel, named by the app (not printed in the picture), in this order: **Gain · Bass · Middle · Treble · Presence · Volume**.

| Knob | Help (the second sentence is said in grey) |
|---|---|
| **Gain** | "How hard your guitar hits the amp. Each amp sound has its own amount of grit: for a much cleaner or much dirtier sound, choose another amp sound." |
| **Bass**, **Middle**, **Treble** | "More or less low (middle, high) sound. 5 changes nothing." |
| **Presence** | "The very top of the sound: bite and air. 5 changes nothing." |
| **Volume** | "How loud the amp is. It does not change the grit: for that, use Gain." |

- **The knobs read 0 to 10**, as an amp's do. On Bass, Middle, Treble and Presence, 5 is flat. While a knob is pointed at or turned, the help line gives its value and, for the tone knobs, the change in dB: "Treble 6.5 · +2.4 dB". Gain and Volume show only their number.
- **The head's toggle is the amp's switch** (the owner, 2026-12-17: "I want the amp head in the NAM plugin to be able to be turned on and off with the switch on the head"; before that neither the lamp nor the toggle was a switch). A click on the toggle drawn on the head turns the amp off and on (`ampOn`, on at the start). **Off, the amp is passed by:** Gain, the amp sound, the tone knobs and Volume; the pedals, the Gate, the cab, the Doubler and Output level go on working, so the guitar goes from the pedals straight to the cab. Its help: **Amp on** or **Amp off**, "Amp on/off. Off: the guitar goes straight to the cab." ("bass" for a bass). Off: the lever is drawn down (the plate's own toggle turned over; the art has `toggle(up=False)` for a rendered one when the plates are next made), the lamp is dark, the head alone is drawn a little toward the ground (0.62; the cab under it stays at full, it still plays), its six knobs dim with it and still turn, the chain's **Amp** tile is dimmed like a Cab that is off, and the line under the chooser reads "Amp off: the guitar goes straight to the cab. Click the switch on the amp to turn it on." It is part of the sound: a preset holds it and is "edited" when it is changed. Phones list it as the switch "Amp" in the Amp group.
- The head's lamp is not a switch: it is lit while the amp is switched on and has an amp sound. Help over it: **On** or **Off**, "Lit while the amp is switched on and has an amp sound. The switch beside it turns the amp on and off."
- Under the chooser, in grey, once per player (for their first amp sound, before the cab's reminder): "This amp sound is a recording of one amp at one setting. Gain and the tone knobs work on top of it." It goes as soon as a knob is touched, and does not come back for that player.

### Cab

The page's help, when the pointer is over the cab: "A cab is a recording of a speaker cabinet through a microphone (other apps call these IRs)."

- At the top, the chooser: ‹ **2 x 12** ▾ ›, and at the right of the same row the switch **Cab** (on/off).
- Below, the cab front on, large, with a microphone on a short stand in front of one speaker.
- **Mic position**, under the picture: **Middle · Halfway · Edge**, as many of them as this cab has files for. Click a word, or drag the microphone: it snaps to the nearest one. The dots on the speaker show where each position is.
  - Help: "Where the microphone points at the speaker. Middle: brighter. Edge: warmer."
  - A cab with one file has no positions to choose: the microphone stands in the middle, and the line reads "This cab has one microphone position." The line stands under the chooser, clear of the microphone's stand.
  - **As built (2026-12-12):** every cab is one file (the engine has no positions yet), so the microphone always stands at Middle with that line, and no position words or drag are drawn.
- **Cab off:** the picture fades toward the ground, the positions go grey, and the line reads "Cab off: you hear the amp without its speaker cabinet. Most amp sounds sound thin and fizzy like this." The switch's help: "Click to hear the amp without the cab." (on) / "Click to hear the amp through the cab." (off).
- **No cab:** "No impulse response yet: you hear the amp without a speaker cabinet, so it may sound thin and fizzy. Add one above."
- **An amp sound that includes its speaker** (plan 2.4, `gear_type`): the cab turns off by itself and the line reads "This amp sound already includes its speaker, so the cab is off. Turn it on to add a second one." The switch still works.

### All three pages

**The knobs**

| Action | Result |
|---|---|
| Drag up or down | Turns the knob |
| Shift-drag | Turns it finely |
| Double-click | Back to its starting value: 5 on the tone knobs; Gate -70 dB; Input level 0 dB; Volume and Output level to the value that sounds as loud as before (A3) |
| Scroll | Turns it |
| With the knob focused, Up and Down | Turn it in 0.1 steps (Shift: 1) |
| Tab | Moves to the next knob, page after page |
| VoiceOver | "Gain, 6.5 of 10, Amp page" |

**During a take** every knob, the Boost, the Mic position and the Cab switch work, as do the choosers for amp sound and cab (they are settings changes like an amp preset: plan 2.8). If qa-tester's measurement fails and plugin-host refuses a change of sound during a take, those two choosers go grey with "Not while recording: press Stop first." **Add amp sounds...** is always grey during a take, because checking a file costs processing.

## A5. Choosing an amp sound or a cab

A click on the chooser's name opens **the list**. It is our own popover, drawn under the chooser and 320 wide, not a system menu, so that it can hold pictures and a button:

```
  Amp sounds                         (the band's, on this computer)
  [head] Clean            ✓
  [head] Crunch
  [head] Big high gain
  ------------------------------------------------
  + Add amp sounds...
```

- The rows are the amp sounds the band has added, in the order they were added. Each has its small head picture (the look chosen for it) and its name. The one playing is ticked.
- **One click chooses** and the list stays open, so several can be tried (as in T5's plugin list). Up and Down choose too. Escape, a click outside, or Return closes the list.
- **The sounds are the band's.** A sound one player adds can be chosen by every player, and a phone shows it too. The list's grey caption says so: "Every player can use these."
- **The row under the pointer shows "..."** at its right (as in T5). A click on it, or a right-click on the row, gives **Rename...** and **How it looks...** (the head pictures, A7). The name and the look are the band's for that sound.
- **Remove from the list...** is *not* drawn in the first release. A scene or preset may still name the sound, and the engine has no rule for that yet (A13).
- The cab's list is the same, with cab pictures, headed **Cabs**, ending in **+ Add impulse responses...**.
- **Previous and next** (‹ ›) step through the same list without opening it, and wrap round.

## A6. The empty state: a player with no sounds yet

This is what every player sees first in the first release. Choosing the built-in amp works at once and is never an error. It is a guitar with no amp sound yet, said plainly.

**What plays:** with no amp sound, the amp passes the guitar through its Gate, Boost and tone knobs, and through the cab if one is chosen, at an even level. It is never silent. (Engine requirement: A13. Until plugin-host confirms it, the sentence below says whatever the engine really does.)

**The Amp page, empty:**
- The plain head is drawn at full strength (the owner, 2026-12-14: the card is warning enough), with its knobs working and in view: nothing covers them.
- Between the chooser and the head, a card 560 wide (the head moves down to make room):

> **No amp sound yet**
> An amp sound is a small file (.nam) made by recording a real amp. Add yours here. (If it came as a .zip, open it first.)
> Most amp sounds also need an impulse response (.wav): add one on the Cab page.
> **[Add amp sounds...]**   or drop .nam files on this page
> Until then you hear the guitar as it comes in, through the tone knobs.

- The chooser reads ‹ **No amp sound** ▾ ›, and its list holds only **+ Add amp sounds...**.

**The Cab page, empty:** the same card, headed **No impulse response yet**:

> A cab is a small file (.wav) made by recording a real speaker through a microphone. Most amp sounds need one: without it they sound thin and fizzy.
> **[Add impulse responses...]**   or drop .wav files on this page

**The sidebar's Sound card** says "No amp sound yet" in grey under the name. This is not orange: it plays, and nothing is broken. The live room draws the plain head on its cab.

**Where to find sounds** is not said (the owner, 2026-12-12: "We do not need to tell them where to get them just that they don't have any."). The card names no website and gives no search words.

**After the first amp sound, with no cab yet:** the help line says "Add a cab too: without one most amp sounds sound thin.", and the Cab page shows its empty card.

## A7. Adding amp sounds and cabs

**Ways in:**
- **+ Add amp sounds...** in the list or on the empty card. This opens the system file chooser, filtered to amp sound files (.nam), and several files can be chosen at once.
- **+ Add impulse responses...** does the same for .wav files.
- **Dropping files** anywhere on the page. While the files are dragged over it, the page shows "Drop to add 2 amp sounds", or "... 1 amp sound and 1 cab". A dropped `.nam` is an amp sound and a `.wav` is a cab. A `.zip`: "This is a .zip. Double-click it to open it, then drop the .nam and .wav files from inside." Any other file: "Only .nam and .wav files can be added here."

**The adding panel.** It is shown over the page, 520 wide and centred, with one row per file.

| Part | Holds |
|---|---|
| Title | **Add amp sounds** (or **Add impulse responses**, **Add amp sounds and impulse responses**; the button carries the count) |
| Each row | The name, from the file name and ready to change (a refused file's name is plain text) · its state · for an amp sound, **How it looks (picture only)**: the generic heads, the plain one chosen at first |
| States | "Checking..." (a spinner, at most a few seconds) · "Ready" · or one refusal sentence, in orange: |
| | "This file is not an amp sound Live Room can read: it may be damaged. Get the file again, or choose another." (a cab: "This file is not a cab Live Room can read: ...". A wrong ending is caught before: "Only .nam and .wav files can be added here.") |
| | "This amp sound is stereo. The built-in amp takes sounds made in mono. Look for a mono version of it." |
| | "This amp sound was made for 44.1 kHz. The built-in amp takes sounds made for 48 kHz. Look for a 48 kHz version of it, or choose another." |
| | "This amp sound needs more computer power than can be spared while the whole band plays. Look for a smaller version of it (often called lite, feather or nano), or choose another." (Changed 2026-12-12 with A17, the beginner-advocate's review: **a page change for the build step**, `Source/AmpPage.cpp` still has the old sentence.) |
| | Every refusal says what to do next. "48 kHz" and "44.1 kHz" never break across lines (a no-break space). |
| | "The band has this sound already, as Crunch." (the same contents under another name) |
| Foot | "Live Room keeps its own copy, so the sound stays if you move or delete your file." · **[Cancel]** **[Add 2 sounds]** (counts only the ready ones; grey until one is ready) |

- **After Add,** the first sound added starts playing for this player (they added it from their own page), and the others join the list. Under the chooser, for 4 seconds, the page says "Yash's electric now plays through Crunch." in the lit colour, and the help line says it too, with "1 more sound was added to the list."
- **A refused file** stays in the panel with its sentence, and is left out. It is never added half-way.
- **The same sound twice** is never added twice. If the panel had only that row, Add reads **Choose Crunch** and only chooses it.

## A8. Presets and "Put my edited ... back"

**The sidebar's Preset row** (T5) works as for the Neural DSP plugins: `presets::` gains a branch for this plugin (plan 2.8). For this amp the row gains **‹ ›** at its right to step through the band's presets, and while it reads *edited* a link under it, **Save as a new preset...**. The menu:

```
  Put my edited Crunch rhythm back          (only after a preset replaced an edited one, as today)
  ------------------------------------------------
  Clean bright
  Crunch rhythm   ✓
  ------------------------------------------------
  Save changes to Crunch rhythm             (only when a preset of the band's is edited)
  Save as a new preset...
```

- **A preset holds everything on all three pages except Input level and Output level:** the amp sound, the cab and Mic position, every other knob and switch. **Input level and Output level stay with the player** (the owner, 2026-12-12: "Keep with player"): they are kept in the player's settings and scenes, loading a preset never moves them, and turning them never makes the preset read *edited*. Their help lines say so: "It stays with Yash: presets do not change it."
- **The band's presets:** saved presets belong to the band. Every player with the amp sees them (in `<data folder>/Amp presets/`). Bundled presets, when there are any, are listed first under a grey line, "Built in", and cannot be overwritten.
- **Save as a new preset...** turns the Preset row into a field reading "New preset's name", with **Save** and **Cancel** beside it. Return saves. A name the band has already gets "There is a preset called Crunch rhythm. Replace it?" with **[Replace]** **[Cancel]**.
- **Edited:** the Preset row's grey "edited" after the name, as built.
- **Save changes to Crunch rhythm** when no other player has that preset chosen now: it saves, and the help line says "Saved for every player." When another player has it chosen now, it asks first:
  > Save changes to Crunch rhythm? John uses it too, and John's sound changes as well.
  > **[Save for everyone]** **[Save as a new preset]** **[Cancel]**

  (The owner decided on 2026-12-12 that presets are the band's: A14.5.) The app knows no one's gender, so the sentence repeats the name; for more than one player: "John and Mason use it too, and their sounds change as well."
- **Put my edited ... back:** brings back the edited sound, every knob and switch of it with its amp sound and cab, as for any plugin; **Input level and Output level stay as the player has them now** (plugin-host, 6db8ec9). A scene still puts both back.
- **No presets yet:** the row reads **No preset**, and its menu holds only **Save as a new preset...**.
- **A preset naming a sound the band does not have** (made on another computer): it loads, and the amp is as A9 describes.

## A9. A sound that is missing

A band file can come from another computer without its sounds (plan 2.4). In that case the instrument is silent, as with a missing plugin, and every place says the same thing in S3.1's way:

- **The sidebar's Sound card** is orange: "Yash's electric is silent: the amp sound Crunch is not on this computer." **[Find the file...]**
  - Find the file... opens the file chooser. The right file is recognised by its contents, whatever it is called, and plays at once.
  - Any other file: "That is not Crunch. Choose Crunch's file, or another amp sound."
- **The Amp page:** the head at full strength (2026-12-14), with the same card between the chooser and the head (as in A6, nothing covers the knobs), plus **Choose another sound** (opens the list).
- **The cab** is the same: "the cab 2 x 12 is not on this computer". Here the instrument is not silent: it plays with the cab off, and the line is grey: "Playing without its cab until it is found."
- The help line and **1 to fix** count the missing amp sound as they count a missing plugin. The take still records the player, silent, as for a missing plugin.

## A10. The sidebar and the plugin list

- **The plugin list (T5):** the built-in amp is the first row under "Made for electric" (and bass). Picture: the plain head. The row reads **Neural Amp Modeler**, with the grey maker line "Built in · plays .nam amp sounds", the same pattern as every other row (name, then maker). While the band has no amp sounds yet the grey line reads "Built in · no amp sounds yet". Never "missing on this Mac".
- **Choosing it** works like any plugin: T6's kept settings, **Put ... back**, "The sound changed: Neural Amp Modeler."
- **The instrument's row** in the sidebar shows the plugin's name as for any plugin: "Electric / Neural Amp Modeler".
- **The Sound card:** the rendered head on its cab (A16). The name, **Neural Amp Modeler**, and below it, where other plugins have their maker, what is loaded: "Crunch · 2 x 12" (with no amp sound: "No amp sound yet", in grey). Then **Open Neural Amp Modeler** (**Close Neural Amp Modeler** while it shows), **Change...** and the Preset row.
- **Credits** (03 P10, Live Room > Credits...) gains a section, **The amp**, read from the amps' `credits.json` (plan 4.1), with the licence notices the code's licences require. Each entry: what it is in our words, the author, the licence, and the full licence text behind a disclosure:
  - **NeuralAmpModelerCore**: "Runs the amp sounds." Steven Atkinson and contributors. MIT. The copyright line exactly as in the LICENSE file of the pinned version (v0.6.2).
  - **nlohmann/json**: "Reads the amp sound files." Niels Lohmann. MIT (if it arrives inside Core's tree, plan 1).
  - **Eigen**: "The arithmetic behind the amp." The Eigen authors. MPL-2.0, unmodified, with a link to its source.
  - Each amp sound or cab that comes with Live Room, if any (plan 4.1).
  architect keeps the licence table (plan 1); plugin-host checks the names and copyright lines against the pinned sources.
- **How it looks (picture only)** in the instrument's row is unchanged: it is the guitar's picture. The head's look belongs to the amp sound (A5), and there is no **Amp colour** for this amp (plan 3.2).

## A11. The phone, briefly

**Superseded (2026-12-14) by `Design/08-phone-amp.md`**, the phone's own screen for this amp, which keeps what follows where the engine backs it and says which parts need engine work first. Kept below as it was proposed.

The phone's plugin page (the one reached by **Edit Tone King Imperial MKII X ›** today) becomes **Edit Neural Amp Modeler ›**, and the page's title is **Neural Amp Modeler**, with "Yash · Electric · Crunch" under it. Where a phone row is narrow (the player list's one-line rows) it says **NAM**. Its layout uses the same parts as the current phone pages (`Design/04-mixer-and-phone.md`):

- At the top, the preset with ‹ › and EDITED, as today.
- **Input level** (meter only), then **Gate** (on/off and a slider) and **Output level** (a slider).
- Three tabs: **Pedals · Amp · Cab**.
  - **Pedals:** Boost on/off, Drive, Tight.
  - **Amp:** the amp sound as a list to pick from (names with their small head picture), then the six sliders with **Volume first**, then Gain, Bass, Middle, Treble, Presence.
  - **Cab:** the cab as a list, Cab on/off, and Mic position as a three-way switch.
- **Adding sounds is the computer's.** The phone's empty state reads: "No amp sounds yet. Add them on the computer: Yash's gear, Open Neural Amp Modeler, Add amp sounds..."
- A missing sound is said in the same words as on the desktop.

Protocol: `amps`, `cabs`, `amp`, `cab`, `mic`, `ampSound`, `cabSound` (plan 2.8). mobile-app draws it in phase 6.

## A12. Words

**Proposed additions to `docs/glossary.md`:**

| Use | Means | Do not use |
|---|---|---|
| **Neural Amp Modeler** (**NAM** where space is tight) | The amp built into Live Room, under the name of what it is (the open-source NeuralAmpModelerCore). Offered first to guitars and basses. Plays amp sounds (.nam) and cabs that players add. Its maker line: "Built in · plays .nam amp sounds". **NAM** only where a row is too narrow for the full name, such as the phone's narrow rows | Live Room Amp, "Built-in amp" as a name, "our amp" |
| **Amp sound** | One `.nam` file: a recording of one real amp at one setting. The band's, chosen on the Amp page. "amp sound files (.nam)" where the file type must be named | Model, capture, profile, NAM, tone |
| **Cab** | One `.wav` file: a recording of a speaker cabinet through a microphone. Chosen on the Cab page. **Cab off**: the amp sound plays without one | IR, impulse response, cabinet sim, speaker |
| **Mic position** | Where the cab's microphone points at the speaker: **Middle**, **Halfway**, **Edge**, as many as the cab has files for | Mic placement, cap, cone, distance |
| **Add amp sounds...**, **Add impulse responses...** | Adds files the player has. The one name for these buttons everywhere: the list, the empty cards, the phone. Live Room keeps a copy in the band's folder | Import, load, upload, "Add your own sound" |
| **Pedals**, **Amp**, **Cab** (pages) | The built-in amp's three pages, turned by the row of pictures. Turning a page changes no sound | Tabs, sections, FX, stompbox |
| **Boost** | The pedal on the Pedals page. Its knobs are **Drive** and **Tight**, and it has a footswitch | Overdrive, TS, clean boost |
| **Gain** | On the built-in amp: how hard the guitar hits the amp | Drive (that is the Boost's), input |
| **Volume** | On the built-in amp: how loud it is, with no change to the grit | Master |
| **Presence** | The amp's knob for the very top of the sound | |
| **Gate** | Silences hiss and hum between notes. A knob and a switch, in the strip | Noise gate, expander, threshold |
| **Transpose** | The strip's stepper: the instrument moved by half steps before the amp. Read **as tuned**, **half step down**, **whole step down**, *n* **half steps down**, **octave down** (and up) (A3a) | Pitch shift, semitones, drop tuning, key |
| **Doubler**, **Spread** | The strip's switch and knob after the cab: two guitarists playing the same part, what is played on time on the left and a copy a moment behind on the right; Spread is how far behind the copy plays, 5 to 20 ms, read **6 ms · tight** (tight, medium, loose). **Doubler spread** on phones. A doubled channel's pan reads **doubled** (A3b) | Double tracker, ADT, width, stereo widener, chorus |
| **Input level**, **Output level** | The strip's meter of what arrives, with its good zone, and its last level knob, which matches this amp to the player's other sounds (A3). Not **Input** (the sidebar's choice of the interface's input) and not **Output** (where a mix plays) | In, Out, Calibration, dBu |
| **No amp sound yet**, **No impulse response yet** | The empty states. Never orange: the amp plays | Error, missing (for this case) |
| **Find the file...** | For a sound the band file names but this computer does not have | Relink, locate |

**Words that do not appear:** NAM (except as the short name, above), model, capture, IR, impulse response, A1, A2, Lite, Full, calibration, dBu, threshold, fingerprint and `gear_type`. Credits carries the notices (A10, Credits).

**Changed 2026-12-14 (the owner): the page and tab stay Cab, but the .wav file is an impulse response in every warning, button and message.** **Two exceptions:** the Cab page's help says "(other apps call these IRs)", once; and the too-heavy refusal says "(often called lite or feather)", because that is what the smaller files are called where players get them. Neither is ever used as the app's own word.

## A13. What others must provide

| Who | What | Needed for |
|---|---|---|
| **plugin-host** | With no amp sound, the amp passes the input through Gate, Boost, tone and cab at an even level, never silent. Or say what it does, and A6's last sentence says that | A6 |
| | The Input level good zone (dBFS from and to), and a meter value for it | A3 |
| | Volume and Output level each with a starting value that sounds as loud as before it was turned (loudness matched to the dry input, or to the sound's own loudness). If both cannot mean something different, say so and Output level becomes a meter only | A3 |
| | Which other players have a preset chosen now, for the Save question | A8 |
| | A dropped `.zip` told apart from other files | A7 |
| | Each cab's number of Mic positions, and which is which (Middle, Halfway, Edge) | A4 |
| | Rename and How it looks for a sound, kept for the band (the sound index) | A5 |
| | "Remove from the list": what happens to scenes and presets naming the sound. Until there is a rule, not drawn | A5 |
| | The checks on arrival, each with its reason, so that the panel can give its sentence (A7). A duplicate is told by its fingerprint | A7 |
| | `presets::` for this plugin: list, status, load, save, replace, the band's folder | A8 |
| | Whether choosing another amp sound is allowed during a take (qa-tester's measurement) | A4 |
| | The page in view as the view's own state, with `showPluginPage` setting it | A2 |
| **stage-artist** | Generic heads (how many is the owner's, A14), the cabs, one Boost pedal from above, the page's background and a knob in two sizes. One knob table per head, giving the six knobs' centres; every head has its six knobs in one row on its panel, so the app's words always fit. Small pictures for the list (head, cab) and the page row (pedal, head, cab: 56 x 40). The plain head is the default | A3, A4 |
| **companion-sync, mobile-app** | A11 | Phase 6 |
| **qa-tester** | `Tests/amp_page.py`: every page in every state of A4 to A9 at 1440 x 900 and 1240 x 660; the clicks of A2; a page turned during a take; adding refused files | Phase 5 |

## A14. Open for the owner

1. **The name. Decided by the owner, 2026-12-12:** first no Live Room name ("why are we naming it?"), then: "Shouldn't the plugin list just say NAM or Neural Amp Modeler or something". It is **Neural Amp Modeler**, NAM where space is tight, with the maker line "Built in · plays .nam amp sounds" (A10 to A12).
2. **Heads** (A16 gives the stage-artist's brief for them). One look per amp sound is impossible, because players add the sounds. The proposal is **four heads**: plain, bright (a clean amp's look), dark (a high-gain look) and bass, plus **four cabs**: 1 x 12, 2 x 12, 4 x 12 and bass 4 x 10. A player picks the head for each sound they add. More heads cost more pictures.
3. **The picture budget** (plan 4.2): 25 MB for the rooms and 12 MB for the page. The page needs each head and cab front on, large, once, plus a pedal and a background. With four heads and four cabs that should fit in 12 MB, to be confirmed by the stage-artist.
4. **Where to find sounds. Decided by the owner, 2026-12-12:** "We do not need to tell them where to get them just that they don't have any." No website and no search words: the empty card says only that there are no amp sounds (or cabs) yet, with the Add button (A6).
5. **Presets shared by the band. Decided by the owner, 2026-12-12:** shared by the band. A preset one player saves is every player's, and saving one another player is using now asks first (A8).
6. **"The preset under them" (2026-12-12).** Built as the chooser (amp sound, cab) under Pedals, Amp and Cab in the strip; the band's presets stay in the sidebar's Preset row (one home per setting). Say if the Preset row should move into the strip instead (it would then leave the sidebar).
7. **What gives way at 1240 x 660 for the centred chain. Decided by the owner, 2026-12-12:** first "move it right" (Transpose to the right group), then, the same day: "having transpose on the right is a bit confusing because it happens before everything else. Can we squish it all to the left and add stuff to the right to balance it." Built: the left group closed up in signal order (A3, Fit), centred at every window size. **What goes at the right: decided by the owner, 2026-12-12: "add a doubler"** (A3b; the engine is `docs/nam-plan.md` 5e). Until it is built, the right group is Output level alone. The other candidates stay for later: a tuner (with mute while tuning) and an output limiter, both needing engine work.

## A15. The beginner-advocate's review (2026-12-12), and what changed

All fifteen points were taken, point 1 then undone by the owner's decision on A14.4 (2026-12-12). A14.4 and A14.5 are now decided (A14).

| # | The review said | What changed |
|---|---|---|
| 1 | The empty card gives no idea where to look | Search words were added, then taken out: the owner decided the app says only that there are none yet (A14.4, 2026-12-12). The A12 exception for them went too |
| 2 | Zips | A dropped .zip gets its own sentence; the card says "(If it came as a .zip, open it first.)" (A6, A7) |
| 3 | A cab is needed too | The empty card says so; after the first amp sound with no cab, the help line asks for a cab (A6) |
| 4 | Refusals must say what to do | Every refusal now ends with a next step; "48 kHz" never breaks (A7) |
| 5 | "Yash hears his guitar" | "you hear the guitar"; the Save question is built without a gendered word (A6, A8) |
| 6 | The cards covered the knobs they said still work | The empty and missing cards sit between the chooser and the head; the knobs are in view (A6, A9, mockup) |
| 7 | Saving a preset someone else is using | A question with Save for everyone / Save as a new preset / Cancel; otherwise "Saved for every player." (A8; presets are the band's, the owner's decision on A14.5) |
| 8 | Rename hidden under right-click | A "..." on the row under the pointer (A5, mockup) |
| 9 | Three loudness controls | Each has one job and its help points to the next; Output level matches this amp to the player's other sounds; double-click returns to the same loudness; Output level falls back to a meter if the engine cannot keep both (A3, A4, A13) |
| 10 | Presets in the sidebar | Kept; the Preset row gains ‹ › and a visible Save as a new preset... while edited (A3, A8, mockup) |
| 11 | Words | Gate reads 0 to 10 with dB in its help; the input meter names the input; the Cab help says "(other apps call these IRs)" (A3, A4). **As built:** Gate reads in dB, as the strip's other knobs do, with a plain line at its lowest (A3); waiting on the owner's word on Gate before this row is final |
| 12 | The plugin list with no sounds | Its grey line says there are none yet, and what plays until then (A10; "download" left out after A14.4) |
| 13 | The first sound's confirmation | Said on the page under the chooser for 4 s, as well as in the help line (A7) |
| 14 | Button names | **Add amp sounds...** and **Add impulse responses...** everywhere (A5 to A7, A11, A12) |
| 15 | The phone | Volume first among the sliders (A11, mockup) |
| | **After the owner saw the mockup (2026-12-12)** | No Live Room name: it is listed as **Neural Amp Modeler** (NAM where tight), maker line "Built in · plays .nam amp sounds", with a Credits entry for NeuralAmpModelerCore and its libraries (A10 to A12, A14.1). The flat drawn gear is retired; the page waits for the renders of A16 |

## A16. The page's pictures: the brief for stage-artist

The owner's verdict on the drawn gear (2026-12-12): "that amp looks terrible". The page's amp must look as real as Neural DSP's pages: **rendered, photoreal, generic gear**, front on, in the same light family as the rooms. Nothing in this section is drawn by the app except the knob names, the mic position dots and the page's controls (strip, page row, chooser). Same rules as the rooms: no maker's name, logo, badge, script plate or recognisable trade dress (no maker's panel layout, grille cloth pattern or piping); commercial-safe licences for every texture and model.

**Light.** The rooms' light family: warm key from upper left, soft fill, a dark stage-like floor and back, gentle falloff to the edges. The amp reads as standing in the room, not on white.

**Views (one camera per page, front on, eye level with the panel, a long lens so the front is nearly flat and knobs are not distorted):**

| Page | In view |
|---|---|
| **Amp** | The head, large, front on, its control panel the main subject; under it the top of its cab, cut off by the frame's foot, so it reads as a head on a cab |
| **Cab** | The cab, front on, grille large, with a dynamic microphone on a short stand in front of one speaker. The grille cloth thin enough that the speakers show faintly behind it, so the mic positions make sense |
| **Pedals** | A dark pedalboard seen from above, at a slight angle, with one **Boost** pedal in the middle: two knobs (Drive, Tight), a footswitch, one LED, the word "Boost" printed on it. Nothing else on the board |

**Gear to render (as proposed in A14.2, the owner to confirm the count):**

| Heads | Look |
|---|---|
| **Plain** (the default) | Black tolex, dark grille, brushed metal panel, black knobs |
| **Bright** (a clean amp's look) | Light cream tolex, light wheat grille, bright metal panel, cream or black knobs |
| **Dark** (a high-gain look) | Black textured tolex, black metal mesh front, black panel, black knobs with a light pointer line |
| **Bass** | Dark grey, a deeper head, plain panel |

| Cabs | |
|---|---|
| **1 x 12** | Open back, shown front on |
| **2 x 12** | Closed back |
| **4 x 12** | Closed back, straight front |
| **Bass 4 x 10** | Closed back |

Each cab matches every head in width or sits naturally under it (the Amp page shows the head on the top of the cab chosen on the Cab page). Cabs come in the plain colours, and also in the bright head's colours if the budget allows.

**Every head has the same panel plan:** an input jack at the left, then **six knobs in one row** at even spacing (Gain, Bass, Middle, Treble, Presence, Volume, in that order), then an **ON light**, then the power switch. The knob names are drawn by the app under each knob in the panel's print colour, so the panel carries no words; a 0 to 10 scale printed round each knob is welcome. The app reads the knob centres from a table.

**The knob style:** a real amp knob, about 25 mm across: a skirted black bakelite knob with a knurled side, a flat top with a white pointer line, and a slight sheen from the key light. One style on the plain, dark and bass heads; the bright head may use a lighter cap. The Boost's knobs are smaller (about 18 mm) in the same style.

**Layers (each one a separate image, aligned to the plate):**

| Layer | Why |
|---|---|
| **The plate** for each head on each cab, each cab with its mic, and the board with the pedal: everything that never moves, with the knob skirts' shadows but no knob caps | The page's background |
| **Knob filmstrip**: the knob cap rendered from the page's camera in the page's light, **101 frames** from 0 to 10 (a 300 degree turn, 7 o'clock to 5 o'clock), with its own contact shadow on a transparent ground. One per knob style and size | Knobs that turn, with the light staying put on the cap as it turns, as real |
| **ON light**: off and on (the on frame with its glow, to be added over the plate) | Lit when the amp plays; dark with no sound (A6) |
| **Footswitch**: up and pressed, with its shadow; the Boost's **LED** off and on (with glow) | The Boost on and off |
| **The microphone**: one layer per mic position (Middle, Halfway, Edge) for each cab, the mic and its stand with their shadow on the grille | Mic position, so the shadow falls rightly at each place |
| **Cab off**: none; the app dims the plate | |

**Sizes.** At 1440 x 900 the page's picture area is 1120 x 568 points (below the strip, page row and chooser), so the plates are **2240 x 1136 px** (2x), JPEG, and the app scales them down for smaller windows (920 x 498 at 1240 x 660) and up a little for larger ones. Masters at 4x stay in `art/`. Knob frames: **112 x 112 px** (2x of 56 pt) for the amp knobs and **88 x 88 px** for the Boost's, packed as one strip image per style, PNG with alpha. Lights, footswitch and mic layers at the plate's 2x scale, cropped to their area with their offset in the table.

**Small pictures**, from the same renders: the page row (pedal, head, cab) at **112 x 80 px**; the list's thumbnails (each head, each cab) at **88 x 60 px**; the Sound card's head on cab at **168 x 120 px**. All at 2x.

**The table** (JSON, beside the pictures, as for the rooms): for each plate its file, size and, in plate pixels, the six knob centres and radius, the ON light, the input jack, the footswitch and LED, and each mic position's centre on the speaker (for the dots).

**Budget:** the page's pictures within 12 MB (plan 4.2): about 4 heads x 4 cabs plates if every head is rendered on every cab, so stage-artist may instead render heads and cabs as separate plates that the app stacks (the head plate with its foot, the cab plate's top), which cuts it to 4 + 4. stage-artist to choose and say which.

**Until the renders exist** the page is not shown to the owner. The mockup's flat drawings are only for layout.


## A17. Pedals of the band's own

**Status:** proposed by the ux-designer on 2026-12-12 (step P1 of `docs/nam-plan.md` 5d), and revised the same day after the beginner-advocate's review (A17.13). Nothing built. Mockup: `Design/mockups/pedals.html` (frames listed at its top). Like `amp.html` it shows layout and words only. Its pedals are flat stand-ins and **must not be shown to the owner as pedals**. A pedal is drawn only from the stage-artist's layers (5d section 10, step P2). **No part of this section is drawn in the app before those layers exist.** The Edit button comes with the art, not before (5d section 9, "The page may not").

The owner's request: "let's make it so that there is an edit button on the pedals page. Once there you will see an outline of a pedal with a + in the middle where you can add a pedal (as well as a way to remove pedals). when you click in the outline you will get the ability to either pick from saved pedal or upload a pedal file. Uploading a file will take you though the process of creating a new pedal which will let the user pick the name (defaulted to the NAM name) Choose some knob types, pedal color, etc."

The owner's decisions of 2026-12-12 that bind this section:
- **The Boost is one of the board's pedals.** It can be moved, taken off and put back. A new player starts with the Boost alone, sounding exactly as today.
- **Band presets hold the board:** its pedals, their order, on/off and knobs.
- **Paint comes from a set of 12 tried paints,** not a free colour picker.
- **Deleting a saved pedal is in the first version,** with a warning that names who still uses it. Planned by the architect in 5d 7.5 (`Library::removePedal`, `pedalUsers` with boards, presets and scenes), built in step P3.

What this section is built on, all from 5d: a board of up to four places, the Boost plus three added pedals, in signal order. A pedal file is a `.nam` made from a real pedal. Its knobs are Level (always) plus any of Drive, Tone and Blend, with fixed words and meanings. The band shares one count of what the computer can play. A pedal that is missing is passed by (on screen: **Not playing**). Edit is grey during a take.

### A17.1 Which way the sound goes: left to right

**Decision: the sound goes left to right. The guitar comes in at the left and the amp is at the right.** On a real floor the input is usually at the right, because the guitar cable comes into the board's right-hand end. We do not copy that, for three reasons:
1. The chain just above the board reads **Pedals -> Amp -> Cab**, left to right. A board that ran the other way under it would say the opposite of the row above.
2. A beginner reads left to right and does not know the floor convention. An expert loses nothing: the order is labelled at both ends.
3. The plan (5d 1.1) and the phones' list already have the board in this order.

At each end of the row, in line work level with the pedals' jacks: **"Electric ->"** at the left and **"-> Amp"** at the right. The left word is the instrument's own name ("Bass ->", "Acoustic ->"). Between two pedals there is a small line-work chevron on the floor (`>`). These marks are drawn only when there are two or more pedals, or in edit mode. One pedal needs no order. All of them are line work over the floor, in the strip's warm off-white at 70 %, held to 4.5:1 as the chain is (A3).

### A17.2 The Pedals page in play mode (one to four pedals)

```
+------------------------------------------------------------------------------+
|| INPUT LEVEL |  GATE  |                                  | OUTPUT LEVEL  ||   |  the strip, unchanged
+------------------------------------------------------------------------------+
| Play something...     [pedal] -> [head] -> [cab]                [Edit pedals]|  the chain row (64 pt)
|                        Pedals     Amp       Cab                              |
|                                                                              |
|  Electric ->  [ Green  ]  >  [ Boost ]  >  [ Fuzz   ]  > [ Comp  ]  -> Amp   |  the board, on the floor
|               [ Drive  ]     [       ]     [        ]    [       ]           |
|               [  (o)   ]     [  (o)  ]     [  (o)   ]    [  (o)  ]           |
|              Green Drive on  Boost off     Fuzz on      Comp on              |  one line under each pedal
+------------------------------------------------------------------------------+
```

- **The floor is unchanged:** the oak floor fills the page, and the strip and chain are line work over it (A3). Every pedal lies on the floor seen from straight above, built from the stage-artist's layers (5d section 10). Its paint, its name and its knob words are printed in by the page.
- **The pedals' size and places** come from the art's table (5d section 10, "For the row"). The Boost's size today is kept: 172 x 310 pt at 1440 x 900, and 141 x 255 pt at 1240 x 660. Four pedals at that size and a gap of 48 pt (30 pt at 1240) take 832 pt of 1120 (654 of 920), so **four always fit in one row at the Boost's size**. One pedal stands in the middle, as the Boost does now. Two, three and four are centred as a group with the table's gaps. The row never scrolls and never shrinks below the 1240 size.
- **Each pedal has its own knobs, its own footswitch and its own light.** It has 1 to 4 knobs, always in the order **Drive, Tone, Blend, Level** (5d 5.1), in the layout for that count: one knob in the middle; two side by side (as the Boost); three in a row; four as two rows of two. The knob words are printed on the paint in small capitals, as **DRIVE** and **TIGHT** are on the Boost. The knobs behave as every knob of the amp does (A4, "All three pages"). The help line gives `amp::pedalKnobWords`: "Level 6.5 · +3.6 dB", "Tone 3.0 · -4.0 dB", "Blend 7.0 · 70 % pedal".
- **The knobs' help lines** (fixed, because the words are fixed):

| Knob | Help |
|---|---|
| **Drive** | "How hard your guitar hits the pedal. At 5 it sounds as recorded." |
| **Tone** | "Brighter or darker. At 5 it sounds as recorded." |
| **Blend** | "Mixes the pedal with your clean guitar. 0 is clean only, 10 is the pedal only." |
| **Level** | "How loud the pedal is when it is on. At 5 it is as loud as recorded." |

  The Boost keeps its own Drive and Tight and their help lines (A4). A Boost's "Drive" and an added pedal's "Drive" are both "how hard it is pushed", so the word holds.
- **The footswitch** works as the Boost's does today: click it to switch the pedal on or off. While it is held, the pressed layer shows. The light shows the switch's position in the maker's light colour, and is dark when the pedal is off (5d section 6). Help: "Green Drive on · Click to turn it off." / "Green Drive off · Click to turn it on."
- **One line under each pedal**, centred under it, in the place where "Boost on" is today: "*Name* on", or "*Name* off · click the footswitch". With four pedals there is about 200 pt per line, so the long form "click the footswitch to turn it on" appears only when there is one pedal, as today. A pedal that is not playing has its reason here instead (A17.8, A17.9). **"Passed by" is the engine's word and never appears on screen:** the screen says **Not playing**.
- **The chain's Pedals tile:** the line-art drawing is **one pedal**, however many the board has (the owner, 2026-12-14; it showed one outline per pedal before). The word is always **Pedals**, dimmed when none is on (the owner, 2026-12-14: no "Pedals off"), and **No pedals** when the board is empty (dimmed, like **No cab**). Hover help names them in order: "Pedals: Green Drive on, Boost off, Fuzz on." A missing pedal or one with no room does not turn the tile orange. The amp still plays, as with a missing cab.
- **An empty board** (the Boost taken off and nothing else on it) shows the floor, and in the middle a grey line: "No pedals on the board. Press Edit pedals, above, to add one." The guitar goes straight to the amp.
- **The rooms' pictures do not change.** The live room and the equipment room go on drawing one generic pedalboard (5d 13). Their hover line "Yash's pedals." gains the count when there is more than one pedal: "Yash's pedals: 3."

### A17.3 The Edit button and edit mode

**Where (moved 2026-12-12, when the chain and the chooser went up into the strip, A3):** in the strip, **in the chooser's place, directly under Pedals, Amp and Cab**, on the Pedals page only (the Pedals page has no chooser). It was first proposed at the right end of the old chain row, for the reasons below; they hold for this place too, and it is now exactly where the Amp and Cab pages have their chooser:
- It costs no height. At 1240 x 660 the board already fills the space under the chain, so a row of its own would shrink every pedal.
- It sits where the Cab page has its Cab switch, at the right of its row (A4): page-level controls live at the right.
- It stays clear of the coaching line at the left and of the chain in the middle.

**How it looks:** like the chooser (A3): solid dark warm fill (`#1d1711` at 70 %, 80 % under the pointer), 30 pt high, full warm off-white words, a small line-work pencil before them: **Edit pedals**. (The owner asked for "an edit button". **Edit pedals** is that button, with its object named, since the page also has knobs to edit.) Key: **E** while the page has focus. Help: "Edit pedals: add, take off and move the pedals on Yash's board."

**In edit mode:**
- The button becomes **Done**, filled in the lit colour (`--lr-lit`, words `--lr-text-on-lit`), the one lit button on the page. Escape, Return, E and turning the page also end edit mode. **Nothing has to be saved or cancelled:** each change is made when it is done (one `setBoard`, one 20 ms dip for that player, 5d 4.2), as a footswitch is.
- Under the strip, centred under Done, in the line the Amp and Cab pages use for their sentences (A3), grey: "Up to 4 pedals. Drag one to move it. The sound goes left to right." When the board is full: "The board is full: take a pedal off to add another. **Saved pedals...**", the last two words a link that opens the list of saved pedals (A17.4) without an outline, so a full board can still reach Rename, Change how it looks and Delete
- **The order marks** (A17.1) show even with one pedal.
- **The next place** shows an **outline of a pedal with a + in the middle**. It is our line work (5d section 10), not gear: a single-weight 1.4 pt warm off-white outline with the body's corner radius and footprint, a 40 pt circle with a + in it, and "Add a pedal" under the circle, inside the outline. It stands **after the last pedal**, in the next place along the row, so a new pedal goes in last, just before the amp. **One outline, not three.** Three empty outlines beside one Boost would read as three slots the player is expected to fill. One reads as "you can add another". A full board (four pedals) shows no outline (5d 11, amp_page). Hover: the outline brightens to full strength. Help: "Add a pedal to Yash's board, before the amp."
- **On each pedal:**
  - **Take off** is a 24 pt round button at the pedal's top-right corner: a dark disc (`#1d1711` at 80 %) with a 1.25 pt off-white ring and a ×. Help: "Take Green Drive off the board. It stays in the saved pedals." There is no question, because it is quick to undo (below).
  - **Move:** small line-work arrows **‹** and **›** stand either side of the line under the pedal. They are missing at the row's ends. Help: "Move Green Drive one place left, nearer your guitar." / "Move Green Drive one place right, nearer the amp."
  - **Drag** a pedal by its body (not by a knob or its footswitch). It lifts a little, its shadow grows, and the others slide aside to show where it will land. On release the board changes once. During the drag nothing is heard to change. The pointer is an open hand over a body in edit mode.
  - Its knobs and footswitch still work, so a player can listen while arranging.
- **The keyboard:** with a pedal focused (Tab moves between pedals, then their knobs), **Option-Left / Option-Right** moves it, and **Delete** takes it off. VoiceOver: "Green Drive, pedal 1 of 3, on. Option-arrows move it, Delete takes it off."
- **Right-click on a pedal**, in either mode, repeats the commands (02 section 2: never only on right-click): **Move left**, **Move right**, **Take off the board**, **Change how it looks...** (not on the Boost), **Saved pedals...** (opens the list, A17.4; on a full board this is the way to it), **Edit pedals**.
- **Undo:** after a take off or a move, the line under the board, centred, says for 6 s: "Green Drive was taken off. **Undo**" (or "Green Drive moved. **Undo**"). Cmd Z does the same while the page has focus. Undo puts back the board as it was, **with the pedal's knobs and switch as they were**. The page keeps those values and sets them through the parameters after `setBoard`. These are existing calls, so nothing new is asked of the engine. This is one more dip.
- **The Boost is a pedal like the others:** it can be moved and taken off. Put back, it comes back **on**, as every pedal a person puts on the board does (5d 6), with its Drive and Tight as they were. (The beginner-advocate's review, 2026-12-12. 5d 2 says it comes back off: the page sets `boostOn` after `setBoard`, which the plan already backs; the architect to bring 5d 2 into line.)

**During a take:** **Edit pedals** is grey, with the help "Not while recording: press Stop first." (5d 4.13). The footswitches and knobs still work. If a take starts while edit mode is open:
- Edit mode ends at once, and a drag in progress goes back to where it was.
- An open list of saved pedals closes.
- The maker (A17.5) stays open with what was typed in it. Its Save button goes grey, with "Not while recording: press Stop first." under it, until Stop.
- **Find the file...** and **Try again** (A17.8, A17.9) are grey too, because both rebuild the board.

### A17.4 Clicking the outline: saved pedals, or a pedal file

A click on the outline opens **the list of saved pedals**, our own popover like the amp sounds' list (A5). It is 340 wide, hangs from the outline and opens toward the middle of the page:

```
  Saved pedals                     Every player can use these.
  [pic] Boost              Built in · on the board
  [pic] Green Drive
  [pic] Big Fuzz           Computer at its limit
  [pic] Comp
  ------------------------------------------------
  + Add a pedal file...           (.nam, a recording of a real pedal)
```

- **The rows** are the band's saved pedals, in the order they were made, the Boost first (5d 7.1). Each row has its small picture (44 x 30: the same layers drawn small in its paint, 5d 10) and its name.
- **One click puts the pedal on the board**, in the outline's place, switched on (5d section 6). The list then closes, because the place is filled. Up/Down and Return do the same. After it is added, the line under the new pedal says "Green Drive is on the board and on." for 4 s.
- **Rows that cannot be chosen** are shown at 45 %, with the reason in grey at the right. A click shows the full sentence in the help line and changes nothing:
  - **On the board** (5d 2: a pedal may be on a board once). The Boost row reads "Built in · on the board".
  - **Computer at its limit** (`Processor::canAdd`). Help line: "Big Fuzz is not playing: this computer is at its limit for the whole band's amp sounds and pedals. Take a pedal off any player's board, then press Try again. Or use a smaller version of this pedal (often called lite, feather or nano)." (Here, in the list, the first clause reads "Big Fuzz cannot go on the board:", since it is not on a board yet; the rest is the same.)
  - **Not on this computer** (a saved pedal whose file has gone): "Find the file..." from the row's "...".
- **"..." on the row under the pointer** (as A5) gives **Rename...**, **Change how it looks...**, **Delete from saved pedals...** (A17.7). The Boost row has no "...": it is built in.
- **+ Add a pedal file...** opens the system file chooser for **one** `.nam` file, then the maker (A17.5). Its grey note says what kind of file: "(.nam, a recording of a real pedal)". A pedal file is made one at a time, because each one is named and given a look. (The owner said "upload". On the computer nothing is uploaded: a file is added, as with **Add amp sounds...**.)
- **When the band has no pedals of its own yet**, the list holds the Boost row (or nothing, if the Boost is on the board and the board is full) and, above the button, in grey: "The band has no pedals of its own yet. A pedal file (.nam) is a recording of a real pedal, made the same way as an amp sound." No website is named (A14.4).
- **Dropping a .nam on the Pedals page** adds it as a pedal: the page opens edit mode and the maker. On this page only, a `.nam` is a pedal. On the Amp and Cab pages it stays an amp sound (A7). The words while dragging: "Drop to add Green Drive as a pedal". Several files: "One pedal at a time: drop one .nam file." Over a full board: "The board is full: take a pedal off first." During a take: "Not while recording: press Stop first."

### A17.5 Adding a pedal file: the checks, then the maker

**First the checks** (`Library::checkPedal`: on the loader thread, nothing copied). The maker panel opens at once, centred over the page (like A7's adding panel, 680 wide), titled **New pedal**. It shows "Checking Green Drive.nam..." with a spinner, which takes at most a few seconds. A file that fails gets **one sentence in orange**, which says what to do next, and two buttons, **[Choose another file...]** and **[Cancel]**. The words follow A7, with "pedal" for "amp sound":

| Why | Sentence |
|---|---|
| Cannot be read | "This file is not a pedal Live Room can read: it may be damaged. Get the file again, or choose another." |
| Stereo | "This pedal is stereo. The built-in amp takes pedals made in mono. Look for a mono version of it." |
| 44.1 kHz | "This pedal was made for 44.1 kHz. The built-in amp takes pedals made for 48 kHz. Look for a 48 kHz version of it, or choose another." (no-break spaces, as A7) |
| Too heavy alone, or a kind that does not play live | "This pedal needs more computer power than can be spared while the whole band plays. Look for a smaller version of it (often called lite, feather or nano), or choose another." (5d 3.4's sentence, reworded by the beginner-advocate's review; A7's amp-sound sentence now matches. The kind that is refused, "ConvNet", is too heavy in practice, so one sentence serves both, as for amp sounds.) |
| Already saved | Not orange: "The band has this pedal already, as Green Drive." **[Put Green Drive on the board]** **[Cancel]** |
| It looks like an amp sound | Not a refusal (5d 3.4): "This file looks like an amp sound, not a pedal. Amp sounds go on the Amp page." **[Add it as an amp sound]** (main; hands the file to A7's panel on the Amp page) **[Use it as a pedal anyway]** **[Cancel]** |

**The computer at its limit** is not a refusal of the file. The pedal can be saved and put on a board later. The maker opens as usual with a grey line above its buttons: "This computer is playing as many amp sounds and pedals as it safely can, for the whole band. Save the pedal now and put it on a board later, or look for a smaller version of it (often called lite, feather or nano)." The main button then reads **Save to saved pedals**. (Backed: `checkPedal` gives the cost and `Library::room()` gives used and limit, before anything is added.)

**Then the maker.** One panel, the preview on the left and the choices on the right:

```
+------------------------------------------------------------------------------+
| New pedal                                                                    |
|                         Name     [ Green Drive                        ]      |
|   +-------------+                                                            |
|   |  (o)   (o)  |       Knobs    A pedal file is a recording of the real     |
|   | DRIVE  TONE |                pedal with its knobs set one way. Those     |
|   |     *       |                knobs cannot be turned here. Live Room adds |
|   |             |                its own knobs on top: tick the ones you     |
|   | Green Drive |                want on this pedal. You can change this later.|
|   |             |                [x] Drive  How hard your guitar hits ...    |
|   |    (O)      |                [x] Tone   Brighter or darker, after ...    |
|   +-------------+                [ ] Blend  Mixes the pedal with your ...    |
|    on the floor,                 [x] Level  Always there. How loud ...       |
|    as it will look                                                           |
|                         Paint    (o)(o)(o)(o)(o)(o)                          |
|                                  (o)(o)(o)(o)(o)(o)   Racing green           |
|                         Knob     [Black] [Cream] [Metal]                     |
|                         colour                                               |
|                         Light    [Green] [Blue] [White]                      |
|------------------------------------------------------------------------------|
| Live Room keeps its own copy, so the pedal stays if you move or delete your  |
| file. Every player can use it.       [Cancel]  [Save and put on the board]  |
+------------------------------------------------------------------------------+
```

- **Once per computer**, the first time the maker opens, a grey tip under its title: "A pedal file (.nam) is a recording of a real pedal, made the same way as an amp sound." It does not come back.
- **The preview** is the pedal at the page's real size (172 x 310 pt), on a patch of the same floor, built from the same layers as the page (5d 10), so it **is** how the pedal will look. Its footswitch can be clicked to see the light. Its knobs turn, but only for the look (nothing is playing yet). Every choice changes it at once. Grey caption under it: "As it will look on the board."
- **Name.** It starts as the file's own name (the `name` in its metadata), else the file's name without ".nam" (5d 7.1). It is printed on the pedal in the preview as it is typed, sized to the art's name box. A name too long to print even at 70 % of the size gets, under the field: "Too long to print on the pedal: shorten it." Save stays grey until then. A name the band already uses for a pedal gets "The band has a pedal called Green Drive. Choose another name." This is checked by the page against `Library::pedals()`, because two cards called the same on a phone could not be told apart. "Boost" is taken, by the built-in one.
- **Knobs.** The honest sentence comes first: "A pedal file is a recording of the real pedal with its knobs set one way. Those knobs cannot be turned here. Live Room adds its own knobs on top: tick the ones you want on this pedal. You can change this later." (the plan's "Honesty over likeness", 5d section 1). Then four rows: a tick box, the word, and its help line from A17.2. **Level is ticked and cannot be unticked**, and its line starts "Always there." **Drive** and **Tone** start ticked and **Blend** unticked: most pedal files are drives, and three knobs is what a drive has. The preview's layout follows the count. The words cannot be changed. There is no field for them, and no fifth knob (5d 5.1).
- **Paint:** the 12 paints of A17.6, as 28 pt swatches in two rows of six, each showing the paint as it will look (a small crop of the paint's light layer in that colour, not a flat dot). The chosen one has a 2 pt ring in the lit colour, and its name shows beside the rows. A paint is picked for the file at random, never the paint of the last pedal made, so two new pedals do not look alike by default. The name and knob words are printed in the ink that suits the paint, chosen by the page (5d 10). The player does not choose the ink.
- **Knob colour:** **Black**, **Cream**, **Metal**: the cap styles the art has (5d 10, "two or three cap styles"). It starts at Black. If the stage-artist renders two, there are two.
- **Light:** **Green**, **Blue**, **White**. It starts at Green (the Boost's). **Red and orange are left out on purpose:** in Live Room red means recording or overload and orange means a warning (glossary, "Fixed colour meanings"). A lit red light on the page would look like recording. To be confirmed by the owner and the beginner-advocate (A17.12).
- **The buttons:** **[Cancel]** and **[Save and put on the board]** (or **Save to saved pedals** when the computer is at its limit, or when the maker was opened from a saved pedal's "..."). Return saves, Escape cancels. The foot says "Live Room keeps its own copy, so the pedal stays if you move or delete your file. Every player can use it."
- **After Save** (`Library::addPedal`, then `setBoard`): the panel closes, edit mode stays open, the pedal stands in the place the outline was, switched on, with its knobs at their start (Drive 5, Tone 5, Blend 10, Level 5). Under it for 4 s: "Green Drive is on the board and on." The outline moves to the next place, if there is one.
- **During a take** the maker cannot be opened (Edit is grey). See A17.3 for a take that starts while it is open.

### A17.6 The 12 paints

The page computes paint as colour x the paint's light + its sheen (5d 10), so any colour renders correctly. The set exists so that every pedal looks like a pedal and every printed name can be read. **These are starting values for the stage-artist to try in P2's light.** Each one is to be kept only if it looks like real paint under that light and its printed name reaches 4.5:1 in the ink the page chooses for it. Any that fail are replaced, and the owner sees all 12 before the build.

| Paint | Id (stored) | Colour (sRGB, to try) | Ink |
|---|---|---|---|
| Red | `red` | `#B3261E` | light |
| Orange | `orange` | `#D9661F` | dark |
| Mustard | `mustard` | `#D6A72B` | dark |
| Cream | `cream` | `#E8DFC8` | dark |
| Mint | `mint` | `#8FD1B5` | dark |
| Racing green | `racing-green` | `#2F5D3A` | light |
| Teal | `teal` | `#1F7A80` | light |
| Sky blue | `sky-blue` | `#6FA8DC` | dark |
| Navy | `navy` | `#1F2F5C` | light |
| Purple | `purple` | `#5B3A86` | light |
| Pink | `pink` | `#D9799A` | dark |
| Black | `black` | `#1E1E1E` | light |

- **A pedal stores its paint by id** (`paint="racing-green"` in `Pedals/index.xml`, 5d 7.1), never as a colour. The colours and inks live in a table in the art's `page.json`, so a paint tuned after P2 changes every pedal that has it, and the ink comes with it. An id is never taken out of the table once pedals may have it.
- **The Boost keeps its own slate paint**, which is not one of the 12, so the built-in pedal stays recognisable.
- The paints' names appear only in the maker, beside the swatches. They are not glossary words.
- A red or orange **paint** is fine: it is the colour of a box, not a light (A17.5, Light).

### A17.7 The saved pedals: rename, change how it looks, delete

**The list of saved pedals (A17.4) is their one home** (02 section 2). There is no separate manager window. Its row's "..." gives:

- **Rename...** turns the row's name into a field. Return keeps it, Escape leaves it. The same two checks apply as in the maker (too long to print, a name already used). It changes the name on every board and phone card at once (`Library::updatePedal`; boards and phones follow `version()` and `shape()`).
- **Change how it looks...** opens the maker titled **Change Green Drive**, without the file part, and with **[Cancel] [Save]**. It changes the name, knobs, paint, knob colour and light for the whole band. **Taking a knob away from a pedal that is in use** (`Library::pedalUsers`) shows an orange line above Save before saving: "Yash's board and the preset Crunch rhythm use Green Drive. Their Blend goes back to 10 (the pedal alone), and the preset will read edited." The knob's place of no effect comes from 5d 5.1. Save then reads **Save for everyone**. Adding a knob needs no warning: it starts where it does nothing.
- **Delete from saved pedals...** (the owner's decision: in the first version) asks first, in a small sheet:
  > **Delete Green Drive from the saved pedals?**
  > It is on Yash's board and Mason's board, and in the presets Crunch rhythm and Lead, and the scene Verse.
  > It will be taken off those boards now. The presets and the scene are not changed: they will play without it and show it as missing.
  > To take it off only your board, use × on the board instead.
  > This cannot be undone: Live Room's copy of the file is deleted. Your own file is not touched. To use it again, add the pedal file again: the presets and scenes that name it will then play with it again.
  > **[Cancel]** **[Delete Green Drive]**

  When nothing uses it, the second and third lines become "No board, preset or scene uses it." The players on whose boards it was and who are on a preset then see that preset read edited (5d 7.5). Drawn once `removePedal` is built (P3). **Delete Green Drive** is a plain button with the red-text style used by **Remove Guitarist...** (it is not the lit colour), and Cancel is the default. A long list of users is cut after six names with "and 4 more". After deleting, the help line says "Green Drive was deleted from the saved pedals." It is grey during a take, like everything in edit mode.
- **Find the file...** (only on a row whose file is not on this computer): as A17.8.

### A17.8 A pedal that is missing

A board, preset or scene can name a pedal that is not on this computer (5d 7.4: a band's file brought without its Pedals folder, or a pedal deleted since). **It is not playing (the engine "passes it by"). The player is heard without it.** So it is shown in grey, never orange, like a missing cab (A9):

- **On the board:** in its place, the **outline** of a pedal (the same line work as the edit outline, at 60 %, with no +), with **its name inside it**, and under the name, in grey, "Not on this computer". Under the outline, where the "on/off" line goes: **[Find the file...]**, and under it a **Take it off** link (two lines, so that neighbouring pedals' lines never meet with four on the board). Both work in play mode as well as in edit mode (Take it off is a `setBoard`, so it is grey during a take, as Edit is). Its light, knobs and footswitch are not drawn (5d 9: no light on a pedal passed by, no knob it may not have). Its settings are kept untouched, and the order marks still count it.
- **The help line and the sidebar's Sound card**, in grey: "The pedal Green Drive is not on this computer. Playing without it. Find the file, or take it off the board." (The help line's words; `status()`, 5d 7.4, carries the facts.) It does not join the "to fix" count (5d 7.4).
- **Find the file...** opens the file chooser for one `.nam`. The right file is known by its contents. Any other: "That is not Green Drive. Choose Green Drive's file." When found, the look has gone with the index, so the **maker opens on it**, titled **Green Drive is back**. Its name is filled in, its knobs are ticked as its settings have them, the paint is Cream (`cream`), Black knobs, a Green light. The only button is **[Save]**: a missing pedal comes back on the board where it was, as its settings say (5d 7.4).
- **A file that is there but cannot be read** is drawn the same way with "Could not be read" and the help "Green Drive's file could not be read. Playing without it. Find the file, or take it off the board." with **[Find the file...]** and **Take it off** (a good copy has the same contents).
- **In edit mode** a missing pedal can be moved and taken off like any other.

### A17.9 A pedal not playing because the computer is at its limit

Settings can bring a pedal for which the band has no room (5d 3.3: a scene, a preset, the band's file). It stays on the board and is not playing:
- **It is drawn** (its art exists), but at 40 % toward the floor, as an off amp is (A3, dimmed). Its light is dark. Its footswitch and knobs still work and are kept (they are only parameters).
- **Under it,** in grey: "Not playing: computer at its limit", and under that **[Try again]** (`Processor::tryBoardAgain`). The help line: "Big Fuzz is not playing: this computer is at its limit for the whole band's amp sounds and pedals. Take a pedal off any player's board, then press Try again. Or use a smaller version of this pedal (often called lite, feather or nano)." A press on **Try again** that still finds no room repeats the sentence in the help line and changes nothing.
- **Never orange**, and never retried by itself in the middle of a song (5d 3.3).
- **The band over its limit** (`Library::overFull()`, 5d 3.3: an amp sound chosen that takes the band past the count). On the Pedals and Amp pages of every player using the amp, a grey line under the chain: "The band's amp sounds and pedals are more than this computer is sure to play safely. If you hear clicks, take a pedal off or choose a smaller amp sound." The engine's own health line (the shell) is the audio-engine's. If it gains a place for this, the page's line goes.

### A17.10 Phones

The phone screens are mobile-app's (phase 6). What they show, from 5d section 8:
- **Pedals** shows **one card per pedal**, headed with its name: **On** and its knobs, with the same words and help lines as the desktop. The Boost's card stays "Boost" with Drive and Tight.
- **Until `board` is in `/params`** (step P5), the cards come in the order of the places, the Boost first, not in the board's order. Accepted by the plan. Once `board` is there, the cards follow the board, and a missing pedal or one not playing is a card with only its name and the same grey sentence.
- **A phone does not add, take off, move or make pedals.** Under the last card, in grey: "Adding and moving pedals is on the computer: Yash's gear, Neural Amp Modeler, Pedals, Edit pedals."

### A17.11 What others must provide

| Who | What | For |
|---|---|---|
| **stage-artist** (P2, then P6) | The layers of 5d 10, with: the four body layouts' name box, knob word boxes and the jack height (for the order marks, A17.1); a small-picture size of 44 x 30 pt for the list and of the preview at 172 x 310 pt; the 12 paints tried and their inks (A17.6); knob caps Black, Cream, Metal; the light's glow in white for Green, Blue, White. The Boost through the same pipeline, beside the present one | A17.2, A17.5, A17.6 |
| **plugin-host** (P3) | Everything in 5d 9's table. In particular: `checkPedal` returning the cost before adding (for the no-room line), the name the file gives itself, and what it says it is | A17.4, A17.5 |
| **plugin-host** (P3), as planned in 5d 7.5 | **Deleting a saved pedal:** `Library::removePedal (id)` (takes it off every board at once, one dip each; refused for the Boost and during a take; the index entry goes, then Live Room's copy of the file; presets, scenes, kept settings and saved players are left as they are and show it as missing; adding the same file again mends them all); `Library::pedalUsers (id)` with boards, presets and scenes. Kept settings and saved players are not named in the sheet | A17.7 |
| | `Library::updatePedal` for a rename alone, without the maker | A17.7 |
| **page (ux-designer, with plugin-host wiring)** | Undo of a board change: the board and the moved or removed pedal's parameter values before the change, restored through `setBoard` and the parameters | A17.3 |
| **companion-sync, mobile-app** (P5, phase 6) | `shape` and `board`; the cards of A17.10 | A17.10 |
| **qa-tester** | `Tests/amp_page.py` as 5d 11 lists, plus: the order marks only with 2+ pedals or in edit; one outline, after the last pedal; Saved pedals... reachable on a full board; Take it off on a missing pedal outside edit mode; the Boost put back comes back on; "passed by" nowhere on screen; Undo brings back the knobs; the maker's name checks; the maker at the computer's limit saves without placing; Delete's sentence with users, and the boards losing the pedal; red and orange not offered as lights | A17 |

### A17.12 For the owner

**Decided by the owner (2026-12-12):** points 1 to 5, 7 and 8 stand as proposed. The 12 paints (6) are judged at the art proof (P2). The architect is adding deletion to 5d; **Delete from saved pedals...** is drawn once that lands.


1. **Left to right, guitar in at the left** (A17.1), against the real-floor habit of input on the right, so that the board agrees with the Pedals -> Amp -> Cab row above it.
2. **One outline at the end, not one in every empty place** (A17.3). A new pedal goes in last, nearest the amp, and is then dragged where it is wanted.
3. **The button reads "Edit pedals"** and sits at the right of the chain row (A17.3).
4. **Deleting a saved pedal takes it off every board that has it now**, and presets and scenes that hold it then show it as missing (A17.7, A17.11). The alternative is to leave it on those boards as missing. That keeps each board's place, but leaves a grey outline on other players' boards that they did not cause.
5. **No red or orange light on added pedals** (A17.5), because those colours mean recording and warnings in Live Room. Red and orange paint are offered.
6. **The 12 paints** (A17.6), to be seen rendered at P2 before the list is final.
7. **Drive and Tone ticked by default** for a new pedal, Blend not (A17.5).
8. **On the Pedals page a dropped .nam is a pedal**, on the Amp page an amp sound (A17.4).

### A17.13 The beginner-advocate's review (2026-12-12), and what changed

| # | The review said | What changed |
|---|---|---|
| 1 | "No room" read as the board being full | Everywhere it now names the computer: "Computer at its limit" (list), "Not playing: computer at its limit" (under a pedal), the maker's and the help line's sentences (A17.4, A17.5, A17.9); glossary term renamed |
| 2 | "passed by" is engine talk | Never on screen: **Not playing** (A17.2, A17.8, A17.9) |
| 3 | "5 changes nothing" said nothing a player could hear | The four knobs' help lines say what 5 sounds like, and Blend's ends (A17.2) |
| 4 | The maker's knob sentence | Reworded to say the real knobs cannot be turned, that Live Room adds its own, and that it can be changed later (A17.5) |
| 5 | Saved pedals unreachable from a full board | **Saved pedals...** in the right-click menu and as a link in the full-board line (A17.3) |
| 6 | A missing pedal could only be fixed by finding the file | **Take it off** beside Find the file..., outside edit mode too; help line says both (A17.8) |
| 7 | "says it is an amp" | "This file looks like an amp sound, not a pedal. Amp sounds go on the Amp page." with Add it as an amp sound (main), Use it as a pedal anyway, Cancel (A17.5) |
| 8 | The line under Done | "Up to 4 pedals. Drag one to move it. The sound goes left to right." (A17.3) |
| 9 | The Boost coming back off | It comes back on, like every pedal put on by a person (A17.3); 5d 2 to be brought into line |
| 10 | Move help | "nearer your guitar" / "nearer the amp" (A17.3) |
| 11 | "Too heavy" | "needs more computer power than can be spared while the whole band plays", for pedals and in A7 for amp sounds (a page change in `Source/AmpPage.cpp` for the build step) |
| 12 to 15 | Nice to have | "Knob colour"; the delete sheet's two extra lines; the empty-board line; the pedal-file tip once in the maker. All taken |

### A17.14 As built (step P6, 2026-12-12)

Built in `Source/AmpPage.cpp` on the engine of P3 (`Amp.h`: `Library::pedals`, `addPedal`, `checkPedal`, `updatePedal`, `pedalUsers`, `removePedal`, `room`; `Processor::board`, `setBoard`, `canAdd`, `tryBoardAgain`). Nothing in `Amp.h` or `Amp.cpp` was changed. Tested by `Tests/amp_page.py` section 12. The board is compared with the stage artist's reference in `Tests/amp_board_proof.py`.

- **The board picture.** The page puts the pedals together itself, in the order `art/pedal_proof.py` uses: the floor, then every pedal's shadow, then for each pedal the ink cover, light and sheen in linear light (256-entry decode, 4096-entry encode), the paint, the metal, the pressed footswitch, the knob frame, and the glow. The knob frames are added to the full-size picture only for the comparison; in play they are live knobs on top. Measured against `pedal_proof.py`'s `row()` for the same four pedals, with no print: at most 1/255 apart over the pedals' bodies (mean 0.003), and at most 3/255 over the whole floor (mean 0.08, from the floor's JPEG decoded by another library). The name is set by the page in the art's measured size (cap 24 px, 20 px over 8 letters). The knobs' words are twice the art's: bold capitals 19 px tall in floor pixels, centred 80 px under the knob's centre, clear of its ticks and of the knob below (at 9.2 px they were 3 to 4 pt on screen at 1440: the beginner-advocate). Pointed at or turned, a knob's name and value stand in the line under its pedal: **Drive 6.5**. The Boost keeps the words DRIVE and TIGHT, although the art's `boost` entry says `words: false`.
- **A held footswitch** (hard to see in the art): while it is held, a light ring is drawn round it.
- **Cream knobs on Cream paint** (they nearly vanish): the maker does not offer Cream knobs when the paint is Cream. If Cream knobs were already chosen, they become Black and a note under the swatches says why.
- **Lights:** the maker offers only Green and Blue. The art has no white light, and red and orange are kept for warnings.
- **Arrows in edit mode:** each pedal's ‹ › sit together, centred under its own line. When they sat at the pedals' edges, one pedal's › and the next pedal's ‹ read as one control.
- **Saved pedals...** (right-click, or the full board's link) opens the list ready to put a pedal on whenever the board has room. **The list's reasons:** besides On the board and Computer at its limit, a pedal reads **Three added already** when three of the band's own pedals are on the board and the Boost is not (the engine's rule: the Boost and three more), with the help "Comp can't go on: a board holds the Boost and three more pedals, and three are on it. Take one off first, or put the Boost back." In that state the outline reads **Put the Boost back** (help "Only the Boost fits in this place.") and a click puts it back. A saved pedal whose copy has gone reads **File gone** ("Green Drive's file is gone from this computer. To use it again, delete it from Saved pedals, then add the pedal file again."). Any other refusal shows the engine's own sentence as the reason, on up to two lines.
- **The maker's knob lines** are one line each: Drive "How hard your guitar hits it. 5 is as recorded."; Tone "Brighter or darker. At 5 it sounds as recorded."; Blend "0 is your clean guitar only, 10 the pedal only."; Level "Always there. How loud it is when it is on." Level's tick is drawn ticked at full strength and a click does not change it.
- **A pedal found again** has a grey line under the maker's title: "Live Room found the sound, but not how the pedal looked. Choose its look again, or press Save to keep this one."
- **The delete sheet,** with one preset or scene: "The preset is not changed: it will play without Green Drive and show it as missing." ("they" for more than one). "X was deleted from the saved pedals." goes when a preset or the board changes.
- **The empty board:** "No pedals on the board. Press Edit pedals, above, to add one." 
- **Under a pedal,** "Not playing: computer at its limit" comes before the few words that follow an action ("X is back."); under a missing pedal the few words ("That is not X. Choose X's file.") show. The words that were there about the board ("The board is full...") are cleared when the board changes.
- **Knob places** (the art names its places Level first; the page does not follow those names): in reading order, top row left to right and then the next, Drive takes the first place, Level the top row's right place (on a two-knob pedal the right, on a one-knob pedal its only place), and Tone, Blend and Tight fill the rest in that order, as on the classic drive pedal. Layout 3 (three knobs): Drive top left, Level top right, Tone below. Layout 4: Drive and Level on top, Tone and Blend below. Layout 2: Drive (or the other knob) left, Level right; the Boost Drive left, Tight right. Layout 1: Level.
- **Drag:** the pedal is lifted 24 pt and follows the pointer whole (fully opaque), 4 % larger, with a large soft shadow, drawn over everything, with no x and no knobs or footswitch of its own to press while it is held. Its place is left as an empty outline, as the + outline is but with no +. The label under it, and the label under the pedal it is held over, are hidden. (The beginner-advocate's 70 % was tried and dropped: with photoreal art the two pedals show through each other, two footswitches, two names, and read as one broken pedal.) A bright upright bar stands in the gap where it will land. Under the board: **Drop to put Big Fuzz between Green Drive and Boost.** ("first, before X", "last, after X", or "Drop to leave X where it is."). The other pedals do not slide aside.
- **Edit arrows** stand in one row for the whole board, under the lines. When any pedal has Find the file..., Take it off or Try again, the row moves below them.
- **Rename** in the saved pedals' list is typed in the row itself.
- **The tip in the maker** shows while the band has no pedals of its own, not once per computer.
- **Find the file... for a damaged or lost copy** (built once plugin-host's 9cbad30 made adding the same file again write the copy anew): an **unreadable** pedal shows **[Find the file...]** and **Take it off** under it, as a missing one does, with the help "Green Drive's file could not be read. Playing without it. Find the file, or take it off the board." (also in its right-click menu). In Saved pedals, a row reading **File gone** has **Find the file...** in its ... menu, and its help reads "Green Drive's file is gone from this computer. Find the file to use it again." The file chosen is checked by its contents; the wrong one gets "That is not Green Drive. Choose Green Drive's file." The right one is added again with the pedal's look unchanged (no maker: the band chose its look already), every board that has it plays it again in one dip, and the page says **Green Drive is back.** under the pedal, or as a line when it is on no board.
- **Test commands** (test copy only): `amppage <i> board ...` with `edit`, `press`, `hold`, `knob`, `drag`, `menu`, `key`, `undo`, `saved`, `list`, `listkey`, `rename`, `look`, `delete`, `pedalfile`, `find`, `maker ...`, `sheet ...`, `shot <file> [noprint] [noknobs] [noglow]`. `dump` reports all of the board under `board`.
