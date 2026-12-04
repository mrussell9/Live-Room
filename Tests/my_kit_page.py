# The phone's "Kit setup" page, opened from the drum instrument's own card (not from the Superior Drummer editor): every place
# of the kit is a + on the picture; tapping one adds it, then each way of hitting it learns its note from a hit. Run: python3 Tests/my_kit_page.py
import lr, sys, time, json
from lr import *
from page import *
fails = []
def check(lines, what, want):
    ok = any(want in l for l in lines); print(('  ok    ' if ok else '  FAIL  ') + what + ('' if ok else '   (wanted "%s")' % want)); sys.stdout.flush()
    if not ok: fails.append(what)
def hit(note): return js("fetch('/cmd', { method: 'POST', body: JSON.stringify({ a: 'drumHit', id: %d, note: %d, vel: 100 }) });" % (lr.DRUMS, note)) + wait(1.2)
MINE = "[...document.querySelectorAll('.panel')].find(p => /Every place this sound library/.test(p.textContent))"
def open_setup():
    owner = next(m['id'] for m in lr.get('/state')['members'] if any(r['id'] == lr.DRUMS for r in m['rig']))
    return (js("const q = document.createElement('style'); q.textContent = '*, *::before, *::after { transition:none !important; }'; document.head.append(q); me = %d; shape = ''; render();" % owner) + wait(1.5)
            + say('on the instrument card', "[...document.querySelectorAll('.card button')].filter(b => b.offsetParent).map(b => b.textContent).join(' | ')")
            + tap('Kit setup ›', 2.5) + say('page', "document.querySelector('h1').textContent"))
def text(label): return say(label, MINE + ".innerText.replace(/\\n+/g, ' / ')")
def piece(box, pause=4.0): return js("const g = document.querySelector('.sd-setup .pc[data-box=\"%d\"]'); if (!g) return 'NO PLACE'; g.dispatchEvent(new MouseEvent('click', { bubbles: true }));" % box) + wait(pause)
def plus(label): return say(label, "[...document.querySelectorAll('.sd-setup .pc')].filter(g => g.classList.contains('empty')).length + ' of ' + document.querySelectorAll('.sd-setup .pc').length")
def learn(row): return js("const r = [...document.querySelectorAll('.sd-art')].find(r => r.querySelector('b').textContent === %s); if (!r) return 'NO ROW'; r.querySelector('button').click();" % json.dumps(row)) + wait(1.0)
def row(label, name): return say(label, "(([...document.querySelectorAll('.sd-art')].find(r => r.querySelector('b').textContent === %s) || {}).innerText || 'NO ROW').replace(/\\n+/g, ' / ')" % json.dumps(name))

fresh_band(); start(); quiet_band(); load_kit(next(x['name'] for x in get('/params?id=%d' % lr.DRUMS)['presets'] if 'Dry Yamaha Rock' in x['name']))
try:
    for i in reversed(range(len(drummap()['myKit']))): change(a='kitPad', remove=i)   # (a band copied with a kit already set up)
    k = drummap()
    box = {p['label']: p['box'] for p in k['pieces'] if p.get('label')}
    c1, c2 = box['Cymbal 1'], box['Cymbal 2']
    art = next(a['label'] for p in k['pieces'] if p['box'] == c1 for a in p['pads'] if not a.get('control'))
    print('   places in the kit:', len(box), '| Cymbal 1 first way of hitting:', art)
    print('--- every place is a +; tapping one adds it')
    lines = run(open_setup() + text('empty') + plus('to add') + say('kinds on the picture', "[...document.querySelectorAll('.sd-setup text.kinds')].map(t => t.textContent).join(' ')") + shot('my_kit_empty_390')
                + piece(c1) + plus('after adding') + text('added') + shot('my_kit_390')
                + learn(art) + row('listening', art) + hit(101) + wait(3.0) + row('learned', art)
                + tap('Move', 0.8) + text('moving') + piece(c2) + text('moved') + plus('after moving')
                + tap('Remove', 0.5) + tap('Tap again', 3.0) + plus('after removing'))
    n = len(box)
    check(lines, 'the drum instrument\'s card has the way in', 'Kit setup ›')
    check(lines, 'it opens a page of its own', 'page: Kit setup')
    check(lines, 'every place starts as a +', 'to add: %d of %d' % (n, n))
    check(lines, 'each cymbal place says what kind it takes', 'Ride/Stack Crash/China Crash')
    check(lines, 'a cymbal pad says which cymbal it is, with a way to change it', 'Crash cymbal /')
    check(lines, 'tapping a + adds that place', 'after adding: %d of %d' % (n - 1, n))
    check(lines, 'the piece added is shown with its ways of hitting it', 'Cymbal 1 / Cymbal 1 / Move / Remove')
    check(lines, 'Learn waits for a hit', 'listening: %s' % art)
    check(lines, 'Learn waits for a hit (button)', 'Hit it now')
    check(lines, 'the note hit is learned for that way of hitting', '101')
    check(lines, 'Move asks for the new place', 'Tap the + where Cymbal 1 stands now')
    check(lines, 'moved to the place tapped', 'Cymbal 1 / Cymbal 2 / Move / Remove')
    check(lines, 'still one pad after moving', 'after moving: %d of %d' % (n - 1, n))
    check(lines, 'removed', 'after removing: %d of %d' % (n, n))
    check(lines, 'no page errors', 'page errors: []')
    for l in lines:
        if l.strip().startswith(('learned', 'moved', 'added')): print('  ', l.strip()[:230])
    k = drummap()
    print('   Live Room afterwards: my kit', k['myKit'], '| note 101 plays', [p['label'] for p in k['pieces'] if any(101 in a['notes'] for a in p['pads'])])
    print('--- the Superior Drummer editor shows only the pieces of my kit')
    count = say('pieces drawn', "document.querySelectorAll('.sd-stage')[0].querySelectorAll('.pc').length") + say('levels listed', "document.querySelectorAll('.sd-row').length")
    lines = run(open_drums() + wait(2.0) + count)
    check(lines, 'with no kit set up, the whole of the plugin\'s kit', 'pieces drawn: %d' % n)
    for name in ('Cymbal 1', 'Snare', 'Kick'):
        r = change(a='kitPad', add=dict(name='', box=box[name], notes=[])); check([str(r['ok'])], name + ' added', 'True')
    print('   my kit:', [(p['name'], p['box']) for p in drummap()['myKit']], '| wanted boxes', [box[x] for x in ('Cymbal 1', 'Snare', 'Kick')])
    lines = run(open_drums() + wait(2.0) + say('boxes drawn', "[...document.querySelectorAll('.sd-stage')[0].querySelectorAll('.pc')].map(g => g.dataset.box).join(',')") + count + shot('my_kit_editor_390'))
    check(lines, 'only my three pieces on the picture', 'pieces drawn: 3')
    check(lines, 'and in the list of levels', 'levels listed: 3')
    check(lines, 'no page errors', 'page errors: []')
    for i in (2, 1, 0): change(a='kitPad', remove=i)
    print('--- 320 wide')
    lines = run(open_setup() + piece(box['Hi-Hat'] if 'Hi-Hat' in box else c1)
                + say('overflow px', 'document.documentElement.scrollWidth - window.innerWidth') + shot('my_kit_320'), width=320, height=640)
    check(lines, 'fits a narrow phone', 'overflow px: 0')
finally:
    stop()
print('pictures in ' + SHOTS); print('\nall passed' if not fails else '\n%d failed' % len(fails)); sys.exit(1 if fails else 0)

