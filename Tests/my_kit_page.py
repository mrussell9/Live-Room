# The phone's "Kit setup" page, opened from the drum instrument's own card (not from the Superior Drummer editor): adding
# a pad by hitting it, choosing where it stands, moving and removing it. Run: python3 Tests/my_kit_page.py
import lr, sys, time, json
from lr import *
from page import *
fails = []
def check(lines, what, want):
    ok = any(want in l for l in lines); print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else '   (wanted "%s")' % want)); sys.stdout.flush()
    if not ok: fails.append(what)
def hit(note): return js("fetch('/cmd', { method: 'POST', body: JSON.stringify({ a: 'drumHit', id: %d, note: %d, vel: 100 }) });" % (lr.DRUMS, note)) + wait(1.2)
MINE = "[...document.querySelectorAll('.panel')].find(p => /The pads you really have/.test(p.textContent))"
def open_setup():
    owner = next(m['id'] for m in lr.get('/state')['members'] if any(r['id'] == lr.DRUMS for r in m['rig']))
    return (js("const q = document.createElement('style'); q.textContent = '*, *::before, *::after { transition:none !important; }'; document.head.append(q); me = %d; shape = ''; render();" % owner) + wait(1.5)
            + say('on the instrument card', "[...document.querySelectorAll('.card button')].filter(b => b.offsetParent).map(b => b.textContent).join(' | ')")
            + tap('Kit setup ›', 2.5) + say('page', "document.querySelector('h1').textContent"))
def text(label): return say(label, MINE + ".innerText.replace(/\\n+/g, ' / ')")
def choose(label_part): return js("const s = %s.querySelector('select'); const o = [...s.options].find(o => o.textContent.startsWith(%s)); if (!o) return 'NO PLACE'; s.value = o.value; s.dispatchEvent(new Event('change'));" % (MINE, json.dumps(label_part))) + wait(0.3)
def name(v): return js("const i = %s.querySelector('input'); i.value = %s; i.dispatchEvent(new Event('input'));" % (MINE, json.dumps(v))) + wait(0.2)

fresh_band(); start(); quiet_band(); load_kit(next(x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets'] if 'Dry Yamaha Rock' in x['name']))
try:
    print('--- adding a pad: hit it, say where it stands')
    lines = run(open_setup() + text('empty')
                + tap('Add a pad', 1.0) + text('listening') + hit(49) + text('heard')
                + tap('Next', 0.8) + say('offered', MINE + ".querySelector('select').selectedOptions[0].textContent") + choose('Cymbal 1') + name('Crash')
                + shot('my_kit_place_390') + tap('Add to my kit', 4.0) + text('added') + shot('my_kit_390')
                + tap('Move', 0.8) + choose('Cymbal 2') + tap('Move here', 4.0) + text('moved')
                + tap('Remove', 0.5) + tap('Tap again', 3.0) + text('removed'))
    check(lines, 'the drum instrument\'s card has the way in', 'Kit setup ›')
    check(lines, 'it opens a page of its own', 'page: Kit setup')
    check(lines, 'starts with nothing and a way to add', 'empty: The pads you really have')
    check(lines, 'listens for the pad', 'Listening')
    check(lines, 'says the note it heard', 'Heard note 49')
    check(lines, 'offers the place the note plays now', 'offered: Cymbal 2')
    check(lines, 'the pad is listed at the place chosen', 'Crash / Cymbal 1 / Note 49')
    check(lines, 'moved to another place', 'moved: The pads you really have, and where each stands. Changing kit never moves them: each pad keeps playing its own place. / Crash / Cymbal 2 / Note 49')
    check(lines, 'removed', 'removed: The pads you really have, and where each stands. Changing kit never moves them: each pad keeps playing its own place. / Add a pad')
    check(lines, 'no page errors', 'page errors: []')
    k = drummap()
    print('   Live Room afterwards: my kit', k['myKit'], '| note 49 plays', [p['label'] for p in k['pieces'] if any(49 in a['notes'] for a in p['pads'])])
    print('--- 320 wide')
    lines = run(open_setup() + tap('Add a pad', 1.0) + hit(49) + tap('Next', 0.8)
                + say('overflow px', 'document.documentElement.scrollWidth - window.innerWidth') + shot('my_kit_320') + tap('Cancel', 0.5), width=320, height=640)
    check(lines, 'fits a narrow phone', 'overflow px: 0')
finally:
    stop()
print('pictures in ' + SHOTS); print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)

