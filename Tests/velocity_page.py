# The phone's Velocity tab, driven in WebKit with injected taps. Run after building wk (see README):
#   python3 Tests/velocity_page.py
import lr, sys, time
from lr import *
from page import *
fails = []
def check(lines, what, wanted):
    ok = any(wanted in l for l in lines); print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else '   (wanted "%s")' % wanted))
    if not ok: fails.append(what)
W = 1.8
tile = lambda t: js("[...document.querySelectorAll('.tile')].find(b => b.textContent === %r).click();" % t) + wait(W)
drum = lambda t: js("[...document.querySelectorAll('.sd-pick button')].find(b => b.textContent === %r).click();" % t) + wait(1.0)
hit = lambda n, v: js("post({a: 'drumHit', note: %d, vel: %d});" % (n, v)) + wait(0.4)
LOG = js("const of = window.fetch; window.__posts = []; window.fetch = (u, o) => { if (o && o.method === 'POST' && /pad(Curve|Defaults)/.test(o.body)) window.__posts.push(o.body.replace(/\"tag\":\\d+,?/, '')); return of(u, o); };")
posts = lambda label: js("const p = window.__posts.splice(0); return %r + ': ' + p.length + ' ' + p.join(' ')" % label)
snare_curve = "JSON.stringify(view.sd.map.pieces.find(p => p.label === 'Snare').curve)"
kick_curve = "JSON.stringify(view.sd.map.pieces.find(p => p.label === 'Kick').curve)"
hint = "[...document.querySelectorAll('.sd3 .panel p.hint')].filter(p => p.style.display !== 'none').map(p => p.textContent).join(' / ')"

fresh_band(); start(); quiet_band(); load_kit(next(x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets'] if 'Dry Yamaha Rock' in x['name']))
change(a='padDefaults', what='curve', box=-1)
print('--- 390 wide')
lines = run(open_drums() + LOG + tab('Velocity')
    + say('opens on', "[...document.querySelectorAll('.two button')].find(b => b.classList.contains('on')).textContent + ' | ' + document.querySelector('.sd-kept').textContent")
    + drum('Snare') + tile('Harder') + say('harder on the snare', snare_curve + " + ' kick ' + " + kick_curve) + posts('posted')
    + hit(38, 40) + hit(36, 75) + hit(38, 96) + wait(1.2) + shot('velocity_snare_390') + OVER
    + say('last hit', "document.querySelector('.sd-read').innerText.replace(/\\n+/g, ' ')")
    + js("const h = document.querySelectorAll('.sd-h')[1].getBoundingClientRect(); const x = h.left + 22, y = h.top + 22; const pts = []; for (let k = 0; k <= 10; k++) pts.push([x + 2 * k, y + 6 * k]); await window.__touch(pts, 40);") + wait(W)
    + say('after a drag', snare_curve + " + ' dragging=' + dragging") + posts('posted by the drag')
    + js("const r = document.querySelector('.sd-cv svg').getBoundingClientRect(); await window.__touch([[r.left + r.width * 0.86, r.top + r.height * 0.3]]);") + wait(W) + say('tap on the plot', "view.sd.map.pieces.find(p => p.label === 'Snare').curve.length + ' points'") + posts('posted by the tap')
    + tap('Whole kit') + tile('Softer') + say('whole kit, not confirmed', "JSON.stringify(view.sd.map.kitCurve)") + posts('posted before confirming')
    + say('asks first', "document.querySelector('.sd-ask').style.display !== 'none'") + say('says', hint) + js('scrollTo(0, 400)') + wait(0.3) + shot('velocity_whole_kit_confirm_390') + js('scrollTo(0, 0)')
    + tap('Apply to every drum', W) + say('applied', "JSON.stringify(view.sd.map.kitCurve) + ' differs ' + view.sd.map.kitDiffers") + posts('posted on confirming')
    + tap('One drum') + drum('Kick') + tile('Harder') + tap('Whole kit') + wait(1.0)
    + say('one drum changed afterwards: whole kit', "'differs ' + view.sd.map.kitDiffers + ' | button ' + (document.querySelector('.sd-even').style.display !== 'none') + ' | ' + " + hint) + js('scrollTo(0, 400)') + wait(0.3) + shot('velocity_differs_390') + js('scrollTo(0, 0)')
    + tap('Give every pad this curve') + tap('Apply to every drum', W) + say('made the same', "'differs ' + view.sd.map.kitDiffers + ' kick ' + " + kick_curve)
    + posts('posted along the way') + js("scrollTo(0, 3000)") + tap('Reset every drum to a straight line') + posts('reset tapped once') + tap('Tap again to reset the curve of every drum', W) + say('reset', "JSON.stringify(view.sd.map.kitCurve) + ' snare ' + " + snare_curve) + posts('posted by the reset'))
check(lines, 'opens on one drum, and says who keeps the curve', 'opens on: One drum | Kept by Live Room')
check(lines, 'a tile changes the snare only', 'harder on the snare: [[0,0],[0.3,0.5],[0.65,0.84],[1,1]] kick [[0,0],[1,1]]')
check(lines, 'one command for it', 'posted: 1 ')
check(lines, 'no sideways scroll', 'overflow px: 0')
check(lines, 'the readout says what the hit plays as', 'plays as')
check(lines, 'a drag ends cleanly', 'dragging=0')
check(lines, 'a drag sends one command', 'posted by the drag: 1 ')
check(lines, 'a tap on the plot adds a handle', 'tap on the plot: 5 points')
check(lines, 'whole kit sends nothing until confirmed', 'posted before confirming: 0')
check(lines, 'whole kit asks first', 'asks first: true')
check(lines, 'confirmed: every note', 'applied: [[0,0],[0.35,0.16],[0.7,0.5],[1,1]] differs false')
check(lines, 'pads that differ are pointed out, with a way to make them the same', 'differs true | button true | Not every pad has this curve')
check(lines, 'made the same', 'made the same: differs false kick [[0,0],[0.35,0.16],[0.7,0.5],[1,1]]')
check(lines, 'reset needs a second tap', 'reset tapped once: 0')
check(lines, 'reset clears everything', 'reset: [[0,0],[1,1]] snare [[0,0],[1,1]]')
check(lines, 'no page errors', 'page errors: []')

print('--- a busy Live Room (503 from /drummap) is asked again quietly')
lines = run(open_drums() + tab('Velocity') + js("const of = window.fetch; let n = 0; window.fetch = (u, o) => /drummap/.test(u) && n++ < 2 ? Promise.resolve(new Response('{}', { status: 503 })) : of(u, o);")
    + drum('Snare') + tile('Softer') + wait(2.5) + say('after two 503s', snare_curve + " + ' | message: ' + (view.sd.cv.note || 'none')") + tile('Linear'))
check(lines, 'the change still lands and nothing is shown', 'after two 503s: [[0,0],[0.35,0.16],[0.7,0.5],[1,1]] | message: none')

print('--- 320 wide')
lines = run(open_drums() + tab('Velocity') + OVER + shot('velocity_320') + js('scrollTo(0, 3000)') + wait(0.3) + shot('velocity_lower_320') + OVER + tap('Whole kit') + OVER + tab('Notes') + OVER + tab('Kit') + OVER, 320, 693)
check(lines, 'no sideways scroll at 320 on any of them', 'overflow px: 0'); 
if sum(1 for l in lines if 'overflow px: 0' in l) != 5: fails.append('320 overflow')
stop()
print('pictures in', SHOTS)
print('\n%d failed' % len(fails) if fails else '\nall passed'); sys.exit(1 if fails else 0)
