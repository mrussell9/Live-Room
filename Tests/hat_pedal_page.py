# The hi-hat's "Pedal" block on the phone's Superior Drummer screen: the "follow the pedal" switch, where the foot is
# and which sound the last hit played, and where each sound begins. Driven in WebKit; read back from Live Room.
# Run: python3 Tests/hat_pedal_page.py
import lr, sys, time, json
from lr import *
from page import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else ''))
    if not ok: fails.append(what)
def has(lines, what, wanted): check(what, any(wanted in l for l in lines), '' if any(wanted in l for l in lines) else 'wanted "%s"' % wanted)
def pedal(): return drummap()['pedal']
LOG = js("const of = window.fetch; window.__posts = []; window.fetch = (u, o) => { if (o && o.method === 'POST' && /padHat/.test(o.body)) window.__posts.push(o.body.replace(/\"tag\":\\d+,?/, '')); return of(u, o); };")
posts = lambda label: js("const p = window.__posts.splice(0); return %r + ': ' + p.length + ' ' + p.join(' ').slice(0, 160)" % label)
PARTS = "[...document.querySelectorAll('.sd3 .panel > .sec.fold')].map(h => h.querySelector('h3').textContent + (h.parentNode.classList.contains('shut') ? ' (folded)' : '')).join(', ')"
BLOCK = "[...document.querySelectorAll('.sd3 .panel')].find(p => p.querySelector('.sec.fold h3') && p.querySelector('.sec.fold h3').textContent === 'Pedal')"
ROW = BLOCK + ".querySelectorAll('.sd-pd')[%d]"      # 0: where the second sound begins ... 5: where the last does
SWITCH = BLOCK + ".querySelector('.sw')"
FOOT = "(() => { const f = " + BLOCK + ".querySelector('.sd-foot'); return f.querySelector('.sd-plh b').textContent + ' | bar ' + Math.round(parseFloat(f.querySelector('.bar i').style.width)) + '% | marks ' + [...f.querySelectorAll('.bar em')].map(m => m.style.display === 'none' ? '-' : Math.round(parseFloat(m.style.left))).join(' ') + ' | lit ' + [...f.querySelectorAll('.names span.on')].map(t => t.textContent).join(); })()"
NAMES = "[..." + BLOCK + ".querySelectorAll('.sd-foot .names span')].filter(t => t.style.display !== 'none').map(t => t.textContent || '.').join(' ')"
LAST = BLOCK + ".querySelector('.sd-foot .last').textContent"
VALUES = "[...%s.querySelectorAll('.sd-pd')].map(r => r.querySelector('.sd-plh b').textContent).join(' ')" % BLOCK
ROWS = "[...%s.querySelectorAll('.sd-pd')].map(r => r.querySelector('.sd-plh span').textContent + (r.querySelector('.sd-plh small').textContent ? ' [' + r.querySelector('.sd-plh small').textContent + ']' : '')).join(' / ')" % BLOCK
def kit(what, **c): return js("await fetch('/cmd', { method: 'POST', body: JSON.stringify(%s) });" % json.dumps(dict(a=what, **c)))   # (test copy only: as if the kit had sent it)
def hit(at, note=42): return kit('drumPedal', at=at) + kit('drumHit', note=note, vel=90)   # the kit says where the pedal is just before each hi-hat note
def minus(n, times=1): return js("for (let i = 0; i < %d; i++) %s.querySelector('.sd-lvr button').click();" % (times, ROW % n))
def plus(n, times=1): return js("for (let i = 0; i < %d; i++) %s.querySelectorAll('.sd-lvr button')[1].click();" % (times, ROW % n))
def foot(n): return js((ROW % n) + ".querySelector('.sd-lvr button.ft').click();") + wait(0.3)
def slide(n, px): return js('''const t = %s.querySelector('.sd-f'), r = t.getBoundingClientRect(), x = r.left + r.width / 2, y = r.top + r.height / 2;
  const fire = (type, dx) => t.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, pointerId: 3, pointerType: 'touch', clientX: x + dx, clientY: y, button: 0, buttons: 1 }));
  fire('pointerdown', 0); for (let k = 1; k <= 10; k++) { fire('pointermove', %d * k / 10); await new Promise(r => setTimeout(r, 20)); } fire('pointerup', %d);''' % (ROW % n, px, px))
TOP = js(BLOCK + ".scrollIntoView({ block: 'start' }); scrollBy(0, -228);") + wait(0.4)   # (the picture of the kit stays at the top of the screen, 215 px of it)

fresh_band(); start(); quiet_band()
OWN = pedal()['own']; ID = lr.DRUMS; assert OWN == [8, 30, 60, 90, 117, 126], OWN   # (the numbers below are for the band's own kit)
print('--- the hi-hat has a Pedal block after its levels: the switch, the foot, the last hit, a row for each sound after the first')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + say('parts', PARTS) + say('switch', SWITCH + ".getAttribute('aria-checked')") + say('rows', ROWS) + say('values', VALUES) + say('last', LAST)
    + hit(101, 46) + wait(2.5) + say('foot', FOOT) + say('last then', LAST)
    + kit('drumPedal', at=30) + wait(2.5) + say('foot pressed', FOOT) + say('last still', LAST)
    + js(SWITCH + ".click();") + wait(2.5) + posts('switch') + say('switch now', SWITCH + ".getAttribute('aria-checked')") + say('last on', LAST))
has(lines, 'between the hi-hat\'s levels and its curve, open', 'parts: Level, Hi-hat levels, Pedal, Velocity curve, Notes')
has(lines, 'the switch starts off', 'switch: false'); has(lines, 'a row for each pair of neighbouring sounds', 'rows: Open 5 → Open 4 / Open 4 → Open 3 / Open 3 → Open 2 / Open 2 → Open 1 / Open 1 → Closed / Closed → Tight')
has(lines, 'starting at Superior Drummer\'s own numbers', 'values: 8 30 60 90 117 126'); has(lines, 'no hit yet', 'last: Last hit: none yet')
has(lines, 'a hit shows where the foot was, the sound it is in, and all six positions marked', 'foot: 101 · Open 1 | bar 80% | marks 6 24 47 71 92 99 | lit Open 1')
has(lines, 'the last hit says what it would play (the switch is off)', 'last then: Last hit: 101 (would be Open 1 with Follow the pedal on)')
has(lines, 'a press of the pedal alone moves the bar', 'foot pressed: 30 · Open 3 | bar 24%'); has(lines, 'and leaves the last hit', 'last still: Last hit: 101 (would be')
has(lines, 'one tap on the switch is one request', 'switch: 1 {"id":%d,"a":"padHat","follow":true}' % ID); has(lines, 'and it shows on', 'switch now: true'); has(lines, 'and the last hit says what it plays', 'last on: Last hit: 101 → Open 1')
check('Live Room has it on', pedal()['follow'] is True, pedal())

print('--- the positions: minus and plus, sliding, and "Foot"')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + TOP + say('switch', SWITCH + ".getAttribute('aria-checked')")
    + minus(3, 5) + wait(3.0) + posts('five taps on minus') + say('values', VALUES)
    + plus(0, 3) + plus(1, 2) + wait(3.0) + posts('taps on two rows') + say('values then', VALUES)
    + slide(4, -30) + wait(3.0) + posts('one slide') + say('dragging', 'dragging') + say('values after the slide', VALUES)
    + foot(2) + say('asked', (ROW % 2) + ".querySelector('p.hint').textContent") + hit(52, 38) + wait(2.0) + posts('a snare hit meanwhile') + hit(52) + wait(3.5) + posts('foot') + say('values after the foot', VALUES)
    + say('asking', (ROW % 2) + ".querySelector('p.hint').style.display") + say('foot', FOOT) + say('last', LAST) + say('names', NAMES))
has(lines, 'the page opened again shows the switch on', 'switch: true')
has(lines, 'five quick taps are one request, with every position', 'five taps on minus: 1 {"id":%d,"a":"padHat","at":[8,30,60,85,117,126]}' % ID); has(lines, 'and show', 'values: 8 30 60 85 117 126')
has(lines, 'taps on two rows, quickly, are one request too', 'taps on two rows: 1 {"id":%d,"a":"padHat","at":[11,32,60,85,117,126]}' % ID); has(lines, 'and show', 'values then: 11 32 60 85 117 126')
P = pedal(); has(lines, 'a slide is one request', 'one slide: 1 {"id":%d,"a":"padHat","at":[11,32,60,85,%d,126]}' % (ID, P['at'][4] if P['at'][2] == 52 else -1)); has(lines, 'and ends cleanly', 'dragging: 0')
check('"Closed" was slid down from 117 (to %d)' % P['at'][4], 86 <= P['at'][4] < 112, P)
has(lines, '"Foot" asks for a hit', 'asked: Now hit the hi-hat with your foot where Open 2 should begin.'); has(lines, 'a hit on another drum is not taken', 'a snare hit meanwhile: 0')
has(lines, 'the next hi-hat hit sets it to where the pedal was (52)', 'foot: 1 {"id":%d,"a":"padHat","at":[11,32,52,85,%d,126]}' % (ID, P['at'][4])); has(lines, 'and it stops asking', 'asking: none')
check('Live Room has what the page shows', P['at'] == [11, 32, 52, 85, P['at'][4], 126] and any('values after the foot: 11 32 52 85 %d 126' % P['at'][4] in l for l in lines), P)
has(lines, 'that hit is now the first of Open 2', 'foot: 52 · Open 2'); has(lines, 'and the last hit says so', 'last: Last hit: 52 → Open 2')
has(lines, 'no page errors', 'page errors: []')

print('--- a position can\'t pass its neighbours; two alike leave a sound out; "never"')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + TOP + slide(0, 400) + wait(3.0) + say('values', VALUES) + say('rows', ROWS)
    + plus(5, 4) + wait(3.0) + say('values then', VALUES) + hit(127) + wait(2.5) + say('foot', FOOT) + say('last', LAST)
    + foot(1) + hit(5) + wait(3.5) + say('values after a foot too far up', VALUES) + minus(5, 2) + wait(3.0))
has(lines, 'slid right across, "Open 4" stops at the next position (32): no Open 4 is left', 'values: 32 32 52 85'); has(lines, 'and the row says so', 'rows: Open 5 → Open 4 [no Open 4] / Open 4 → Open 3 /')
has(lines, 'past 127 the last sound is "never"', 'values then: 32 32 52 85 %d never' % P['at'][4]); has(lines, 'so a foot hard down is Closed, with five marks left', 'foot: 127 · Closed | bar 100%'); has(lines, 'and the last hit', 'last: Last hit: 127 → Closed')
has(lines, '"Foot" with the pedal further up than the sound before stops at it', 'values after a foot too far up: 32 32 52 85')
P = pedal(); check('Live Room has them', P['at'][:4] == [32, 32, 52, 85] and P['at'][5] == 126, P)

print('--- the whole block in one picture (a tall window, 390 wide), and 320 wide')
change(a='padHat', at=[45, 60, 79, 99, 117, 123])
lines = run(open_drums() + wait(1.5) + pick('Hi-hat') + hit(101, 46) + wait(2.5) + TOP + shot('hat_pedal_whole_390') + say('foot', FOOT) + say('names', NAMES), 390, 1700)
has(lines, 'drawn', 'foot: 101 · Open 1'); has(lines, 'the sounds are named along the bar where there is room', 'names: Open 5 ')
lines = run(open_drums() + wait(1.5) + pick('Hi-hat') + hit(101, 46) + wait(2.5) + TOP + shot('hat_pedal_390') + js((ROW % 2) + ".scrollIntoView({ block: 'start' }); scrollBy(0, -228);") + wait(0.4) + shot('hat_pedal_rows_390'))
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + hit(101, 46) + wait(2.5) + TOP + OVER + shot('hat_pedal_320') + foot(3) + OVER + js((ROW % 2) + ".scrollIntoView({ block: 'start' }); scrollBy(0, -228);") + wait(0.4) + shot('hat_pedal_rows_320') + foot(3)
    + say('targets', "Math.min(...[..." + BLOCK + ".querySelectorAll('button, .sd-f')].map(e => Math.round(e.getBoundingClientRect().height)))")
    + say('slider px', "Math.round(" + (ROW % 0) + ".querySelector('.sd-f').getBoundingClientRect().width)"), 320, 693)
check('no sideways scroll at 320', sum(1 for l in lines if 'overflow px: 0' in l) == 2); has(lines, 'controls are 44 px tall', 'targets: 44'); has(lines, 'no page errors', 'page errors: []')
check('the sliders are still wide enough to slide', any(l.strip().startswith('slider px: ') and int(l.split(': ')[1]) >= 60 for l in lines))

print('--- back to Superior Drummer\'s own')
RESET = "[..." + BLOCK + ".querySelectorAll('button.sd-reset')].pop()"
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + say('reset offered', "!" + RESET + ".disabled") + js(RESET + ".click();") + wait(3.0) + posts('reset') + say('values', VALUES) + say('reset now offered', "!" + RESET + ".disabled") + say('switch', SWITCH + ".getAttribute('aria-checked')"))
has(lines, 'offered when the positions are the player\'s', 'reset offered: true'); has(lines, 'one request', 'reset: 1 {"id":%d,"a":"padHat","reset":true}' % ID)
has(lines, 'the numbers are Superior Drummer\'s again', 'values: 8 30 60 90 117 126'); has(lines, 'nothing left to reset', 'reset now offered: false'); has(lines, 'the switch is left on', 'switch: true')
check('Live Room has them', pedal()['at'] == OWN and pedal()['follow'] is True, pedal())

print('--- another piece has no Pedal block')
lines = run(open_drums() + wait(1.5) + pick('Snare') + say('parts', PARTS))
check('the snare has none', any(l.startswith('parts: ') and 'Pedal' not in l for l in lines))
stop()
print('pictures in', SHOTS)
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
