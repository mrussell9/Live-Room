# The hi-hat's "Pedal" block on the phone's Superior Drummer screen: the "follow the pedal" switch, where the foot is
# now, and the two limits. Driven in WebKit; read back from Live Room. Run: python3 Tests/hat_pedal_page.py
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
ROW = BLOCK + ".querySelectorAll('.sd-pd')[%d]"      # 0: fully open at, 1: fully closed at
SWITCH = BLOCK + ".querySelector('.sw')"
FOOT = "(() => { const f = " + BLOCK + ".querySelector('.sd-foot'), m = f.querySelectorAll('.bar em'); return f.querySelector('.sd-plh b').textContent + ' | bar ' + Math.round(parseFloat(f.querySelector('.bar i').style.width)) + '% | marks ' + Math.round(parseFloat(m[0].style.left)) + '% ' + Math.round(parseFloat(m[1].style.left)) + '%'; })()"
VALUES = "[...%s.querySelectorAll('.sd-pd')].map(r => r.querySelector('.sd-plh span').textContent + ' ' + r.querySelector('.sd-plh b').textContent).join(' / ')" % BLOCK
def foot_moves(at): return js("await fetch('/cmd', { method: 'POST', body: JSON.stringify({ a: 'drumPedal', at: %d }) });" % at)   # (test copy only: as if the kit's pedal had moved)
def minus(n, times=1): return js("for (let i = 0; i < %d; i++) %s.querySelector('.sd-lvr button').click();" % (times, ROW % n))
def plus(n, times=1): return js("for (let i = 0; i < %d; i++) %s.querySelectorAll('.sd-lvr button')[1].click();" % (times, ROW % n))
def slide(n, px): return js('''const t = %s.querySelector('.sd-f'), r = t.getBoundingClientRect(), x = r.left + r.width / 2, y = r.top + r.height / 2;
  const fire = (type, dx) => t.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, pointerId: 3, pointerType: 'touch', clientX: x + dx, clientY: y, button: 0, buttons: 1 }));
  fire('pointerdown', 0); for (let k = 1; k <= 10; k++) { fire('pointermove', %d * k / 10); await new Promise(r => setTimeout(r, 20)); } fire('pointerup', %d);''' % (ROW % n, px, px))
TOP = js(BLOCK + ".scrollIntoView({ block: 'start' }); scrollBy(0, -228);") + wait(0.4)

fresh_band(); start(); quiet_band()
print('--- the hi-hat has a Pedal block after its levels; the switch, the foot and the limits')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + say('parts', PARTS) + say('switch', SWITCH + ".getAttribute('aria-checked')") + say('limits', VALUES)
    + foot_moves(117) + wait(2.5) + say('foot', FOOT)
    + foot_moves(30) + wait(2.5) + say('foot then', FOOT)
    + js(SWITCH + ".click();") + wait(2.5) + posts('switch') + say('switch now', SWITCH + ".getAttribute('aria-checked')"))
has(lines, 'between the hi-hat\'s levels and its curve, open', 'parts: Level, Hi-hat levels, Pedal, Velocity curve, Notes')
has(lines, 'the switch starts off', 'switch: false'); has(lines, 'the limits start at 0 and 127', 'limits: Fully open at 0 / Fully closed at 127')
has(lines, 'the bar shows where the foot is (117 of 127), with the limits marked at the ends', 'foot: 117 | bar 92% | marks 0% 100%'); has(lines, 'and follows it', 'foot then: 30 | bar 24%')
has(lines, 'one tap on the switch is one request', 'switch: 1 {"id":%d,"a":"padHat","follow":true}' % lr.DRUMS); has(lines, 'and it shows on', 'switch now: true')
check('Live Room has it on', pedal()['follow'] is True, pedal())

print('--- the limits: minus and plus, and sliding')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + TOP + say('switch', SWITCH + ".getAttribute('aria-checked')")
    + minus(1, 5) + wait(3.0) + posts('five taps on minus') + say('limits', VALUES)
    + plus(0, 3) + wait(3.0) + posts('three taps on plus') + say('limits then', VALUES)
    + slide(1, -40) + wait(3.0) + posts('one slide') + say('dragging', 'dragging') + say('limits after the slide', VALUES)
    + foot_moves(118) + wait(2.5) + say('foot', FOOT) + foot_moves(2) + wait(2.5) + say('foot open', FOOT) + foot_moves(118) + wait(2.5) + TOP + shot('hat_pedal_390'))
has(lines, 'the page opened again shows the switch on', 'switch: true')
has(lines, 'five quick taps are one request', 'five taps on minus: 1 {"id":%d,"a":"padHat","closedAt":122}' % lr.DRUMS); has(lines, 'and show', 'limits: Fully open at 0 / Fully closed at 122')
has(lines, 'fully open at, three up', 'three taps on plus: 1 {"id":%d,"a":"padHat","openAt":3}' % lr.DRUMS); has(lines, 'and show', 'limits then: Fully open at 3 / Fully closed at 122')
has(lines, 'a slide is one request', 'one slide: 1 {"id":%d,"a":"padHat","closedAt":' % lr.DRUMS); has(lines, 'and ends cleanly', 'dragging: 0')
P = pedal(); check('Live Room has what the page shows: open at 3, closed at %d (slid down from 122)' % P['closedAt'], P['openAt'] == 3 and 95 <= P['closedAt'] < 118 and any('limits after the slide: Fully open at 3 / Fully closed at %d' % P['closedAt'] in l for l in lines), P)
has(lines, 'a foot past "fully closed at" is called fully closed, and the marks have moved', 'foot: 118 · fully closed | bar 93%% | marks 2%% %d%%' % round(P['closedAt'] / 127 * 100))
has(lines, 'and one short of "fully open at" fully open', 'foot open: 2 · fully open')
has(lines, 'no page errors', 'page errors: []')

print('--- the whole block in one picture (a tall window, 390 wide)')
lines = run(open_drums() + wait(1.5) + pick('Hi-hat') + foot_moves(118) + wait(2.5) + TOP + shot('hat_pedal_whole_390') + say('foot', FOOT), 390, 1250)
has(lines, 'drawn', 'foot: 118 · fully closed')

print('--- a limit can\'t cross the other; 320 wide')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + TOP + OVER + slide(0, 400) + wait(3.0) + say('limits', VALUES) + shot('hat_pedal_320') + OVER
    + say('targets', "Math.min(...[..." + BLOCK + ".querySelectorAll('button, .sd-f')].map(e => Math.round(e.getBoundingClientRect().height)))"), 320, 693)
P2 = pedal(); check('"fully open at" slid right across stops one short of "fully closed at"', P2['openAt'] == P2['closedAt'] - 1 == P['closedAt'] - 1, P2)
check('no sideways scroll at 320', sum(1 for l in lines if 'overflow px: 0' in l) == 2); has(lines, 'controls are 44 px tall', 'targets: 44'); has(lines, 'no page errors', 'page errors: []')

print('--- another piece has no Pedal block')
lines = run(open_drums() + wait(1.5) + pick('Snare') + say('parts', PARTS))
check('the snare has none', any(l.startswith('parts: ') and 'Pedal' not in l for l in lines))
stop()
print('pictures in', SHOTS)
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
