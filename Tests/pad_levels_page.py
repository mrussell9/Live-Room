# The hi-hat's levels (closed, open, foot on the pedal) and each drum's "level of each hit", on the phone's
# Superior Drummer screen. Driven in WebKit; read back from Live Room. Run: python3 Tests/pad_levels_page.py
import lr, sys, time, json
from lr import *
from page import *
fails = []
def check(what, ok, detail=''):
    print(('  ok    ' if ok else '  FAIL  ') + what + ((' | ' + str(detail)) if detail != '' else ''))
    if not ok: fails.append(what)
def has(lines, what, wanted): check(what, any(wanted in l for l in lines), '' if any(wanted in l for l in lines) else 'wanted "%s"' % wanted)
def dbs(label): return {a['pad']: a['db'] for a in piece(label)['pads']}
def labels(label): return {a['pad']: a['label'] for a in piece(label)['pads']}
LOG = js("const of = window.fetch; window.__posts = []; window.fetch = (u, o) => { if (o && o.method === 'POST' && /padLevel|kitLevel/.test(o.body)) window.__posts.push(o.body.replace(/\"tag\":\\d+,?/, '')); return of(u, o); };")
posts = lambda label: js("const p = window.__posts.splice(0); return %r + ': ' + p.length + ' ' + p.join(' ').slice(0, 160)" % label)
ROW = "[...document.querySelectorAll('.sd-pl')].find(r => r.querySelector('.sd-plh span').textContent === %r)"
def minus(name, times=1): return js((ROW % name) + ".scrollIntoView({ block: 'center' }); for (let i = 0; i < %d; i++) %s.querySelector('.sd-lvr button').click();" % (times, ROW % name))
def plus(name, times=1): return js("for (let i = 0; i < %d; i++) %s.querySelectorAll('.sd-lvr button')[1].click();" % (times, ROW % name))
def slide(name, px): return js('''const t = %s.querySelector('.sd-f'), r = t.getBoundingClientRect(), x = r.left + r.width / 2, y = r.top + r.height / 2;
  const fire = (type, dx) => t.dispatchEvent(new PointerEvent(type, { bubbles: true, cancelable: true, pointerId: 3, pointerType: 'touch', clientX: x + dx, clientY: y, button: 0, buttons: 1 }));
  fire('pointerdown', 0); for (let k = 1; k <= 10; k++) { fire('pointermove', %d * k / 10); await new Promise(r => setTimeout(r, 20)); } fire('pointerup', %d);''' % (ROW % name, px, px))
ROWS = "[...document.querySelectorAll('.sd-pl')].map(r => r.querySelector('.sd-plh span').textContent + ' [' + r.querySelector('.sd-plh small').textContent + '] ' + r.querySelector('.sd-plh b').textContent).join(' / ')"
PARTS = "[...document.querySelectorAll('.sd3 .panel > .sec.fold')].map(h => h.querySelector('h3').textContent + (h.parentNode.classList.contains('shut') ? ' (folded)' : '')).join(', ')"

fresh_band(); start(); quiet_band(); load_kit(next(x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets'] if 'Dry Yamaha Rock' in x['name']))
L = labels('Hi-hat'); opens = [p for p, l in L.items() if 'Open' in l and 'Pedal' not in l]; pedals = [p for p, l in L.items() if 'Pedal' in l and 'CC' not in l]; closeds = [p for p, l in L.items() if ('Closed' in l or 'Tight' in l) and 'Pedal' not in l]
d0 = dbs('Hi-hat')

print('--- the hi-hat: its levels are in its own section, open, as closed / open / foot on the pedal')
lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + say('parts', PARTS) + say('rows', ROWS)
    + js((ROW % 'Closed') + ".scrollIntoView({ block: 'start' }); scrollBy(0, -80);") + wait(0.4) + shot('hat_levels_390')
    + minus('Foot on the pedal', 2) + wait(4.0) + posts('two taps on minus') + say('pedal row', (ROW % 'Foot on the pedal') + ".querySelector('.sd-plh b').textContent"))
has(lines, 'between the hi-hat\'s Level and its curve, and not folded', 'parts: Level, Hi-hat levels, Pedal, Velocity curve, Notes')
has(lines, 'a fader each for closed, open and the foot on the pedal', 'rows: Closed [%d sounds] ' % len(closeds)); has(lines, 'the pedal group', 'Foot on the pedal [%d sounds]' % len(pedals))
has(lines, 'two quick taps are one write', 'two taps on minus: 1 ')
d1 = dbs('Hi-hat'); check('the pedal sounds are 1 dB down, nothing else moved', all(abs(d1[p] - d0[p] + 1) < 0.06 for p in pedals) and all(abs(d1[p] - d0[p]) < 0.06 for p in d0 if p not in pedals), {p: d1[p] for p in pedals})

lines = run(open_drums() + LOG + wait(1.5) + pick('Hi-hat') + js((ROW % 'Open') + ".scrollIntoView({ block: 'center' });") + wait(0.4) + slide('Open', -50) + wait(3.0) + posts('one slide')
    + say('dragging', 'dragging') + tap('Each open sound separately ›', 1.0) + say('rows', "document.querySelectorAll('.sd-pl').length")
    + plus(L[opens[0]], 2) + wait(4.0) + posts('one sound alone') + say('open row', (ROW % 'Open') + ".querySelector('.sd-plh small').textContent") + shot('hat_levels_each_390'))
d2 = dbs('Hi-hat'); moved = d2[opens[1]] - d1[opens[1]]
has(lines, 'a slide is one write, for the whole group', 'one slide: 1 {"id":%d,"a":"padLevel","box":%d,"pads":[' % (lr.DRUMS, piece('Hi-hat')['box'])); has(lines, 'and ends cleanly', 'dragging: 0')
check('every open sound moved by as much (%.1f dB), the closed and pedal ones not at all' % moved, moved < -1 and all(abs(d2[p] - d1[p] - moved) < 0.11 for p in opens[1:]) and all(abs(d2[p] - d1[p]) < 0.06 for p in closeds + pedals))
has(lines, 'each open sound can be shown', 'rows: %d' % (4 + len(opens)))
check('one of them set alone: only it moved', abs(d2[opens[0]] - d1[opens[0]] - moved - 1) < 0.11, '%+.1f' % (d2[opens[0]] - d1[opens[0]]))
has(lines, 'and the group then says its sounds are not all alike', 'not all alike')

print('--- another drum: the same under a fold that starts closed')
s0 = dbs('Snare'); SL = labels('Snare'); rim = next(p for p, l in SL.items() if l == 'Rimshot')
lines = run(open_drums() + LOG + wait(1.5) + pick('Snare') + say('parts', PARTS)
    + js("[...document.querySelectorAll('.sec.fold')].find(h => h.textContent.startsWith('Level of each hit')).click();") + wait(1.0) + say('rows', ROWS) + minus('Rimshot', 4) + wait(4.0) + posts('rimshot') + pick('Kick') + say('kick', PARTS))
has(lines, 'the snare has it, folded', 'Level, Level of each hit (folded), Velocity curve, Notes'); has(lines, 'its ways of being hit are listed', 'rows: Center [38]'); has(lines, 'with the rimshot', 'Rimshot [40]'); has(lines, 'one write', 'rimshot: 1 ')
s1 = dbs('Snare'); check('the rimshot is 2 dB down, the snare\'s other hits as they were', abs(s1[rim] - s0[rim] + 2) < 0.06 and all(abs(s1[p] - s0[p]) < 0.06 for p in s0 if p != rim), '%+.1f' % (s1[rim] - s0[rim]))
has(lines, 'a piece with one way of being hit that has a note needs none', 'kick: Level, ') if len([a for a in piece('Kick')['pads'] if a['notes'] and not a['control']]) < 2 else print('  (the kick of this kit has two)')

print('--- 320 wide')
lines = run(open_drums() + wait(1.5) + pick('Hi-hat') + OVER + js((ROW % 'Closed') + ".scrollIntoView({ block: 'start' }); scrollBy(0, -160);") + wait(0.4) + shot('hat_levels_320') + OVER
    + tap('Each closed sound separately ›', 1.0) + OVER + say('targets', "Math.min(...[...document.querySelectorAll('.sd-pl button, .sd-pl .sd-f')].map(e => Math.round(e.getBoundingClientRect().height)))"), 320, 693)
check('no sideways scroll at 320', sum(1 for l in lines if 'overflow px: 0' in l) == 3); has(lines, 'controls are 44 px tall', 'targets: 44'); has(lines, 'no page errors', 'page errors: []')
for p in opens + pedals: pass
stop()
print('pictures in', SHOTS)
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
