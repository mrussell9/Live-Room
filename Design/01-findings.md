# Live Room redesign: what we found

Phase one answer. Based on three research reports in `Design/research/` (the big recording programs, live and headphone-mix software, and an audit of Live Room as it is today).

A note on certainty. Most manuals could be read, but Avid blocks its Pro Tools pages, so Pro Tools is the least checked. Nobody publishes exact sizes or button colours, so pixel figures and several colour claims are informed estimates, to be measured from real screenshots before they are treated as fact.

## What the professional programs have in common

We looked at Pro Tools, Ableton Live, FL Studio, Logic, REAPER, Studio One, Bitwig and Cubase.

**Layout**
- One main window. The timeline is in the middle and never hides. Around it are side and bottom panels (track details, a file browser, the mixer, the note editor) that each open and close with a single key.
- Panels sit edge to edge, separated by thin lines. No floating boxes.

**Transport** (the play, stop and record controls)
- Stop, play and record sit together. Space starts and stops. Record is red.
- Two position read-outs at once: bars and beats, and minutes and seconds. Tempo and the click sit beside them.
- The loop is a bar you drag in the ruler above the timeline.

**Tracks**
- Every track has the same small lettered buttons: M (mute), S (solo), R (record-ready, called "armed"), often I (hear the input).
- Every track has a colour. It shows as a stripe on the track, on its recordings, and on its mixer channel.

**Mixer strips** (one vertical channel per sound)
- Always the same order, top to bottom, following the signal: effects, sends (a copy sent to reverb or to someone's headphones), routing, left-right position, the lettered buttons, the fader with its meter beside it, the name at the bottom.

**Meters**
- A meter has a scale in decibels (dB, the unit of level), a line that holds the loudest recent peak, and a red light that stays on after an overload until you click it.
- Green for normal, yellow near the top, red only for overload.
- Every fader shows its level as a number you can type over. Double-click returns it to 0 dB. A held key gives fine movement. (The typed number is confirmed; the reset and fine gestures are general knowledge, not checked per program.)

**Editing**
- You rarely pick a tool. The pointer changes job by where it is on a recording: middle moves it, edges shorten it, top corners fade it. Explicit tools exist for experts.
- A snap-to-grid switch, with a key you hold to ignore it for a moment.
- Right-click offers actions everywhere.

**Help**
- A fixed line or box shows what the thing under the pointer is. Bitwig's also lists what happens with each held key, which is how people learn the fast ways. It can be turned off.
- Logic once had a global "simple mode" and removed it. What survived everywhere is letting people open and close individual panels.

**Look**
- Plain grey, no colour tint. Colour appears only where it means something (red record, yellow solo, meters) or belongs to the user (track colours). No brand colour on buttons.
- Small, tight controls: roughly 20 px buttons, 11 to 13 px text (estimates).
- One plain typeface, ordinary capitalisation, numbers that do not jiggle as they change.

Headphone-mix products (RME, PreSonus, Behringer, Allen & Heath, Zoom) add two habits musicians already know: **pick whose mix you are editing, then the faders are that mix**, and **one "more me" control**. None shows a musician a grid of sends. Stage programs (MainStage, Cantabile, Studio One's Show page) separate a calm surface for playing from a detailed one for setting up, switched with one key without interrupting sound.

## What Live Room is missing

Ranked by how much it hurts.

1. **One idea of "record".** Three different record buttons with similar names.  *Both.*
2. **A clear split between global and per-page.** Add Member, the setlist and the song target sit on every page, including where they do nothing. *Both.*
3. **One master volume.** There are three (top bar, Mixer page, Studio "Master" track) and no stated order. *Both.*
4. **One transport and one tempo.** Space means "start the click" on two pages and "play the song" on the third. *Both.*
5. **A menu bar.** No File, Edit or Help; no Undo in a menu; shortcuts are only in tooltips. *Both.*
6. **A judged engine status.** The screenshot shows laptop speakers and 50 ms delay (unplayable) in the same quiet grey as a good setup. *Beginners most.*
7. **Real meters and faders in the Studio.** No scales, no peak hold, no overload light. *Pros.*
8. **Live information on the Stage.** Two of three players are muted in the screenshot and the room looks normal. No levels, no warnings, no quick mute. *Both.*
9. **Features that exist only on right-click:** markers, punch-in range, clip volume, routing, sends, track colour, delete. *Both.*
10. **A first-run path and useful empty screens.** Setup is spread over four places; empty screens show a sentence, not a next step. *Beginners.*
11. **A proper headphone-mix view.** No "more me", no strong sign of whose mix is being edited, no pan or solo, phones invisible. *Both.*
12. **Effects and sends as real controls.** Today they are nested menus with fixed steps. *Pros.*
13. **An inspector** (a side panel showing the selected track or clip), a file browser and export choices. *Pros.*
14. **Visible tools.** One hidden split tool; adding a note needs Cmd-click. *Both.*
15. **One vocabulary.** Member, player, musician; "take" meaning two things; main, master. *Beginners.*
16. **Undo outside the Studio, and one place for messages.** *Both.*

## Why it looks generic today

- **Blue-grey panels with one amber accent.** This exact palette is the default of machine-generated dark interfaces.
- **Amber does nine jobs:** brand, main button, selection, "on", solo, beat one, hints, warnings, fader fill. When one colour means everything it means nothing. Mute is red on two pages and grey on the third, where red means armed.
- **Rounded floating cards.** Each mixer channel is its own box with gaps. Real consoles are continuous strips.
- **Small spaced-out capitals** above everything: TRANSPORT, SETLIST, INTO, MASTER, TRACKS.
- **Permanent explaining sentences** where controls or status should be ("What goes to the main outputs and into recordings.").
- **Lots of empty space.** Six channels take half the Mixer; one fader runs the full window height; seven tracks fit in the Studio; a quarter of the Studio's height is bars.
- **Two filled call-to-action buttons in the header,** like a website.
- **A bright 3D room pasted into flat dark bars.** They share no palette, and the dark name labels sit on the floor like tooltips.
- **System font, numbers that jiggle,** soft shadows, two different gear icons.

Not true here, though often said of such designs: the buttons are not pills, and zoom controls exist (they are just tiny).

## What is good and stays

- **The room.** A band sees itself and clicks a person. No recording program has this. It needs to belong to the rest of the window, not be removed.
- **One-press band recording** with its accidental-double-press guard.
- **Recording every take three ways** (as heard, raw, and the notes), with take lanes and choosing the best parts by dragging.
- **The plain wording.** It is good writing in the wrong place; it moves to the help line and empty screens.
- **Track colours by instrument or player,** including a colour-blind-safe set.
- **The fader behaviour:** marked 0 dB, double-click to reset, type a number, Shift for fine.
- **Songs that are put away, not closed; autosave.**
- **The phone remote's amp and drum-kit screens,** which have more character than the desktop.
- **The hardware tools:** MIDI monitor, hi-hat pedal view, drum-note learning.
- **A central style definition in the code,** so the new look is applied in one place.
