# The hi-hat's "Pedal" block on the phone's Superior Drummer screen (the "follow the pedal" switch, the last hit, and
# the way to "Pedal positions") and that screen: one upright bar with a point where each sound begins, dragged or
# nudged, and "Set closed" / "Set open", which listen to the pedal. Driven in WebKit; read back from Live Room.
# Run: python3 Tests/hat_pedal_page.py
import lr, sys, time, json
from lr import *
from page import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else ''))
    if not ok: fails.append(what)
def has(lines, what, wanted): check(what, any(wanted in l for l in lines), '' if any(wanted in l for l in lines) else 'wanted "%s"' % wanted)
def lacks(lines, what, unwanted): check(what, not any(unwanted in l for l in lines), unwanted)
def pedal(): return drummap()['pedal']
LOG = js("const of = window.fetch; window.__posts = []; window.fetch = (u, o) => { if (o && o.method === 'POST' && /padHat/.test(o.body)) window.__posts.push(o.body.replace(/\"tag\":\\d+,?/, '')); return of(u, o); };")
posts = lambda label: js("const p = window.__posts.splice(0); return %r + ': ' + p.length + ' ' + p.join(' ').slice(0, 160)" % label)
PARTS = "[...document.querySelectorAll('.sd3 .panel > .sec.fold')].map(h => h.querySelector('h3').textContent + (h.parentNode.classList.contains('shut') ? ' (folded)' : '')).join(', ')"
BLOCK = "[...document.querySelectorAll('.sd3 .panel')].find(p => p.querySelector('.sec.fold h3') && p.querySelector('.sec.fold h3').textContent === 'Pedal')"
SWITCH = BLOCK + ".querySelector('.sw')"
LAST = BLOCK + ".querySelector('.sd-last').textContent"
SHEET = "document.querySelector('.sheet.sd-pp')"
TRACK = SHEET + ".querySelector('.pp-track')"
VALUES = "[..." + SHEET + ".querySelectorAll('.pp-pt')].map(p => p.textContent).join(' ')"
NAMES = "[..." + SHEET + ".querySelectorAll('.pp-names span')].map(t => t.textContent + (t.classList.contains('off') ? ' (none)' : '') + (t.classList.contains('on') ? ' (lit)' : '')).join(', ')"
NOW = "[..." + SHEET + ".querySelector('.pp-now').children].map(c => c.textContent).join(' | ')"
SEL = "(() => { const s = " + SHEET + ".querySelector('.pp-sel'); return s.children[0].textContent + ' ' + s.children[1].textContent + ' ' + s.querySelector('b').textContent; })()"
SAID = "[..." + SHEET + ".querySelectorAll('.pp-side > div > small')].map(s => s.textContent || '-').join(' | ')"
MSG = "(() => { const m = " + SHEET + ".querySelector('.sd-msg'); return m.style.display === 'none' ? 'none' : m.textContent; })()"
SETS = "[..." + SHEET + ".querySelectorAll('button.set')].map(b => b.textContent + (b.classList.contains('on') ? ' (on)' : '')).join(' / ')"
RESET = SHEET + ".querySelector('button.sd-reset')"
def kit(what, **c): return js("await fetch('/cmd', { method: 'POST', body: JSON.stringify(%s) });" % json.dumps(dict(a=what, **c)))   # (test copy only: as if the kit had sent it)
def hit(at, note=42): return kit('drumPedal', at=at) + kit('drumHit', note=note, vel=90)   # the kit says where the pedal is just before each hi-hat note
def sheet(): return js(BLOCK + ".querySelector('button.sd-act').click();") + wait(0.5)
def setb(which): return js(SHEET + ".querySelectorAll('button.set')[%d].click();" % (0 if which == 'open' else 1)) + wait(0.3)
def nudge(by, times=1): return js("for (let i = 0; i < %d; i++) %s.querySelectorAll('.pp-sel button')[%d].click();" % (times, SHEET, 0 if by < 0 else 1))
# A finger on point n: on its number ('pill') or on its line across the bar ('bar', dy px from the line), moved px down (up if negative).
def finger(n, px, on='pill', dy=0): return js('''const t = %s, r = t.getBoundingClientRect(), p = t.querySelectorAll('.pp-pt')[%d].getBoundingClientRect(), l = t.querySelectorAll('i')[%d].getBoundingClientRect();
  const x = %s, y = %s;
  const fire = (type, d) => t.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, pointerId: 3, pointerType: 'touch', clientX: x, clientY: y + d, button: 0, buttons: 1 }));
  fire('pointerdown', 0); for (let k = 1; k <= 10 && %d; k++) { fire('pointermove', %d * k / 10); await new Promise(r => setTimeout(r, 20)); } fire('pointerup', %d);'''
    % (TRACK, n, n, 'p.left + p.width / 2' if on == 'pill' else 'r.left + 22', 'p.top + p.height / 2' if on == 'pill' else 'l.top + l.height / 2 + %d' % dy, 1 if px else 0, px, px))

fresh_band(); start(); quiet_band()
OWN = pedal()['own']; ID = lr.DRUMS; assert OWN == [8, 30, 60, 90, 117, 126], OWN   # (the numbers below are for the band's own kit)
print('--- the hi-hat has a short Pedal block after its levels: the switch, the last hit, and the way to the positions')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + say('parts', PARTS) + say('switch', SWITCH + ".getAttribute('aria-checked')") + say('last', LAST)
    + say('block', "(b => b.querySelectorAll('.sd-pd, .sd-lvr, .sd-foot').length + ' rows, ' + b.querySelectorAll('button').length + ' buttons, ' + [...b.querySelectorAll('p.hint')].filter(p => p.style.display !== 'none').map(p => p.textContent.length).join('+') + ' letters of hint, go: ' + b.querySelector('button.sd-act span').textContent)(" + BLOCK + ")")
    + hit(101, 46) + wait(2.5) + say('last then', LAST)
    + js(SWITCH + ".click();") + wait(2.5) + posts('switch') + say('switch now', SWITCH + ".getAttribute('aria-checked')") + say('last on', LAST))
has(lines, 'between the hi-hat\'s levels and its curve, open', 'parts: Level, Hi-hat levels, Pedal, Velocity curve, Notes')
has(lines, 'the switch starts off', 'switch: false'); has(lines, 'no hit yet', 'last: Last hit: none yet')
has(lines, 'no rows of sliders are left; two buttons (the switch and "Pedal positions") and one line of hint', 'block: 0 rows, 2 buttons, 94 letters of hint, go: Pedal positions')
has(lines, 'the last hit says what it would play (the switch is off)', 'last then: Last hit: 101 · would be Open 1')
has(lines, 'one tap on the switch is one request', 'switch: 1 {"id":%d,"a":"padHat","follow":true}' % ID); has(lines, 'and it shows on', 'switch now: true'); has(lines, 'and the last hit says what it plays', 'last on: Last hit: 101 → Open 1')
check('Live Room has it on', pedal()['follow'] is True, pedal())

print('--- "Pedal positions" opens the bar: open at the top, closed at the bottom, a point for each sound after the first')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + sheet() + say('title', SHEET + ".querySelector('.sheettitle').textContent") + say('ends', "[..." + SHEET + ".querySelectorAll('.pp-end')].map(e => e.textContent).join(' / ')")
    + say('values', VALUES) + say('names', NAMES) + say('chosen', SEL) + say('now', NOW) + say('sets', SETS) + say('foot shown', TRACK + ".querySelector('em').style.display !== 'none'")
    + say('order', "(t => { const y = [...t.querySelectorAll('i')].map(l => l.getBoundingClientRect().top); return y.every((v, n) => !n || v > y[n - 1]) ? 'downwards' : 'NOT in order'; })(" + TRACK + ")")
    + say('bar px', "Math.round(" + TRACK + ".getBoundingClientRect().height)") + say('no scroll under a finger', "getComputedStyle(" + TRACK + ").touchAction + ' ' + document.body.style.overflow")
    + say('numbers apart', "(t => { const y = [...t.querySelectorAll('.pp-pt')].map(l => l.getBoundingClientRect().top); return Math.round(Math.min(...y.slice(1).map((v, n) => v - y[n]))); })(" + TRACK + ")")
    + hit(101, 46) + wait(2.5) + say('now then', NOW) + say('names then', NAMES) + say('foot then', TRACK + ".querySelector('em').style.display !== 'none'")
    + kit('drumPedal', at=30) + wait(2.5) + say('now pressed', NOW))
has(lines, 'its title', 'title: Pedal positions'); has(lines, 'both ends are labelled', 'ends: Open · foot up / Closed · foot down')
has(lines, 'starting at Superior Drummer\'s own numbers', 'values: 8 30 60 90 117 126'); has(lines, 'the seven sounds are named beside the gaps, the foot\'s one lit', 'names: Open 5, Open 4, Open 3, Open 2, Open 1 (lit), Closed, Tight')
has(lines, 'the point where Closed begins is chosen to start with', 'chosen: Closed begins at 117'); has(lines, 'the points run down the bar', 'order: downwards')
has(lines, 'the foot is where Live Room last heard it; this page has seen no hit yet', 'now: Foot: 101 · Open 1 | Last hit: none yet'); has(lines, 'and it is marked on the bar', 'foot shown: true'); has(lines, 'both set buttons', 'sets: Set open / Set closed')
check('the bar is 420 to 480 px tall', any(l.strip().startswith('bar px: ') and 420 <= int(l.split(': ')[1]) <= 480 for l in lines)); has(lines, 'the page can\'t scroll under a finger on it', 'no scroll under a finger: none hidden')
check('numbers that are close on the bar are drawn apart (32 px)', any(l.strip().startswith('numbers apart: ') and int(l.split(': ')[1]) >= 32 for l in lines))
has(lines, 'a hit shows where the foot was and what it played', 'now then: Foot: 101 · Open 1 | Last hit: 101 → Open 1'); has(lines, 'and lights that sound', 'Open 1 (lit), Closed, Tight'); has(lines, 'and marks the foot on the bar', 'foot then: true')
has(lines, 'a press of the pedal alone moves the foot and leaves the last hit', 'now pressed: Foot: 30 · Open 3 | Last hit: 101 → Open 1')

print('--- dragging a point, by its number or on the bar; neighbours stop it; tap one and nudge it')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + sheet()
    + finger(3, -35) + say('while', 'dragging') + wait(3.0) + posts('one drag') + say('values', VALUES) + say('chosen', SEL)
    + finger(2, 0) + say('tapped', SEL) + wait(1.5) + posts('a tap') + nudge(1, 3) + wait(3.0) + posts('three taps on plus') + nudge(-1) + wait(3.0) + posts('one on minus') + say('values then', VALUES)
    + finger(5, -60, 'bar', 3) + wait(3.0) + posts('the lowest point, by the bar') + say('values close', VALUES) + say('names close', NAMES) + say('chosen close', SEL) + say('plus', "!" + SHEET + ".querySelectorAll('.pp-sel button')[0].disabled + ' ' + !" + SHEET + ".querySelectorAll('.pp-sel button')[1].disabled")
    + finger(0, 700) + wait(3.0) + say('values pushed', VALUES)
    + finger(1, -40, 'bar') + wait(3.0) + say('values up', VALUES) + finger(4, 40, 'bar') + wait(3.0) + say('values down', VALUES) + say('scrolled', SHEET + ".querySelector('.sheetlist').scrollTop + ' ' + scrollY"))
P = pedal(); A = P['at']
has(lines, 'a drag ends cleanly', 'while: 0'); has(lines, 'and is one request with every position', 'one drag: 1 {"id":%d,"a":"padHat","at":[8,30,60,%d,117,126]}' % (ID, A[3]))
check('"Open 1" was dragged up from 90 (to %d)' % A[3], 76 <= A[3] <= 86, A); has(lines, 'and is the chosen point', 'chosen: Open 1 begins at %d' % A[3])
has(lines, 'a tap chooses a point', 'tapped: Open 2 begins at 60'); has(lines, 'and sends nothing', 'a tap: 0')
has(lines, 'three quick taps on + are one request', 'three taps on plus: 1 {"id":%d,"a":"padHat","at":[8,30,63,%d,117,126]}' % (ID, A[3])); has(lines, 'and − takes one off', 'one on minus: 1 {"id":%d,"a":"padHat","at":[8,30,62,' % ID)
has(lines, 'a finger just under the lowest line takes that point, not the one 9 above it; dragged up it stops at its neighbour', 'the lowest point, by the bar: 1 {"id":%d,"a":"padHat","at":[8,30,62,%d,117,117]}' % (ID, A[3]))
has(lines, 'so no Closed is left, and its name says so', 'Closed (none), Tight'); has(lines, 'the stopped point is chosen', 'chosen close: Tight begins at 117'); has(lines, 'and can only be nudged down the bar', 'plus: false true')
has(lines, 'dragged right down, the first point stops at the second', 'values pushed: 30 30 62')
check('of two points at one number, a finger moved up takes the first', any(l.strip().startswith('values up: ') and int(l.split()[2]) < 30 and l.split()[3] == '30' for l in lines), [l for l in lines if 'values up' in l])
check('and a finger moved down takes the last', any(l.strip().startswith('values down: ') and l.split()[6] == '117' and 117 < int(l.split()[7]) <= 128 for l in lines), [l for l in lines if 'values down' in l])
has(lines, 'nothing scrolled meanwhile', 'scrolled: 0 0'); has(lines, 'no page errors', 'page errors: []')
check('Live Room has what the page shows', any(('values down: ' + ' '.join(str(x) for x in A)) in l for l in lines), A)

print('--- "Set closed" listens to the pedal: the lowest number heard, less 2, is where Closed begins; the points before it keep their spacing')
change(a='padHat', at=[45, 60, 79, 99, 117, 123])
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + sheet() + setb('closed') + say('sets', SETS) + say('now', NOW) + shot('hat_pedal_listening_390')
    + kit('drumHit', note=38, vel=90) + wait(1.5) + say('after a snare hit', NOW) + hit(121) + hit(110) + hit(118) + wait(1.2) + say('hearing', NOW) + wait(3.5) + posts('set closed') + say('sets after', SETS)
    + say('values', VALUES) + say('said', SAID) + say('chosen', SEL) + say('message', MSG) + shot('hat_pedal_set_390')
    + setb('open') + say('sets open', SETS) + say('now open', NOW) + kit('drumPedal', at=40) + hit(47, 46) + hit(44, 46) + wait(4.5) + posts('set open') + say('values open', VALUES) + say('said open', SAID) + say('chosen open', SEL))
has(lines, 'the button shows it is listening', 'sets: Set open / Listening…Tap when done (on)'); has(lines, 'and says what to do', 'now: Hold the pedal down and hit the hi‑hat… | Listening for the pedal')
has(lines, 'a hit on another drum is not the pedal', 'after a snare hit: Hold the pedal down and hit the hi‑hat… | Listening for the pedal')
check('what it hears is shown, with the lowest', any('hearing: Hold the pedal down' in l and 'lowest 110' in l for l in lines) or any('set closed: 1' in l for l in lines))
has(lines, 'a second and a half after the last, one request: Closed at 108, the four before it re-spread from 45', 'set closed: 1 {"id":%d,"a":"padHat","at":[45,58,75,92,108,123]}' % ID)
has(lines, 'it stops listening', 'sets after: Set open / Set closed'); has(lines, 'the points show it', 'values: 45 58 75 92 108 123'); has(lines, 'what the foot read is shown', 'said: - | Closed foot: 110')
has(lines, 'Closed\'s point is chosen, for fine setting', 'chosen: Closed begins at 108'); has(lines, 'no message', 'message: none')
has(lines, '"Set open" listens the same way', 'sets open: Listening…Tap when done (on) / Set closed'); has(lines, 'with its own words', 'now open: Lift your foot to open and hit the hi‑hat… | Listening for the pedal')
has(lines, 'the highest number heard (47, of 40, 47, 44), plus 2, is the first point; the rest re-spread up to Closed', 'set open: 1 {"id":%d,"a":"padHat","at":[49,61,77,93,108,123]}' % ID)
has(lines, 'shown', 'values open: 49 61 77 93 108 123'); has(lines, 'with both feet read', 'said open: Open foot: 47 | Closed foot: 110'); has(lines, 'and the first point chosen', 'chosen open: Open 4 begins at 49')
check('Live Room has them', pedal()['at'] == [49, 61, 77, 93, 108, 123], pedal())

print('--- nonsense is refused, nothing heard is said plainly, a firm foot still reaches Tight')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + sheet()
    + setb('open') + hit(115, 46) + wait(4.5) + posts('open as far down as closed') + say('message', MSG) + say('values', VALUES)
    + setb('closed') + say('message while listening again', MSG) + hit(30) + wait(4.5) + posts('closed as far up as open') + say('message then', MSG)
    + setb('closed') + setb('closed') + wait(1.5) + posts('tapped again with nothing heard') + say('sets', SETS) + say('message stopped', MSG)
    + setb('closed') + wait(11.5) + posts('nothing heard') + say('sets left', SETS) + say('message nothing', MSG) + shot('hat_pedal_nothing_390')
    + setb('closed') + kit('drumPedal', at=127) + wait(4.5) + posts('a press alone') + say('values firm', VALUES))
has(lines, 'an open foot as far down as closed changes nothing', 'open as far down as closed: 0'); has(lines, 'and says why', 'message: Your foot read 115: that is as far down as closed (108). Nothing was changed.'); has(lines, 'the points stay', 'values: 49 61 77 93 108 123')
has(lines, 'listening again clears the message', 'message while listening again: none'); has(lines, 'a closed foot as far up as open changes nothing', 'closed as far up as open: 0'); has(lines, 'and says why', 'message then: Your foot read 30: that is no further down than open (49). Nothing was changed.')
has(lines, 'tapping the listening button with nothing heard just stops', 'tapped again with nothing heard: 0'); has(lines, 'stopped', 'sets: Set open / Set closed'); has(lines, 'without a message', 'message stopped: none')
has(lines, 'ten seconds with nothing from the pedal changes nothing', 'nothing heard: 0'); has(lines, 'stops listening', 'sets left: Set open / Set closed'); has(lines, 'and says so plainly', 'message nothing: Nothing came from the pedal. Tap Set closed again, then hit the hi-hat.')
has(lines, 'a pedal press alone (127) puts Closed at 125, and Tight moves above it, to 126', 'a press alone: 1 {"id":%d,"a":"padHat","at":[49,64,85,106,125,126]}' % ID); has(lines, 'shown', 'values firm: 49 64 85 106 125 126')
has(lines, 'no page errors', 'page errors: []')
check('Live Room has them', pedal()['at'] == [49, 64, 85, 106, 125, 126], pedal())

print('--- pictures: the block and the bar at 390 x 844, and both at 320 wide')
change(a='padHat', at=[45, 60, 79, 99, 117, 123])
TOP = js(BLOCK + ".scrollIntoView({ block: 'start' }); scrollBy(0, -228);") + wait(0.4)   # (the picture of the kit stays at the top of the screen, 215 px of it)
SIZES = say('targets', "Math.min(...[..." + SHEET + ".querySelectorAll('button')].filter(b => b.style.visibility !== 'hidden').map(e => Math.round(e.getBoundingClientRect().height)))") \
    + say('bar px', "Math.round(" + TRACK + ".getBoundingClientRect().height)") + say('names fit', "[..." + SHEET + ".querySelectorAll('.pp-names span')].every(t => t.getBoundingClientRect().left >= " + SHEET + ".querySelector('.pp-names').getBoundingClientRect().left) ? 'yes' : 'NO'") \
    + say('side fits', "[..." + SHEET + ".querySelectorAll('.pp-side button, .pp-sel span, .pp-side small')].every(e => e.scrollWidth <= e.clientWidth + 1) ? 'yes' : 'NO'")
lines = run(open_drums() + wait(1.5) + pick('Hi-hat') + hit(101, 46) + wait(2.5) + TOP + shot('hat_pedal_block_390')
    + say('block targets', "Math.min(...[..." + BLOCK + ".querySelectorAll('button')].map(e => Math.round(e.getBoundingClientRect().height)))") + sheet() + OVER + shot('hat_pedal_bar_390') + SIZES)
has(lines, 'no sideways scroll at 390', 'overflow px: 0'); has(lines, 'the block\'s controls are 44 px tall', 'block targets: 44'); has(lines, 'the sheet\'s buttons are at least 44 px tall', 'targets: 44')
has(lines, 'names fit beside the bar', 'names fit: yes'); has(lines, 'nothing is cut off beside it', 'side fits: yes'); has(lines, 'no page errors', 'page errors: []')
lines = run(open_drums() + wait(1.5) + pick('Hi-hat') + hit(101, 46) + wait(2.5) + TOP + OVER + shot('hat_pedal_block_320') + sheet() + OVER + shot('hat_pedal_bar_320') + SIZES
    + setb('open') + OVER + shot('hat_pedal_listening_320') + say('side fits listening', "[..." + SHEET + ".querySelectorAll('.pp-side button, .pp-now b')].every(e => e.scrollWidth <= e.clientWidth + 1) ? 'yes' : 'NO'") + setb('open')
    + js(SHEET + ".querySelector('.sheetlist').scrollTop = 9999;") + wait(0.3) + shot('hat_pedal_bar_end_320')
    + say('ends in view', "[..." + SHEET + ".querySelectorAll('.pp-end')].every(e => { const r = document.createRange(); r.selectNodeContents(e); const b = r.getBoundingClientRect(); return b.left >= 16 && b.right <= innerWidth - 16; }) ? 'yes' : 'NO'"), 320, 693)
check('no sideways scroll at 320', sum(1 for l in lines if 'overflow px: 0' in l) == 3); has(lines, 'buttons are at least 44 px tall', 'targets: 44'); has(lines, 'names fit beside the bar', 'names fit: yes')
has(lines, 'nothing is cut off beside it', 'side fits: yes'); has(lines, 'nor while listening', 'side fits listening: yes'); has(lines, 'both end labels are whole', 'ends in view: yes'); has(lines, 'no page errors', 'page errors: []')
check('the bar is 420 to 480 px tall at 320 x 693 too', any(l.strip().startswith('bar px: ') and 420 <= int(l.split(': ')[1]) <= 480 for l in lines))

print('--- back to Superior Drummer\'s own, and Done')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + sheet() + say('reset offered', "!" + RESET + ".disabled") + js(RESET + ".click();") + wait(3.0) + posts('reset') + say('values', VALUES) + say('reset now offered', "!" + RESET + ".disabled")
    + tap('Done') + say('sheet', SHEET + " ? 'still there' : 'gone'") + say('page scrolls again', "document.body.style.overflow === ''") + say('switch', SWITCH + ".getAttribute('aria-checked')"))
has(lines, 'offered when the positions are the player\'s', 'reset offered: true'); has(lines, 'one request', 'reset: 1 {"id":%d,"a":"padHat","reset":true}' % ID)
has(lines, 'the numbers are Superior Drummer\'s again', 'values: 8 30 60 90 117 126'); has(lines, 'nothing left to reset', 'reset now offered: false')
has(lines, 'Done goes back to the hi-hat', 'sheet: gone'); has(lines, 'which scrolls again', 'page scrolls again: true'); has(lines, 'the switch is left on', 'switch: true')
check('Live Room has them', pedal()['at'] == OWN and pedal()['follow'] is True, pedal())

print('--- another piece has no Pedal block')
lines = run(open_drums() + wait(1.5) + pick('Snare') + say('parts', PARTS))
check('the snare has none', any(l.startswith('parts: ') and 'Pedal' not in l for l in lines))
stop()
print('pictures in', SHOTS)
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
